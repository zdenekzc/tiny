#!/bin/sh
# build-compat.sh - fills the flat ToaruOS sysroot with our compatibility layer:
#   $TOARU_SYSROOT/libtoaru-compat.a   (pthreads, select over poll, mmap over
#                                       malloc+pread, syscalls Qt 5 expects)
#   $TOARU_SYSROOT/libc.a              with its qsort.o replaced (the ToaruOS
#                                       qsort hands the comparator a copy of the
#                                       pivot; Qt's comparators loop forever)
#   libm.a libpthread.a libdl.a librt.a symlinks to libc.a
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
SF=${TOARU_SYSROOT:?set TOARU_SYSROOT to the flat ToaruOS sysroot}
TC=${TOARU_GCC_LOCAL:-/abc/tiny/_library/gcc_local}
CC="$HERE/hybrid/toaru-gcc"
export TOARU_SYSROOT="$SF" TOARU_GCC_LOCAL="$TC"

[ -f "$SF/libc.a" ] || { echo "missing $SF/libc.a (run scripts/make-sysroot.sh)"; exit 1; }

"$CC" -O2 -w -c "$HERE/compat/toaru-compat.c" -o "$SF/toaru-compat.o"
ar cqs "$SF/libtoaru-compat.a" "$SF/toaru-compat.o"

cp -n "$SF/libc.a" "$SF/libc.a.orig" 2>/dev/null || true
"$CC" -O2 -w -c "$HERE/compat/toaru-qsort.c" -o "$SF/qsort.o"
ar r "$SF/libc.a" "$SF/qsort.o"

ln -sf libc.a "$SF/libm.a"
ln -sf libc.a "$SF/libpthread.a"
ln -sf libc.a "$SF/libdl.a"
ln -sf libc.a "$SF/librt.a"

# shared compat for dynamic Qt libraries: QtCore needs pthread_key_create,
# pthread_once, select, mmap, ... which ToaruOS libc.so does not export.
mkdir -p "$SF/dyn"
"$CC" -O2 -w -fPIC -c "$HERE/compat/toaru-compat.c" -o "$SF/dyn/toaru-compat-dyn.o"
# Qt libraries resolve qsort against their NEEDED list; libtoaru-compat.so is
# listed before libc.so, so this safe qsort (the ToaruOS one passes a copy of
# the pivot to the comparator and loops on Qt's address-tie-breaking compare)
# is what Qt's internal qSort gets.
"$CC" -O2 -w -fPIC -c "$HERE/compat/toaru-qsort.c" -o "$SF/dyn/qsort-dyn.o"
gcc -nostdlib -shared -Wl,--hash-style=sysv -Wl,-soname,libtoaru-compat.so \
    -Wl,--no-undefined -L"$SF/dyn" "$SF/dyn/toaru-compat-dyn.o" "$SF/dyn/qsort-dyn.o" -lc \
    -o "$SF/dyn/libtoaru-compat.so" || { echo "libtoaru-compat.so link failed"; exit 1; }
# libstdc++ was built for an older ToaruOS libc and carries stubs for the
# missing float/long-double math functions.  Some of them (ceilf, floorf) now
# exist in libc too, which makes the final link fail with multiple definitions.
# Weaken the stubs: libc's strong definitions win, the rest stay available.
if [ -f "$TC/x86_64-pc-toaru/lib/libstdc++.a" ]; then
    cp "$TC/x86_64-pc-toaru/lib/libstdc++.a" "$SF/libstdc++.a"
    TMPL=$(mktemp -d)
    ( cd "$TMPL" && ar x "$SF/libstdc++.a" math_stubs_float.o math_stubs_long_double.o 2>/dev/null \
        && objcopy --weaken math_stubs_float.o \
        && objcopy --weaken math_stubs_long_double.o \
        && ar r "$SF/libstdc++.a" math_stubs_float.o math_stubs_long_double.o )
    rm -rf "$TMPL"
fi

echo "compat: $SF/libtoaru-compat.a, qsort.o in libc.a"
