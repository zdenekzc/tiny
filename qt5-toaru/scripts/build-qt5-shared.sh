#!/bin/bash
# build-qt5-shared.sh - build Qt 5.6.3 (qtbase: Core, Gui, Widgets) as SHARED
# libraries for ToaruOS, using the host gcc/g++ dynamic wrappers.
#
# The libraries are configured with prefix /usr, libdir /usr/lib and
# plugindir /usr/lib/qt5/plugins; `make install INSTALL_ROOT=...` can stage
# them into a ramdisk image (see make-dyn-ramdisk.sh).
#
# Environment: QT_SRC, QTB (default ../_build/qt5-build-shared), TOARU_SYSROOT,
# TOARU_GCC_LOCAL, JOBS.
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/.." && pwd)
QT_SRC=${QT_SRC:-$ROOT/_build/qt5-src/qtbase}
QTB=${QTB:-$ROOT/_build/qt5-build-shared}
SF=${TOARU_SYSROOT:-$ROOT/_build/qt5-sysroot}
TC=${TOARU_GCC_LOCAL:-/abc/tiny/_library/gcc_local}
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 2)}

export TOARU_QT_BIN="$HERE/hybrid"
export TOARU_SYSROOT="$SF" TOARU_GCC_LOCAL="$TC"
export LD_LIBRARY_PATH="$TC/x86_64-pc-linux-gnu/x86_64-pc-toaru/lib:$TC/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

if [ ! -d "$QT_SRC" ]; then
   QT_TGZ=${QT_TGZ:-$ROOT/_import/qt-everywhere-opensource-src-5.6.3.tar.xz}
   [ -f "$QT_TGZ" ] || { echo "missing Qt source tree $QT_SRC and archive $QT_TGZ"; exit 1; }
   mkdir -p "$(dirname "$QT_SRC")"
   tar -xf "$QT_TGZ" -C "$(dirname "$QT_SRC")" --strip-components=1 \
       qt-everywhere-opensource-src-5.6.3/qtbase || exit 1
fi
[ -d "$QT_SRC" ] || { echo "missing Qt source tree: $QT_SRC"; exit 1; }
[ -f "$SF/dyn/libc.so" ] || { echo "missing $SF/dyn/libc.so (rerun scripts/make-sysroot.sh)"; exit 1; }
[ -f "$SF/dyn/libtoaru-compat.so" ] || { echo "missing $SF/dyn/libtoaru-compat.so"; exit 1; }

mkdir -p "$QT_SRC/mkspecs/linux-toaru-g++-dyn"
cp "$HERE/mkspec/qmake-dyn.conf" "$QT_SRC/mkspecs/linux-toaru-g++-dyn/qmake.conf"
cp "$HERE/mkspec/qplatformdefs.h" "$QT_SRC/mkspecs/linux-toaru-g++-dyn/"

apply()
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
# The bootstrap qmake uses linux-g++, not the ToaruOS mkspec above.
apply "$HERE/patches/linux-g++.cxx11.patch"

mkdir -p "$QTB"
cd "$QTB"
if [ ! -f Makefile ] || [ ! -x bin/qmake ]; then
   "$QT_SRC/configure" \
      -opensource -confirm-license -release -shared \
      -xplatform linux-toaru-g++-dyn \
      -qpa minimal -no-qpa-platform-guard \
      -prefix /usr -libdir /usr/lib -plugindir /usr/lib/qt5/plugins \
      -hostprefix "$QTB/host" \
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

make -j"$JOBS" sub-src > make.log 2>&1 || { echo "Qt shared build failed (see $QTB/make.log)"; tail -40 make.log; exit 1; }

for lib in libQt5Core.so libQt5Gui.so libQt5Widgets.so; do
   [ -e "lib/$lib" ] || { echo "missing lib/$lib"; exit 1; }
done
ls -l lib/libQt5Core.so* lib/libQt5Gui.so* lib/libQt5Widgets.so*
echo "shared Qt 5.6.3 for ToaruOS: $QTB/lib"
