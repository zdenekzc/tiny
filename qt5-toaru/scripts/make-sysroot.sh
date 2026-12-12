#!/bin/sh
# make-sysroot.sh - a flat ToaruOS sysroot for the host-gcc Qt 5 build:
#   $TOARU_SYSROOT/include/   ToaruOS headers + the Qt port additions
#   $TOARU_SYSROOT/crt0.o crti.o crtn.o libc.a   from the ToaruOS ISO
#   $TOARU_SYSROOT/libtoaru-compat.a             see compat/
#
# Defaults: /abc/tiny/_import/download/image.iso -> _build/qt5-sysroot
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/.." && pwd)
SF=${TOARU_SYSROOT:-$ROOT/_build/qt5-sysroot}
ISO=${TOARU_ISO:-$ROOT/_import/download/image.iso}

[ -f "$ISO" ] || { echo "missing ISO: $ISO"; exit 1; }

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

ISO="$ISO" OUT="$TMP/lib" INC="$TMP/inc" sh "$ROOT/scripts/mklibc.sh"

mkdir -p "$SF/include"
cp "$TMP/lib/crt0.o" "$TMP/lib/crti.o" "$TMP/lib/crtn.o" "$TMP/lib/libc.a" "$SF/"
cp -a "$TMP/inc/." "$SF/include/"
# our overlay wins over the stock headers (new stubs, declarations, constants)
cp -a "$HERE/sysroot/include/." "$SF/include/"

# dynamic ToaruOS runtime for the shared Qt build (ld.so, libc.so, libm.so)
mkdir -p "$SF/dyn"
isoinfo -R -i "$ISO" -x /ramdisk.igz > "$TMP/r.igz" || { echo "cannot extract ramdisk.igz"; exit 1; }
mkdir -p "$TMP/dynroot"
gzip -dc "$TMP/r.igz" | tar xf - -C "$TMP/dynroot" \
    lib usr/lib/libgcc_s.so.1 2> /dev/null
cp "$TMP/dynroot/lib/libc.so" "$TMP/dynroot/lib/ld.so" "$TMP/dynroot/lib/libm.so" "$SF/dyn/"
cp "$TMP/dynroot"/lib/libtoaru_*.so "$SF/dyn/" 2> /dev/null || true
cp "$TMP/dynroot/usr/lib/libgcc_s.so.1" "$SF/dyn/" 2> /dev/null || true
# -lpthread/-ldl/-lrt all resolve to libc.so on ToaruOS
ln -sf libc.so "$SF/dyn/libpthread.so"
ln -sf libc.so "$SF/dyn/librt.so"
ln -sf libc.so "$SF/dyn/libdl.so"
ln -sf libgcc_s.so.1 "$SF/dyn/libgcc_s.so"

TOARU_SYSROOT="$SF" sh "$HERE/scripts/build-compat.sh"
echo "sysroot: $SF"
