# qedit.pro - the qedit editor for ToaruOS, shared Qt 5.6.3
#
#   build with the qt5-toaru toolchain (see scripts/build-tests-shared.sh):
#
#   mkdir -p ../_build/qedit-toaru && cd ../_build/qedit-toaru
#   TOARU_QT_BIN=../../qt5-toaru/hybrid \
#   TOARU_SYSROOT=../../_build/qt5-sysroot \
#   TOARU_GCC_LOCAL=/abc/tiny/_library/gcc_local \
#   LD_LIBRARY_PATH=/abc/tiny/_library/gcc_local/x86_64-pc-linux-gnu/x86_64-pc-toaru/lib:/abc/tiny/_library/gcc_local/lib \
#   ../../_build/qt5-build-shared/bin/qmake -spec ../../_build/qt5-src/qtbase/mkspecs/linux-toaru-g++-dyn ../../qedit/qedit.pro
#   make -j4
#
# The support files (ifc.h, opt, code-utils, utils) stay in the qt-headers
# tree, like in the Linux makefile.

QT = core gui widgets
CONFIG += console c++11
CONFIG -= app_bundle
TARGET = qedit

DEFINES += USE_AREA USE_FILES USE_GREP

QH = /abc/qt-headers

INCLUDEPATH += $$PWD $$QH/qview $$QH/utils $$QH/gram $$QH/cmm $$QH/cminirt

SOURCES += \
    view-main.cc \
    view.cc \
    edit.cc \
    tree.cc \
    prop.cc \
    info.cc \
    colorbutton.cc \
    toolbutton.cc \
    area.cc \
    files.cc \
    grep.cc \
    $$QH/qview/opt.cc \
    $$QH/qview/code-utils.cc \
    $$QH/utils/conv.cc \
    $$QH/utils/str.cc \
    $$QH/utils/inf.cc \
    $$QH/utils/textio.cc \
    $$QH/utils/envio.cc

HEADERS += \
    view.h \
    edit.h \
    tree.h \
    prop.h \
    info.h \
    colorbutton.h \
    toolbutton.h \
    area.h \
    files.h \
    grep.h \
    $$QH/qview/ifc.h \
    $$QH/qview/opt.h \
    $$QH/qview/code-utils.h
