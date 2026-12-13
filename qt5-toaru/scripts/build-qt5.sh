#!/bin/bash
# build-qt5.sh - build Qt 5.6.3 (qtbase: Core, Gui, Widgets) for ToaruOS with
# the HOST gcc/g++ through the wrappers in hybrid/.
#
#   QT_SRC=/path/to/qtbase sh scripts/build-qt5.sh
#   JOBS=12 sh scripts/build-qt5.sh
#
# Environment:
#   QT_SRC        qtbase source tree (default ../_build/qt5-src/qtbase)
#   QTB           shadow build directory (default ../_build/qt5-build)
#   TOARU_SYSROOT flat sysroot (default ../_build/qt5-sysroot)
#   TOARU_GCC_LOCAL  cross runtime tree (default /abc/tiny/_library/gcc_local)
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/.." && pwd)
QT_SRC=${QT_SRC:-$ROOT/_build/qt5-src/qtbase}
QTB=${QTB:-$ROOT/_build/qt5-build}
SF=${TOARU_SYSROOT:-$ROOT/_build/qt5-sysroot}
TC=${TOARU_GCC_LOCAL:-/abc/tiny/_library/gcc_local}
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 2)}

export TOARU_QT_BIN="$HERE/hybrid"
export TOARU_SYSROOT="$SF" TOARU_GCC_LOCAL="$TC"
export LD_LIBRARY_PATH="$TC/x86_64-pc-linux-gnu/x86_64-pc-toaru/lib:$TC/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

if [ ! -d "$QT_SRC" ]; then
   QT_TGZ=${QT_TGZ:-$ROOT/_import/qt-everywhere-opensource-src-5.6.3.tar.xz}
   [ -f "$QT_TGZ" ] || { echo "missing Qt source tree $QT_SRC and archive $QT_TGZ"; exit 1; }
   echo "extracting qtbase from $QT_TGZ ..."
   mkdir -p "$(dirname "$QT_SRC")"
   tar -xf "$QT_TGZ" -C "$(dirname "$QT_SRC")" --strip-components=1 \
       qt-everywhere-opensource-src-5.6.3/qtbase || exit 1
fi
[ -d "$QT_SRC" ] || { echo "missing Qt source tree: $QT_SRC"; exit 1; }
[ -f "$SF/libc.a" ] || { echo "missing $SF/libc.a (run scripts/make-sysroot.sh)"; exit 1; }

mkdir -p "$QT_SRC/mkspecs/linux-toaru-g++"
cp "$HERE/mkspec/qmake.conf" "$HERE/mkspec/qplatformdefs.h" "$QT_SRC/mkspecs/linux-toaru-g++/"

apply()   # patch file
{
   if patch -p1 -N -s -d "$QT_SRC" --dry-run < "$1" > /dev/null 2>&1
   then patch -p1 -N -s -d "$QT_SRC" < "$1" && echo "patched: $(basename "$1")"
   else echo "already applied: $(basename "$1")"
   fi
}
apply "$HERE/patches/qsystemdetection.toaru.patch"
apply "$HERE/patches/qeventdispatcher_unix.pipe-drain.patch"
apply "$HERE/patches/qthread.toaru-finish.patch"
apply "$HERE/patches/qstring.no-wstring.patch"
apply "$HERE/patches/qcollator_posix.global-wchar.patch"
apply "$HERE/patches/qlogging.no-thread-local.patch"
apply "$HERE/patches/harfbuzz-ng.qsort-std.patch"
apply "$HERE/patches/src.pro.subset.patch"
apply "$HERE/patches/generic.no-tuiotouch.patch"
apply "$HERE/patches/qminimal.freetype-fonts.patch"

mkdir -p "$QTB"
cd "$QTB"
if [ ! -f Makefile ]; then
   "$QT_SRC/configure" \
      -opensource -confirm-license -release -static \
      -xplatform linux-toaru-g++ \
      -qpa minimal -no-qpa-platform-guard \
      -prefix "$QTB/install" -hostprefix "$QTB/host" \
      -nomake examples -nomake tests -nomake tools \
      -no-pch -no-rpath -no-use-gold-linker \
      -no-opengl -no-xcb -no-eglfs -no-kms -no-gbm -no-directfb -no-linuxfb \
      -no-mirclient -no-evdev -no-tslib -no-libinput -no-gstreamer \
      -no-openssl -no-dbus -no-glib -no-icu -no-cups -no-iconv -no-fontconfig \
      -qt-zlib -qt-libpng -no-libjpeg -no-gif -qt-freetype -qt-harfbuzz -qt-pcre \
      -no-accessibility -no-sql-sqlite -no-sql-sqlite2 \
      -no-feature-sharedmemory -no-feature-systemsemaphore \
      > configure.log 2>&1 || { tail -40 configure.log; exit 1; }
fi

make -j"$JOBS" sub-src > make.log 2>&1 || { echo "Qt build failed (see $QTB/make.log)"; tail -40 make.log; exit 1; }

for lib in libQt5Core.a libQt5Gui.a libQt5Widgets.a; do
   [ -f "lib/$lib" ] || { echo "missing lib/$lib"; exit 1; }
done
ls -l lib/libQt5Core.a lib/libQt5Gui.a lib/libQt5Widgets.a
echo "Qt 5.6.3 for ToaruOS: $QTB/lib"
