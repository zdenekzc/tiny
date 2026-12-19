#!/usr/bin/env bash
# prepare-payload.sh — add the run-toaru.sh payload to the TinyCC ramdisk.
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD="$REPO_ROOT/_build"
IMPORT="$REPO_ROOT/_import"
TCC="$BUILD/tcc-toaru/bin/x86_64-toaru-tcc"
TCC_GUEST="$BUILD/tcc-toaru/tcc-guest"
TEST_BIN="$BUILD/tcc-toaru/test"
SYSROOT="$BUILD/tcc-toaru/lib"
MC_SRC="$BUILD/minicmd/mini-commander"
MC_BIN="$BUILD/output/mc"
TINY_IDE_BIN="$BUILD/output/tiny-ide"
NUKLEAR="$IMPORT/nuklear-ide/nuklear.h"
PUSH="$BUILD/toaruos-tcc-payload"
RAMDISK="$BUILD/toaru-userland-tcc/ramdisk.tgz"

die() { echo "error: $*" >&2; exit 1; }
. "$REPO_ROOT/scripts/need.sh"
need git
need python3

[[ -x $TCC && -f $TCC_GUEST && -f $TEST_BIN ]] || die "run scripts/mktcc.sh first"
[[ -s $RAMDISK ]] || die "run toaruos-tcc/build-userland-tcc.sh first"

# Keep the same cached source layout as tests/run-toaru.sh. Never patch the
# pristine import; mc-toaru/build.sh works on the _build copy.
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
if [[ ! -x $MC_BIN ]]; then
    echo "== building mini-commander ..."
    "$REPO_ROOT/mc-toaru/build.sh" mc || die "mini-commander build"
fi
if [[ ! -x $TINY_IDE_BIN ]]; then
    echo "== building Tiny IDE for ToaruOS ..."
    "$REPO_ROOT/tiny-ide/build-toaru.sh" || die "Tiny IDE build"
fi
if [[ ! -s $NUKLEAR ]]; then
    echo "== fetching the Nuklear header ..."
    "$REPO_ROOT/nuklear-ide/fetch-nuklear.sh" || die "fetch-nuklear.sh"
fi

echo "== preparing /extras for the TinyCC ramdisk ..."
rm -rf "$PUSH"
mkdir -p "$PUSH/tcc/bin" "$PUSH/tcc/lib" "$PUSH/examples"
if [[ -d $REPO_ROOT/user ]]; then
    cp -a "$REPO_ROOT/user/." "$PUSH/"
fi
rm -f "$PUSH/.gitkeep"

install -m 755 "$MC_BIN"      "$PUSH/mc"
install -m 755 "$TINY_IDE_BIN" "$PUSH/tiny-ide"
install -m 755 "$TCC_GUEST"   "$PUSH/tcc/bin/tcc"
install -m 755 "$TEST_BIN"    "$PUSH/tcc_test"
install -m 644 "$SYSROOT/crt0.o" "$SYSROOT/crti.o" "$SYSROOT/crtn.o" \
               "$SYSROOT/libc.a" "$SYSROOT/libtcc1.a" "$PUSH/tcc/lib/"
cp -a "$SYSROOT/include" "$PUSH/tcc/include"
"$TCC" -B"$SYSROOT" -o "$PUSH/hello" \
    "$REPO_ROOT/tests/examples/tcc_hello.c" || die "cross tcc hello"
cp "$REPO_ROOT/tests/examples/"*.c "$PUSH/examples/"
cp "$REPO_ROOT/tcc/toaru/test.c" "$PUSH/examples/tcc_test.c"
cp "$NUKLEAR" "$PUSH/nuklear.h"

# esh has no for loop and splits commands at ';', so generate each command.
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
Example sources for TinyCC
==========================

Run them with:

    tcc -o /tmp/hello /extras/examples/tcc_hello.c ; /tmp/hello
    /extras/compile_examples.sh      (compiles and runs every *.c here)

mini-commander:

    mc /extras/examples      (also /bin/mc)

Tiny IDE (also /bin/tiny-ide):

    tiny-ide /extras/examples/tcc_hello.c
GUEST_EOF

cat > "$PUSH/README.txt" <<'GUEST_EOF'
ToaruOS + TinyCC + mini-commander + Tiny IDE
============================================

All files are part of the ramdisk under /extras — no disk needs to be
mounted and / stays clean for the desktop icons.

TinyCC inside ToaruOS (also available as /bin/tcc):

    tcc -o /tmp/hello /extras/examples/tcc_hello.c ; /tmp/hello
    /extras/compile_examples.sh

mini-commander:

    mc /            (also /bin/mc /)

Tiny IDE (also /bin/tiny-ide):

    tiny-ide /extras/examples/tcc_hello.c

/extras/tcc contains the whole sysroot (include/, lib/crt0.o, libc.a,
libtcc1.a); /extras/examples holds the example sources; /extras/hello is
a cross-compiled demo that runs without any guest-side compilation.
GUEST_EOF

python3 -I - "$RAMDISK" "$PUSH" <<'PY'
import os, sys, tarfile
ramdisk, payload = sys.argv[1:]
def filt(ti):
    # Match run-toaru.sh: the local user can edit examples and other payload.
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
gzip -9 -n -c "$RAMDISK" > "$BUILD/toaru-userland-tcc/ramdisk.igz"
echo "payload: /extras/{mc,tiny-ide,tcc,tcc_test,hello,examples,nuklear.h}"
