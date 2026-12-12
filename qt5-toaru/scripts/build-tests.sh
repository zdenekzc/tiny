#!/bin/bash
# build-tests.sh - build the Qt 5 smoke tests with the qmake from the Qt build.
#
#   sh scripts/build-tests.sh            # core5 and widgets5
#   TEST=core5 sh scripts/build-tests.sh
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/.." && pwd)
QTB=${QTB:-$ROOT/_build/qt5-build}
QT_SRC=${QT_SRC:-$ROOT/_build/qt5-src/qtbase}
SF=${TOARU_SYSROOT:-$ROOT/_build/qt5-sysroot}
TC=${TOARU_GCC_LOCAL:-/abc/tiny/_library/gcc_local}
STS=${STS:-$ROOT/_build/qt5-tests}
SPEC=$QT_SRC/mkspecs/linux-toaru-g++

export TOARU_QT_BIN="$HERE/hybrid"
export TOARU_SYSROOT="$SF" TOARU_GCC_LOCAL="$TC"
export LD_LIBRARY_PATH="$TC/x86_64-pc-linux-gnu/x86_64-pc-toaru/lib:$TC/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

[ -x "$QTB/bin/qmake" ] || { echo "missing $QTB/bin/qmake (run scripts/build-qt5.sh)"; exit 1; }
[ -f "$QTB/lib/libQt5Core.a" ] || { echo "missing Qt libraries in $QTB/lib"; exit 1; }

for t in ${TEST:-core5 widgets5}; do
    mkdir -p "$STS/$t"
    ( cd "$STS/$t" && "$QTB/bin/qmake" -spec "$SPEC" "$HERE/tests/$t.pro" && make -j"${JOBS:-4}" )
    echo "built $STS/$t/$t"
done
