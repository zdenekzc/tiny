# Qt 5.6.3 for ToaruOS

Qt 5.6.3 (`_import/qt-everywhere-opensource-src-5.6.3.tar.xz`) ported to
ToaruOS 2.3.2 with the **host gcc/g++** (x86_64 Linux), in the same spirit as
[`scripts/gcc-toaru.sh`](../scripts/gcc-toaru.sh): no cross compiler driver is
used.  The method follows the Qt 4.4.3 port in `/abc/boef/toaru-qt`.

The build is static: **QtCore, QtGui and QtWidgets**, with the `minimal` QPA
platform plugin and the bundled FreeType/HarfBuzz/PCRE/zlib/libpng.  X11, EGL,
fbdev, D-Bus, OpenGL, CUPS and the Linux-only kernel interfaces
(futex/inotify/eventfd) are disabled.

## Status

Verified in ToaruOS 2.3.2 (headless QEMU, serial console):

* `tests/core5` — QString/QStringList/QFile/qDebug, `QTimer`, event loop:
  `hello from "Qt_5.6.3_for_ToaruOS" sh: true pid: 74`.
* `tests/gui0` — `QGuiApplication` constructs with the minimal plugin.
* `tests/widgets5` — `QApplication`, `QWidget`, layout, label, button,
  `window.show()`, timer-driven quit:
  `platform: "minimal" fonts: 1 size: QSize(480, 200)`.

The produced libraries:

```
_build/qt5-build/lib/libQt5Core.a
_build/qt5-build/lib/libQt5Gui.a
_build/qt5-build/lib/libQt5Widgets.a
_build/qt5-build/lib/libQt5PlatformSupport.a
_build/qt5-build/plugins/platforms/libqminimal.a
```

## How the build works

`hybrid/toaru-gcc` and `hybrid/toaru-gxx` are thin wrappers around the
**host** `gcc`/`g++`:

* compile with `-nostdinc` against the C++ headers of the cross `gcc_local`
  tree and the ToaruOS headers of the flat sysroot;
* link statically at `0x3F000000` with ToaruOS `crt0.o/crti.o/crtn.o` and
  `libc.a`, `libtoaru-compat.a`, plus the target `libstdc++.a`, `libgcc.a`
  and `crtbegin/crtend.o` from `gcc_local`;
* `-U__linux__ -D__toaru__` makes Qt see a generic Unix (`Q_OS_TOARU`,
  `Q_OS_UNIX`), so it selects the pthread mutex, the poll-based file system
  watcher and `QEventDispatcherUNIX` instead of the Linux-only
  futex/inotify/eventfd code;
* `toaru-elfpad.py` aligns the PT_LOAD segments the way the ToaruOS 2.3.2
  loader needs.

Only the target runtime archives and C++ headers are taken from `gcc_local`;
its compiler driver (`x86_64-pc-toaru-gcc`) is never invoked.

Two details in the link are easy to get wrong and are handled explicitly:

* **libc's constructor runs first.**  ToaruOS libc keeps its startup
  constructor (`_libc_init`, which sets `environ`) in `.ctors`; GNU ld merges
  that into `.init_array` *in link order*.  If `libc.a` is linked at the end
  (as usual), Qt's static constructors run before `_libc_init` and the first
  `getenv()` (QtGui does one while constructing the font/theme tables)
  dereferences a NULL `environ`.  The wrappers therefore put `libc.a` right
  after `crtbegin.o` *and* at the end, so `_libc_init` is the first
  `.init_array` entry.
* **Weak math stubs.**  The prebuilt `gcc_local` libstdc++ carries
  `math_stubs_float.o`/`math_stubs_long_double.o` (it was built when the
  ToaruOS libc had fewer math functions).  `build-compat.sh` copies
  libstdc++.a into the sysroot and weakens those two objects, so libc's
  strong `ceilf`/`floorf` win while the remaining float/long-double stubs
  stay available.

`compat/toaru-compat.c` is adapted from the Qt 4.4.3 port: condition variables
over a mutex and `usleep`, `select`/`pselect` over `poll`, `mmap` over
`malloc+pread`, pthread keys/once over `gettid`, `nanosleep`, `fsync`,
`statvfs`, thread-safe `getpw*_r`/`getgrgid_r`, wchar collation, and stubs
for inotify, SysV shm/sem, `fenv` and dnotify.  `compat/toaru-qsort.c`
replaces the `qsort.o` in `libc.a` (the ToaruOS qsort hands the comparator a
copy of the pivot, which makes Qt's address-tie-breaking comparators loop
forever).

The sysroot overlay in `sysroot/include/` adds the declarations and constants
the Qt 5 sources need but ToaruOS does not ship (`sys/mman.h` flags,
`sys/select.h`, `sys/statvfs.h`, `sys/file.h`, `pthread_condattr_t`,
`wchar.h` collation, `fenv.h`, `dlfcn.h` flags, ...).

## Patches to Qt

* `patches/qsystemdetection.toaru.patch` — define `Q_OS_TOARU` for
  `__toaru__` (Q_OS_UNIX follows automatically).
* `patches/qstring.no-wstring.patch` — compile the `std::wstring` helpers out:
  the target libstdc++ was configured without `_GLIBCXX_USE_WCHAR_T`.
* `patches/qcollator_posix.global-wchar.patch` — use the global `wcscoll`,
  `wcsxfrm`, `wcscmp` (the target `<cwchar>` has no `using` declarations).
* `patches/qeventdispatcher_unix.pipe-drain.patch` — `fcntl(F_SETFL,
  O_NONBLOCK)` is a no-op in ToaruOS, so drain the wake-up pipe with a single
  `read` instead of until EAGAIN.
* `patches/qminimal.freetype-fonts.patch` — without FontConfig, let the
  minimal plugin use `QBasicFontDatabase` (bundled FreeType) so
  `QT_QPA_FONTDIR` TTFs work instead of only QPF2 files.
* `patches/src.pro.subset.patch` — build only Core/Gui/Widgets (no
  Network/Sql/Xml/Test/Concurrent/PrintSupport).
* `patches/generic.no-tuiotouch.patch` — the TUIO touch plugin needs
  QtNetwork, which is not built.

## Building

```sh
./qt5-toaru/scripts/make-sysroot.sh     # ISO -> _build/qt5-sysroot + compat
./qt5-toaru/scripts/build-qt5.sh        # extract+configure+make (shadow build)
```

`build-qt5.sh` extracts `qtbase` from `_import/` if needed.  Useful
environment variables: `QT_SRC` (source tree), `QTB` (shadow build),
`TOARU_SYSROOT`, `TOARU_GCC_LOCAL`, `JOBS`.

Host tools (`bin/qmake`, `bin/moc`, `bin/rcc`, `bin/uic`) are built with the
native compiler through the `host_build` block of `mkspec/qmake.conf`; Qt's
C++ standard is pinned to C++11 because the target libstdc++ is 10.3.0.

## Building and running the tests

```sh
./qt5-toaru/scripts/build-tests.sh      # core5, widgets5 (+ TEST=gui0 ...)
```

The tests are ordinary qmake projects (`tests/*.pro`) built with
`$QTB/bin/qmake -spec .../mkspecs/linux-toaru-g++`; `toaru-gxx` supplies the
crt, libc, libstdc++ and the ELF padding.

A static Qt application must import the platform plugin (qmake's static
plugin scan also does this for a qmake project):

```cpp
#include <QtPlugin>
Q_IMPORT_PLUGIN(QMinimalIntegrationPlugin)
```

The minimal plugin creates a real font database only with the `enable_fonts`
option; `tests/widgets5` sets it itself:

```
QT_QPA_PLATFORM=minimal:enable_fonts
QT_QPA_FONTDIR=/extras/fonts        # TTFs, if you want text
```

## Limits / next steps

* `minimal` has no window system and no input; a ToaruOS QPA plugin
  (Yutani, like `cmfb/cmfb-yutani.c` in the Qt 4.4.3 port) is the next step
  for a visible desktop window.
* QtNetwork, QtSql, QtXml, QtTest, QtPrintSupport and QtConcurrent are not
  built yet (removed by `src.pro.subset.patch`).
* `QString::fromStdWString`/`toStdWString` are compiled out because the
  prebuilt target libstdc++ lacks wchar_t support.
* OpenGL, D-Bus, accessibility, ICU, FontConfig and CUPS are disabled.
