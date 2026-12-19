#!/bin/sh
# build-userland-arm64.sh - ARM64 ToaruOS libc and userland compiled by TinyCC.
# No GCC is used for ToaruOS C. GNU as handles CRT/setjmp/sqrt assembly and GNU
# ld handles ld.so's linker script. Applications are statically linked against
# the newly built libc.a and libtoaru.a, so the ramdisk does not depend on
# applications from the release archive.
#
#   sh toaruos-tcc/build-userland-arm64.sh
#     => _build/toaru-userland-arm64/{base,ramdisk.tgz,ramdisk.igz,summary.txt}
#
# The kernel is build-kernel-arm64.sh. Kuroko/bim are handled separately below
# when their submodules are present; all C files of libc, lib, apps, linker and
# aarch64 modules are always built.
set -e
cd "$(dirname "$0")/.." || exit 2
TOP=$(pwd)
B=$TOP/_build/toaru-userland-arm64
SRC=$B/src
OBJ=$B/obj
SYS=$B/sysroot
BASE=$B/base
TCC=${TCC:-$TOP/_build/tcc-toaru-aarch64/bin/aarch64-toaru-tcc}
TCCSRC=${TCCSRC:-$TOP/_import/download/tinycc}
TCCLIB=$(dirname "$(dirname "$TCC")")/lib
AS=${AS:-aarch64-linux-gnu-as}
LD=${LD:-aarch64-linux-gnu-ld}
AR=${AR:-aarch64-linux-gnu-ar}
RANLIB=${RANLIB:-aarch64-linux-gnu-ranlib}
die() { echo "build-userland-arm64.sh: $*" >&2; exit 2; }

[ -x "$TCC" ] || die "missing $TCC"
[ -d "$TOP/_import/download/toaruos-src" ] || die "missing _import/download/toaruos-src"
[ -d "$TCCSRC/include" ] || die "missing TinyCC headers in $TCCSRC/include"
[ -f "$TCCLIB/libtcc1.a" ] || die "missing $TCCLIB/libtcc1.a"
for t in "$AS" "$LD" python3 gzip; do command -v "$t" >/dev/null 2>&1 || die "missing $t"; done

# 1. Disposable sources with both the kernel-header and userland patches.
mkdir -p "$B"
if [ ! -f "$SRC/libc/main.c" ] || ! grep -q __tcc_a64_sqrt "$SRC/libc/arch/aarch64/bad.c" 2>/dev/null ||
   ! grep -q '__arch_get_tpidr_el1' "$SRC/base/usr/include/kernel/process.h" 2>/dev/null ||
   ! grep -q 'qsort(commands, shell_commands_len' "$SRC/apps/esh.c" 2>/dev/null ||
   ! grep -q 'Static builds carry the image decoders' "$SRC/lib/graphics.c" 2>/dev/null ||
   ! grep -q 'constr != _libc_init' "$SRC/libc/main.c" 2>/dev/null ||
   ! grep -q 'Statically linked widgets from libtoaru.a' "$SRC/apps/panel.c" 2>/dev/null ||
   ! grep -q '(void \*)_yutani_tmp_ ## LINE' "$SRC/base/usr/include/toaru/yutani-internal.h" 2>/dev/null ||
   ! grep -q '__arch_dc_ivac_dsb_sy(addr);' "$SRC/modules/e1000.c" 2>/dev/null; then
   rm -rf "$SRC"
   cp -a "$TOP/_import/download/toaruos-src" "$SRC"
   python3 "$TOP/toaruos-tcc/patch-kernel-arm64.py" "$SRC" > "$B/patch-kernel.log" ||
      { cat "$B/patch-kernel.log" >&2; die "patch-kernel-arm64.py"; }
   python3 "$TOP/toaruos-tcc/patch-userland-arm64.py" "$SRC" > "$B/patch-userland.log" ||
      { cat "$B/patch-userland.log" >&2; die "patch-userland-arm64.py"; }
fi
if [ ! -f "$SRC/kuroko/src/kuroko.c" ] || [ ! -f "$SRC/bim/bim.c" ]; then
   git -C "$SRC" submodule update --init kuroko bim > "$B/submodules.log" 2>&1 ||
      { cat "$B/submodules.log" >&2; die "git submodule update --init kuroko bim"; }
fi
python3 "$TOP/toaruos-tcc/patch-kuroko.py" "$SRC" > "$B/patch-kuroko.log" 2>&1 ||
   { cat "$B/patch-kuroko.log" >&2; die "patch-kuroko.py"; }

# 2. A sysroot made from source headers, not from the release ISO.
rm -rf "$OBJ" "$SYS" "$BASE"
mkdir -p "$OBJ" "$SYS/include" "$BASE"
cp -a "$SRC/base/." "$BASE/"
mkdir -p "$BASE"/{bin,dev,tmp,proc,lib,cdrom,var,mod,lib/kuroko,usr/lib,usr/bin}
cp -a "$SRC/base/usr/include/." "$SYS/include/"
cp "$TCCSRC"/include/*.h "$SYS/include/"
cp "$TCCLIB/libtcc1.a" "$TCCLIB/liba64lite.a" "$SYS/"
"$RANLIB" "$SYS/libtcc1.a"

CF="-B$SYS -w -I$SRC -I$SRC/apps -I$SRC/base/usr/include -DNO_SSE=1"
compile() { # compile <output-prefix> <source> [extra TinyCC arguments]
   out=$1; src=$2; shift 2
   "$TCC" $CF "$@" -c -o "$OBJ/$out.o" "$src" > "$OBJ/$out.log" 2>&1 ||
      { cat "$OBJ/$out.log" >&2; die "TinyCC failed: ${src#$SRC/}"; }
   [ -s "$OBJ/$out.o" ] || die "empty object: $out"
}
name_of() { echo "$1" | sed 's|/|_|g; s|\.c$||'; }

# 3. CRT and the ARM64 setjmp/sqrt helpers are assembly, not GCC objects.
for a in crt0 crti crtn; do
   "$AS" -c "$SRC/libc/arch/aarch64/$a.S" -o "$SYS/$a.o" || die "as $a.S"
   cp "$SYS/$a.o" "$BASE/lib/$a.o"
done
"$AS" -c "$TOP/toaruos-tcc/libc-rt-aarch64.S" -o "$OBJ/libc_zz_runtime.o" || die "as libc runtime"

# 4. All libc C sources, including math, wide characters, pthreads and dlfcn.
n=0
for f in $(find "$SRC/libc" -name '*.c' | grep -v x86_64 | sort); do
   rel=${f#$SRC/}; out=libc_$(name_of "$rel")
   compile "$out" "$f"
   n=$((n+1))
done
"$AR" rcs "$SYS/libc.a" "$OBJ"/libc_*.o || die "ar libc.a"
cp "$SYS/libc.a" "$BASE/lib/libc.a"
cp "$SYS/liba64lite.a" "$BASE/lib/liba64lite.a"
echo "libc: $n C sources + crt0/crti/crtn + ARM64 setjmp/sqrt by TinyCC/GNU as"
echo "$n" > "$B/libc.count"

# 5. All Toaru libraries in one static archive. NO_SSE selects their existing
# scalar graphics/JPEG implementations instead of GCC's SSE intrinsics.
n=0
for f in $(find "$SRC/lib" -maxdepth 1 -name '*.c' | sort); do
   rel=${f#$SRC/}; out=lib_$(name_of "$rel")
   compile "$out" "$f"
   n=$((n+1))
done
# rline.c already contains the small rline_exp_for_python wrapper; the separate
# rline_exp.c is built above but must not duplicate it in the combined archive.
"$AR" rcs "$SYS/libtoaru.a" $(find "$OBJ" -maxdepth 1 -name 'lib_*.o' ! -name 'lib_lib_rline_exp.o' | sort) || die "ar libtoaru.a"
cp "$SYS/libtoaru.a" "$BASE/lib/libtoaru.a"
compile util_libm "$SRC/util/libm.c"
"$AR" rcs "$BASE/lib/libm.a" "$OBJ/util_libm.o" || die "ar libm.a"
echo "lib: $n C sources, static libtoaru.a"
echo "$n" > "$B/lib.count"

# 5b. Kuroko: the interpreter and every bundled C module form one static library.
# Bim and calculator link against the same objects; no release libkuroko is used.
cp -a "$SRC/kuroko/src/kuroko" "$SYS/include/kuroko"
rm -rf "$BASE/usr/include/kuroko"
cp -a "$SRC/kuroko/src/kuroko" "$BASE/usr/include/kuroko"
n=0
for f in $(find "$SRC/kuroko/src" -maxdepth 1 -name '*.c' | grep -v '/kuroko.c$' | sort) \
         $(find "$SRC/kuroko/src/modules" -maxdepth 1 -name '*.c' | sort); do
   rel=${f#$SRC/}; out=kuroko_$(name_of "$rel")
   compile "$out" "$f" -I"$SRC/kuroko/src" -DKRK_STATIC_ONLY=1
   n=$((n+1))
done
"$AR" rcs "$SYS/libkuroko.a" "$OBJ"/kuroko_*.o || die "ar libkuroko.a"
cp "$SYS/libkuroko.a" "$BASE/lib/libkuroko.a"
KRLIBS='BUNDLED(dis);BUNDLED(fileio);BUNDLED(gc);BUNDLED(locale);BUNDLED(math);BUNDLED(os);BUNDLED(_pheap);BUNDLED(poll);BUNDLED(random);BUNDLED(socket);BUNDLED(stat);BUNDLED(time);BUNDLED(timeit);BUNDLED(wcwidth);'
"$TCC" $CF -I"$SRC/kuroko/src" -DKRK_STATIC_ONLY=1 "-DKRK_BUNDLE_LIBS=$KRLIBS" \
   -o "$BASE/bin/kuroko" "$SRC/kuroko/src/kuroko.c" -L"$SYS" -lkuroko -ltoaru -la64lite > "$OBJ/kuroko-main.log" 2>&1 ||
   { cat "$OBJ/kuroko-main.log" >&2; die "TinyCC compile/link failed: kuroko"; }
"$TCC" $CF -I"$SRC/kuroko/src" -I"$SRC/bim" -DKRK_STATIC_ONLY=1 -DGIT_TAG='"1fefa9e"' \
   -o "$BASE/bin/bim" "$SRC/bim/bim.c" -L"$SYS" -lkuroko -ltoaru -la64lite > "$OBJ/bim.log" 2>&1 ||
   { cat "$OBJ/bim.log" >&2; die "TinyCC compile/link failed: bim"; }
mkdir -p "$BASE/usr/share/bim" "$BASE/lib/kuroko"
cp -a "$SRC/bim/syntax" "$SRC/bim/themes" "$SRC/bim/site" "$BASE/usr/share/bim/"
cp -a "$SRC/kuroko/modules/." "$BASE/lib/kuroko/"
echo "kuroko: $n library/module C sources + interpreter + bim"
echo "$n" > "$B/kuroko.count"

# 6. Every C application is compiled and statically linked with the new libc.
n=0
: > "$B/apps.list"
for f in $(find "$SRC/apps" -maxdepth 1 -name '*.c' | sort); do
   rel=${f#$SRC/}; app=$(basename "$f" .c); out=app_$(name_of "$rel")
   extra=
   [ "$app" != calculator ] || extra=-lkuroko
   "$TCC" $CF -o "$BASE/bin/$app" "$f" -L"$SYS" $extra -ltoaru -la64lite > "$OBJ/$out.log" 2>&1 ||
      { cat "$OBJ/$out.log" >&2; die "TinyCC compile/link failed: $rel"; }
   [ -s "$BASE/bin/$app" ] || die "empty application: $app"
   echo "$app" >> "$B/apps.list"
   n=$((n+1))
done
for f in "$SRC"/apps/*.sh "$SRC"/apps/*.krk; do
   [ -f "$f" ] || continue
   install -m 755 "$f" "$BASE/bin/$(basename "$f")"
done
ln -sfn esh "$BASE/bin/sh"
ln -sfn julia "$BASE/bin/mandelbrot"
ln -sfn grep "$BASE/bin/fgrep"
ln -sfn crc32 "$BASE/bin/cksum"
install -m 755 "$SRC/util/auto-dep.krk" "$BASE/bin/auto-dep.krk"
echo "apps: $n C sources compiled and linked"
echo "$n" > "$B/apps.count"

# 7. The dynamic loader itself is statically linked with GNU ld and its link.ld.
compile linker_linker "$SRC/linker/linker.c"
sed -e 's|\*(\.text)|*(.text)\n\t\t*(.init)\n\t\t*(.fini)|' \
    -e 's|\*(\.rodata)|*(.rodata)\n\t\t*(.data.ro)|' \
    -e 's|\*(\.data)|*(.data)\n\t\t*(.got)\n\t\t*(.got.plt)|' \
    -e 's|\*(\.init_array);|*(.init_array)\n\t\t*(.ctors)|' \
    "$SRC/linker/link.ld" > "$B/linker.ld"
$LD -static -z max-page-size=0x1000 -T "$B/linker.ld" \
   -o "$BASE/lib/ld.so" "$SYS/crt0.o" "$SYS/crti.o" "$OBJ/linker_linker.o" \
   "$SYS/libc.a" "$SYS/liba64lite.a" "$SYS/libtcc1.a" "$SYS/crtn.o" > "$B/linker-link.log" 2>&1 ||
   { cat "$B/linker-link.log" >&2; die "ld ld.so"; }
echo "linker: linker.c compiled by TinyCC, ld.so linked"

# 8. The six modules enabled by upstream for aarch64 remain relocatable objects.
n=0
for f in $(grep -l '@package aarch64' "$SRC"/modules/*.c | sort); do
   rel=${f#$SRC/}; mod=$(basename "$f" .c); out=module_$(name_of "$rel")
   compile "$out" "$f" -D_KERNEL_ -DKERNEL_ARCH=aarch64
   cp "$OBJ/$out.o" "$BASE/mod/$mod.ko"
   n=$((n+1))
done
echo "modules: $n C sources"
echo "$n" > "$B/modules.count"

# 9. Text configuration, an uncompressed tar ramdisk and its gzip-compressed form.
(cd "$SRC" && sh util/generate-etc-issue.sh) > "$BASE/etc/issue"
(cd "$SRC" && sh util/generate-etc-os-release.sh) > "$BASE/etc/os-release"
python3 -I - "$BASE" "$B/ramdisk.tgz" <<'PY'
import os, sys, tarfile
base, output = sys.argv[1:]
users = {'root': 0, 'local': 1000, 'guest': 1001}
restricted = {'etc/master.passwd': 0o600, 'etc/sudoers': 0o600,
              'tmp': 0o777, 'var': 0o755, 'bin/sudo': 0o4555, 'bin/gsudo': 0o4555}
def filt(ti):
    ti.uid = ti.gid = 0
    if ti.name.startswith('home/'):
        user = ti.name.split('/')[1]
        ti.uid = ti.gid = users.get(user, 0)
        if ti.name.count('/') == 1:
            ti.mode &= ~0o7
    elif ti.name in restricted:
        ti.mode = restricted[ti.name]
    return ti
with tarfile.open(output, 'w') as tf:
    tf.add(base, arcname='/', filter=filt)
    for name, target in [('bin/sh', 'esh'), ('bin/mandelbrot', 'julia'),
                         ('bin/fgrep', 'grep'), ('bin/cksum', 'crc32')]:
        ti = tarfile.TarInfo(name)
        ti.type = tarfile.SYMTYPE
        ti.linkname = target
        tf.addfile(ti)
PY

gzip -9 -n -c "$B/ramdisk.tgz" > "$B/ramdisk.igz"

{
   echo "libc $(cat "$B/libc.count") C sources"
   echo "lib $(cat "$B/lib.count") C sources"
   echo "kuroko $(cat "$B/kuroko.count") library/module C sources + interpreter + bim"
   echo "apps $(cat "$B/apps.count") C sources"
   echo "linker 1 C source"
   echo "modules $(cat "$B/modules.count") C sources"
   echo "static libc.a + libtoaru.a; no release userland binaries"
} > "$B/summary.txt"
cat "$B/summary.txt"
echo "build-userland-arm64.sh: $B/ramdisk.tgz, $B/ramdisk.igz"
