TEMPLATE = lib
TARGET = qtoaru
CONFIG += plugin c++11
CONFIG -= app_bundle

QT += core-private gui-private platformsupport-private

SOURCES += main.cpp qtoaruintegration.cpp
HEADERS += qtoaruintegration.h
DISTFILES += toaru.json

# ToaruOS Yutani client and client-side decoration libraries.  The dyn
# mkspec adds $(TOARU_SYSROOT)/dyn to the library path; build-sysroot copies
# libtoaru_*.so there from the ISO ramdisk.
LIBS += -ltoaru_yutani -ltoaru_decorations
