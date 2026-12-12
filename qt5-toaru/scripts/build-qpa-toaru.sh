#!/bin/bash
# build-qpa-toaru.sh - build the ToaruOS/Yutani QPA plugin against the shared Qt.
#
# Result: _build/qt5-qpa-toaru/libqtoaru.so
# The platform is selected with QT_QPA_PLATFORM=toaru.
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/.." && pwd)
QTB=${QTB:-$ROOT/_build/qt5-build-shared}
QT_SRC=${QT_SRC:-$ROOT/_build/qt5-src/qtbase}
SF=${TOARU_SYSROOT:-$ROOT/_build/qt5-sysroot}
TC=${TOARU_GCC_LOCAL:-/abc/tiny/_library/gcc_local}
OUT=${OUT:-$ROOT/_build/qt5-qpa-toaru}
SPEC=$QT_SRC/mkspecs/linux-toaru-g++-dyn

export TOARU_QT_BIN="$HERE/hybrid"
export TOARU_SYSROOT="$SF" TOARU_GCC_LOCAL="$TC"
export LD_LIBRARY_PATH="$TC/x86_64-pc-linux-gnu/x86_64-pc-toaru/lib:$TC/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

[ -x "$QTB/bin/qmake" ] || { echo "missing $QTB/bin/qmake (run scripts/build-qt5-shared.sh)"; exit 1; }
[ -e "$QTB/lib/libQt5Gui.so" ] || { echo "missing shared Qt in $QTB/lib"; exit 1; }
[ -f "$SF/dyn/libtoaru_yutani.so" ] || { echo "missing $SF/dyn/libtoaru_yutani.so (rerun make-sysroot.sh)"; exit 1; }

mkdir -p "$OUT"
cd "$OUT"
"$QTB/bin/qmake" -spec "$SPEC" "$HERE/qpa/toaru/toaru.pro"
make -j"${JOBS:-4}"
ls -l libqtoaru.so
echo "QPA plugin: $OUT/libqtoaru.so"
