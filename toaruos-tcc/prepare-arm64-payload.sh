#!/usr/bin/env bash
# prepare-arm64-payload.sh — add run-arm64.sh payload to the TinyCC ramdisk.
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD="$REPO_ROOT/_build"
IMPORT="$REPO_ROOT/_import"
A64="$BUILD/tcc-toaru-aarch64"
TCC="$A64/bin/aarch64-toaru-tcc"
SYSROOT="$A64/lib"
MC_SRC="$BUILD/minicmd/mini-commander"
MC_A64="$BUILD/output/mc-aarch64"
TINY_A64_DIR="$BUILD/output/tiny-ide-aarch64"
TINY_A64="$TINY_A64_DIR/tiny-ide"
NUKLEAR="$IMPORT/nuklear-ide/nuklear.h"
PUSH="$BUILD/toaru-arm64-payload"
RAMDISK="$BUILD/toaru-userland-arm64/ramdisk.tgz"

die() { echo "error: $*" >&2; exit 1; }
. "$REPO_ROOT/scripts/need.sh"
need git
need python3
[[ -x $TCC && -f $A64/tcc-guest-aarch64 ]] || die "run scripts/mktcc-aarch64.sh first"
[[ -s $RAMDISK ]] || die "run toaruos-tcc/build-userland-arm64.sh first"

if [[ -d $IMPORT/mini-commander && ! -d $MC_SRC ]]; then
    mkdir -p "$(dirname "$MC_SRC")"
    cp -a "$IMPORT/mini-commander" "$MC_SRC"
fi
if [[ ! -d $MC_SRC ]]; then
    echo "== downloading mini-commander ..."
    mkdir -p "$IMPORT" "$(dirname "$MC_SRC")"
    git clone --depth 1 https://github.com/Tomas-M/mini-commander.git \
        "$IMPORT/mini-commander" || die "git clone mini-commander"
    cp -a "$IMPORT/mini-commander" "$MC_SRC"
fi
if [[ ! -x $MC_A64/mc ]]; then
    echo "== building mini-commander for ARM64 ..."
    TCC="$TCC" SYSROOT="$SYSROOT" OUT="$MC_A64" \
        "$REPO_ROOT/mc-toaru/build.sh" mc || die "mini-commander ARM64 build"
fi
if [[ ! -x $TINY_A64 ]]; then
    echo "== building Tiny IDE for ARM64 ..."
    TCC="$TCC" SYSROOT="$SYSROOT" OUT="$TINY_A64_DIR" \
        "$REPO_ROOT/tiny-ide/build-toaru.sh" || die "Tiny IDE ARM64 build"
fi
if [[ ! -s $NUKLEAR ]]; then
    echo "== fetching the Nuklear header ..."
    "$REPO_ROOT/nuklear-ide/fetch-nuklear.sh" || die "fetch-nuklear.sh"
fi

echo "== preparing ARM64 /extras ..."
rm -rf "$PUSH"
mkdir -p "$PUSH/tcc/bin" "$PUSH/tcc/lib" "$PUSH/examples"
if [[ -d $REPO_ROOT/user ]]; then cp -a "$REPO_ROOT/user/." "$PUSH/"; fi
rm -f "$PUSH/.gitkeep"
install -m 755 "$MC_A64/mc" "$PUSH/mc"
install -m 755 "$TINY_A64" "$PUSH/tiny-ide"
install -m 755 "$A64/tcc-guest-aarch64" "$PUSH/tcc/bin/tcc"
"$TCC" -B"$SYSROOT" -o "$PUSH/tcc_test" "$REPO_ROOT/tcc/toaru/test.c" || die "cross tcc test"
"$TCC" -B"$SYSROOT" -o "$PUSH/hello" "$REPO_ROOT/tests/examples/tcc_hello.c" || die "cross tcc hello"
install -m 644 "$SYSROOT/crt0.o" "$SYSROOT/crti.o" "$SYSROOT/crtn.o" \
               "$SYSROOT/libc.a" "$SYSROOT/libtcc1.a" "$SYSROOT/liba64lite.a" "$PUSH/tcc/lib/"
cp -a "$SYSROOT/include" "$PUSH/tcc/include"
cp "$REPO_ROOT/tests/examples/"*.c "$PUSH/examples/"
cp "$REPO_ROOT/tcc/toaru/test.c" "$PUSH/examples/tcc_test.c"
cp "$NUKLEAR" "$PUSH/nuklear.h"

{
    cat <<'GUEST_EOF'
#!/bin/sh
# Compiles and runs all *.c in /extras/examples. Output goes to /tmp.
if not stat -q /extras/tcc/bin/tcc then echo "tcc is missing from the ramdisk"
if not stat -q /extras/tcc/bin/tcc then exit 1

GUEST_EOF
    for src in "$PUSH"/examples/*.c; do
        name=$(basename "$src" .c)
        printf 'echo "== /extras/examples/%s.c"\n' "$name"
        printf 'if stat -q "/tmp/%s" then rm "/tmp/%s"\n' "$name" "$name"
        printf '/bin/tcc -o "/tmp/%s" "/extras/examples/%s.c"\n' "$name" "$name"
        printf 'if stat -q "/tmp/%s" then "/tmp/%s"\n' "$name" "$name"
        printf 'if not stat -q "/tmp/%s" then echo "   tcc failed on /extras/examples/%s.c"\n\n' "$name" "$name"
    done
} > "$PUSH/compile_examples.sh"
chmod 755 "$PUSH/compile_examples.sh"

cat > "$PUSH/examples/README.txt" <<'GUEST_EOF'
Example sources for TinyCC (ARM64)
==================================

    tcc -o /tmp/hello /extras/examples/tcc_hello.c ; /tmp/hello
    /extras/compile_examples.sh

    mc /extras/examples
    tiny-ide /extras/examples/tcc_hello.c
GUEST_EOF
cat > "$PUSH/README.txt" <<'GUEST_EOF'
ARM64 ToaruOS + TinyCC + mini-commander + Tiny IDE
==================================================

    tcc -o /tmp/hello /extras/examples/tcc_hello.c ; /tmp/hello
    /extras/compile_examples.sh
    mc /
    tiny-ide /extras/examples/tcc_hello.c

/extras/tcc contains the sysroot used by run-arm64.sh, separate from the
newly compiled system libc. Payload belongs to local (UID/GID 1000).
GUEST_EOF

python3 -I - "$RAMDISK" "$PUSH" <<'PY'
import sys, tarfile
ramdisk, payload = sys.argv[1:]
def filt(ti):
    ti.uid = ti.gid = 1000
    return ti
with tarfile.open(ramdisk, 'a') as tf:
    tf.add(payload, arcname='extras', filter=filt)
    for name, target in [('bin/mc', '/extras/mc'),
                         ('bin/tcc', '/extras/tcc/bin/tcc'),
                         ('bin/tiny-ide', '/extras/tiny-ide')]:
        ti = tarfile.TarInfo(name)
        ti.type = tarfile.SYMTYPE
        ti.linkname = target
        tf.addfile(ti)
PY
gzip -9 -n -c "$RAMDISK" > "$BUILD/toaru-userland-arm64/ramdisk.igz"
echo "payload: ARM64 /extras ready"
