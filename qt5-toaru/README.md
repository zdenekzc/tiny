# Qt 5.6.3 for ToaruOS

Qt 5.6.3 (`_import/qt-everywhere-opensource-src-5.6.3.tar.xz`) ported to
ToaruOS 2.3.2 with the **host gcc/g++** (x86_64 Linux), in the same spirit as
[`scripts/gcc-toaru.sh`](../scripts/gcc-toaru.sh): no cross compiler driver is
used.  The method follows the Qt 4.4.3 port in `/abc/boef/toaru-qt`.

Two builds are supported: **QtCore, QtGui and QtWidgets** as static archives
(`libQt5*.a`) or as shared libraries (`libQt5*.so.5`) installed into
`/usr/lib`, with the `minimal` QPA platform plugin and the bundled
FreeType/HarfBuzz/PCRE/zlib/libpng.  X11, EGL, fbdev, D-Bus, OpenGL, CUPS and
the Linux-only kernel interfaces (futex/inotify/eventfd) are disabled.

## Status

Verified in ToaruOS 2.3.2 (headless QEMU, serial console).

Static build:

* `tests/core5` — QString/QStringList/QFile/qDebug, `QTimer`, event loop:
  `hello from "Qt_5.6.3_for_ToaruOS" sh: true pid: 74`.
* `tests/gui0` — `QGuiApplication` constructs with the minimal plugin.
* `tests/widgets5` — `QApplication`, `QWidget`, layout, label, button,
  `window.show()`, timer-driven quit:
  `platform: "minimal" fonts: 1 size: QSize(480, 200)`.

Shared build (libraries from `/usr/lib`, plugin from
`/usr/lib/qt5/plugins`, no `LD_LIBRARY_PATH`):

* the same three tests, plus `tests/gui1` (empty widget) and `tests/gui2`
  (plain child / `QLabel` text / `QPushButton`) — all finish their event
  loop, text rendering included.

The produced libraries:

```
_build/qt5-build/lib/libQt5Core.a            # static
_build/qt5-build/lib/libQt5Gui.a
_build/qt5-build/lib/libQt5Widgets.a
_build/qt5-build/plugins/platforms/libqminimal.a

_build/qt5-build-shared/lib/libQt5Core.so.5.6.3   # shared
_build/qt5-build-shared/lib/libQt5Gui.so.5.6.3
_build/qt5-build-shared/lib/libQt5Widgets.so.5.6.3
_build/qt5-build-shared/plugins/platforms/libqminimal.so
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
* `patches/qthread.toaru-finish.patch` — ToaruOS libc implements
  `pthread_cleanup_push/pop` as no-ops, so the `QThreadPrivate::finish()`
  handler never ran, `d->running` stayed true and every `QThread::wait()`
  blocked forever.  Explicitly call `finish()` after `run()`; without this,
  closing a `QFileDialog` froze the application while destroying its
  `QFileInfoGatherer` thread.
* `patches/qminimal.freetype-fonts.patch` — without FontConfig, let the
  minimal plugin use `QBasicFontDatabase` (bundled FreeType) so
  `QT_QPA_FONTDIR` TTFs work instead of only QPF2 files.
* `patches/src.pro.subset.patch` — build only Core/Gui/Widgets (no
  Network/Sql/Xml/Test/Concurrent/PrintSupport).
* `patches/generic.no-tuiotouch.patch` — the TUIO touch plugin needs
  QtNetwork, which is not built.
* `patches/qlogging.no-thread-local.patch` — ToaruOS `ld.so` does not
  allocate TLS for shared objects correctly; qlogging's `thread_local` flag
  becomes a plain `static bool` (the event loop is single-threaded for
  logging purposes here).
* `patches/linux-g++.cxx11.patch` — build the bootstrap qmake as C++11;
  current host GCC defaults to C++20, where its `requires` variable is a
  keyword.
* `patches/harfbuzz-ng.qsort-std.patch` — bundled HarfBuzz-ng calls
  `::qsort`; in a shared Qt that resolves to the broken ToaruOS libc qsort
  (pivot copy → endless loop on HarfBuzz's compare).  The patch uses
  `std::sort` instead.

## Shared build (variant B)

Shared Qt pays off when several applications use it: the code in
`libQt5Core/Gui/Widgets.so` is mapped once and, unlike the static build, the
QPA plugin is a real `.so` loaded through `dlopen`.

```sh
./qt5-toaru/scripts/make-sysroot.sh          # also extracts libc.so/ld.so
./qt5-toaru/scripts/build-qt5-shared.sh      # configure -shared + make
./qt5-toaru/scripts/build-tests-shared.sh    # tests/ against the .so files
./qt5-toaru/scripts/make-dyn-ramdisk.sh      # stage into a ToaruOS ramdisk
```

The shared build uses `hybrid/toaru-gcc-dyn` / `toaru-gxx-dyn` and the
`linux-toaru-g++-dyn` mkspec.  `make-dyn-ramdisk.sh` installs:

```
/usr/lib/libQt5Core.so.5.6.3 (+ .so.5/.so symlinks)
/usr/lib/libQt5Gui.so.5.6.3
/usr/lib/libQt5Widgets.so.5.6.3
/usr/lib/libstdc++.so.6.0.28      (from gcc_local)
/usr/lib/libtoaru-compat.so       (pthread/mmap/select/qsort shims)
/usr/lib/libpthread.so -> /lib/libc.so
/usr/lib/qt5/plugins/platforms/libqminimal.so
```

Qt is configured with `-prefix /usr -libdir /usr/lib
-plugindir /usr/lib/qt5/plugins`, so `QLibraryInfo` finds the plugin without
`QT_PLUGIN_PATH`; the ISO-like ramdisk is produced with the stock ramdisk as
the base (ownership preserved via fakeroot, same packing as
`mc-toaru/mkiso.sh`).

ToaruOS 2.3.2 `ld.so` constraints handled by the port:

* **SysV `DT_HASH` only** (the host `ld` defaults to `GNU_HASH`) — the dyn
  wrappers link everything with `-Wl,--hash-style=sysv`.
* **No `DT_RPATH`/`DT_RUNPATH`** — install into `/usr/lib` (or set
  `LD_LIBRARY_PATH`, which then has to include `/lib:/usr/lib`).
* **No symbol versioning** — harmless here: the libraries carry `VERDEF` but
  no `VERNEED`.
* **TLS is incomplete** — `global-dynamic` TLS relocations print
  `tls entry is unallocated?`; with `-ftls-model=initial-exec` the storage is
  allocated but a non-zero initializer is not copied.  Qt 5.6 itself only had
  the qlogging `thread_local` (patched out); libstdc++.so has one zero-init
  TLS slot (`std::call_once`) that Qt does not use.
* **qsort from `libc.so` is broken** (comparator gets a copy of the pivot).
  `libtoaru-compat.so` provides a safe `qsort`, and HarfBuzz is patched to
  use `std::sort`.

The dynamic wrappers link applications at `0x40000000` with
`PT_INTERP=/lib/ld.so` (the loader itself sits at `0x3F000000`), while
`libQt5*.so` are ordinary `ET_DYN` objects.  A shared-Qt application links
only `-lQt5Widgets -lQt5Gui -lQt5Core`; `libstdc++.so.6` and
`libtoaru-compat.so` come through `DT_NEEDED`.

## Yutani QPA plugin (visible windows, decorations)

`qpa/toaru/` implements the `toaru` QPA platform: a real Yutani window with
the ToaruOS client-side decoration library (`libtoaru_decorations.so`), so
the title bar with the usual minimize/maximize/close buttons, the resize
edges, title dragging and double-click maximize come from the desktop's
fancy theme.

```sh
./qt5-toaru/scripts/build-qpa-toaru.sh       # -> _build/qt5-qpa-toaru/libqtoaru.so
WITH_QTOARU=yes sh scripts/make-dyn-ramdisk.sh
# as an application:
QT_QPA_PLATFORM=toaru QT_QPA_FONTDIR=/extras/fonts ./app
```

Details:

* The Yutani window backing buffer is the Qt backing store; the content area
  is inset by `decor_get_bounds()` margins (fancy: 6 px left/right/bottom,
  33 px title bar; tiled windows use the decorator's exposed-edge margins).
* Windows are created lazily on the first `show()`: Qt creates two hidden
  helper QWindows before the real one, and creating Yutani windows for those
  used to leave stray decorated "Qt Application" windows.
* Server-driven resize is handled with the full protocol:
  `RESIZE_OFFER` -> `yutani_window_resize_accept` -> render decorations ->
  Qt geometry change + synchronous repaint (`flushWindowSystemEvents`) ->
  `yutani_window_resize_done`.  This paints the new buffer completely before
  the compositor swaps to it.  On mouse release the compositor sends one
  final offer with the *same* size; accepting it would swap in a fresh,
  unpainted buffer while Qt sees no geometry change and skips the repaint
  (the window showed sheared/garbled content).  That case copies the old
  window buffer into the new one instead of repainting.
* Input: keyboard and mouse events are translated to
  `QWindowSystemInterface` (including the ToaruOS keycodes from the Qt 4.4.3
  cmfb backend); the Yutani socket is drained by a `QSocketNotifier` plus a
  10 ms polling fallback.  Enter/leave events are synthesized when the
  pointer crosses between the content area and the decorations (Qt hover
  states and cursor changes need them), and a `QPlatformCursor` maps the Qt
  cursor shapes (arrow, I-beam, pointing hand, size cursors, drag, blank) to
  `YUTANI_CURSOR_TYPE_*`.
* Window kinds: `Qt::Popup`, `Qt::ToolTip`, `Qt::SplashScreen` and frameless
  windows are created without decorations.  Popups use the same native flags
  as ToaruOS menus (`NO_ANIMATION | DISALLOW_DRAG | DISALLOW_RESIZE` plus the
  transient parent wid) and live in the menu stack; tooltips also set
  `NO_STEAL_FOCUS` and `YUTANI_SHAPE_THRESHOLD_PASSTHROUGH`, so clicks reach
  the window below.  Dialogs use `DIALOG_ANIMATION` and are parented to their
  owner.  Before this, every combo-box dropdown and menu got a decorated
  title bar with minimize/maximize/close buttons.
* Hiding: Yutani has no hide request, so `setVisible(false)` closes the
  Yutani window and the next `show()` recreates it.  Popups hand focus back
  to their transient parent.  Previously a hidden `QMenu` stayed on screen
  with stale contents.
* Placement: when the application never called `move()`/`setGeometry()`
  (`QWindowPrivate::positionAutomatic`), the window is centered on the
  screen like the native ToaruOS applications.  The (0,0) default used to
  put the title bar under the top panel.
* Window state: `setWindowState()` drives the compositor's
  `MAXIMIZE`/`MINIMIZE` special requests; `RESIZE_OFFER` tile flags are
  reported back as `Qt::WindowMaximized`/`Qt::WindowNoState`.  Maximize and
  restore via the title bar or double-click keep Qt's state in sync.
* Decorations are re-flipped on all four decorated strips; the old code only
  flipped the title bar, so the side/bottom borders stayed stale after a
  focus change.  `raise()` uses the menu stack for popups and the top of the
  regular stack for windows — never `YUTANI_ZORDER_TOP`, which is the single
  panel slot.
* `WM_THEME=fancy` is selected if unset; `QTOARU_DEBUG=1` logs Yutani
  messages to `/dev/ttyS0`.

Tested on a 1440x900 graphical ToaruOS session (`tests/window5`):

* 800x600 and 1000x700 content windows (larger than 640x480) with decorated
  title bar and buttons;
* programmatic resize exercised the offer/accept/done path, programmatic
  move repositioned the decorated window;
* 30 screendumps during animated 800x600 <-> 1000x700 resizing and 20 during
  a move: every frame contained the fully painted window, no blank/black
  frames.

The window behaviour above was exercised interactively over QMP
(`input-send-event` absolute pointer + button events) with a qedit session:
opening menu-bar menus, closing them by choosing an item, opening the
`QFileDialog`, opening its combo-box popup, cancelling the dialog (no freeze),
and double-clicking the title bar to maximize/restore.  `window5` also
supports `QTOARU_WARP=x,y` and `QTWIN_ANIM=1` for scripted captures.

`tests/run-toaru.sh` now passes `NO_TUTORIAL=1` to `mc-toaru/mkiso.sh`, which
creates `/home/local/.tutorial-shown` in the ramdisk so the welcome dialog
does not cover the visible session (the tutorial was already disabled in the
Qt test ramdisk).

## Running qedit and the examples in ToaruOS

```sh
./tests/run-qt5.sh
```

builds the shared Qt, the QPA plugin and qedit, packs them together with the
same guest toolchain payload as `tests/run-toaru.sh` — TinyCC
(`/extras/tcc`), mini-commander (`/extras/mc`) and the example sources in
`/extras/examples` — into `_build/qt5-dyn-ramdisk.tgz`, and boots ToaruOS
with qedit started on `avl.c`.  `qedit`, `tcc` and `mc` are also on PATH as
`/bin/qedit`, `/bin/tcc` and `/bin/mc`, and the panel's **Tiny** submenu
(inside Applications) starts each of them; its `tcc` entry opens a Terminal
that prints tcc's usage and waits for Enter.

qedit has an **Examples** menu listing the `*.c` files found in
`/extras/examples` (override the directory with `QEDIT_EXAMPLES`).  Choosing
an entry opens the source and compiles/runs it with `/extras/tcc/bin/tcc`,
showing the compiler and program output in the Info pane; **F5** does the
same for the file in the current tab.  The run uses `fork`/`execv` directly
(ToaruOS's esh has no `&&`, and Qt's `QProcess`/forkfd does not work reliably
in the guest), and the QPA plugin sets `FD_CLOEXEC` on the Yutani socket so
child processes do not inherit the compositor connection.

## Building

```sh
./qt5-toaru/scripts/make-sysroot.sh     # ISO -> _build/qt5-sysroot + compat
./qt5-toaru/scripts/build-qt5.sh        # static: extract+configure+make
./qt5-toaru/scripts/build-qt5-shared.sh # shared (see above)
```

`build-qt5.sh` extracts `qtbase` from `_import/` if needed.  Useful
environment variables: `QT_SRC` (source tree), `QTB` (shadow build),
`TOARU_SYSROOT`, `TOARU_GCC_LOCAL`, `JOBS`.

Host tools (`bin/qmake`, `bin/moc`, `bin/rcc`, `bin/uic`) are built with the
native compiler through the `host_build` block of `mkspec/qmake.conf`; Qt's
C++ standard is pinned to C++11 because the target libstdc++ is 10.3.0.

## Building and running the tests

```sh
./qt5-toaru/scripts/build-tests.sh          # static: core5, widgets5 (+ TEST=gui0 ...)
./qt5-toaru/scripts/build-tests-shared.sh   # shared: core5, widgets5
```

The tests are ordinary qmake projects (`tests/*.pro`) built with
`$QTB/bin/qmake -spec .../mkspecs/linux-toaru-g++` (static) or
`linux-toaru-g++-dyn` (shared); the wrappers supply the crt, libc,
libstdc++ and the ELF padding.  `tests/gui1` (empty window) and `tests/gui2`
(child widget / label / button) are painting bisection helpers.
`make-dyn-ramdisk.sh` copies `_build/qt5-dyn-payload` (test binaries +
`fonts/DejaVuSans.ttf`) into `/extras`.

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
* Shared-build caveats: logging's grab flag is process-global (the patched
  qlogging), and TLS variables with non-zero initializers are unreliable;
  code that needs `thread_local` should use `QThreadStorage` (pthread keys)
  instead.  Every `DT_NEEDED` name must exist in `/usr/lib` (or
  `/lib`): `libQt5Core.so.5`, `libstdc++.so.6`, `libtoaru-compat.so`, plus
  the `/lib/libc.so` aliases for `libpthread.so`/`libdl.so`/`librt.so`.
