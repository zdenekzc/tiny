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

TOARU_SYSROOT="$SF" sh "$HERE/scripts/build-compat.sh"
echo "sysroot: $SF"
