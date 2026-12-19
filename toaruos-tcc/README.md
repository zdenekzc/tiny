# Complete x86-64 ToaruOS built with TinyCC

This directory contains the TinyCC-only C build of ToaruOS 2.3.2. Use the
repository-level entry point:

```sh
./tests/build-toaru-tcc.sh                 # build, verify, open the graphical session
RUN=0 ./tests/build-toaru-tcc.sh           # build only
DEMO=0 ./tests/build-toaru-tcc.sh          # build and start without the smoke test
VISIBLE=0 HEADLESS=1 ./tests/build-toaru-tcc.sh  # leave a headless VM running
```

The entry point downloads the ToaruOS ISO/source checkout and builds the cross
TinyCC through `scripts/mktcc.sh` when they are missing. The cached checkout in
`_import/download/` is never patched. Each build uses a disposable source copy
under `_build/`.

## Outputs

```text
_build/toaru-kernel-tcc/kernel.mb
_build/toaru-kernel-tcc/misaka-kernel.64
_build/toaru-kernel-tcc/ramdisk.tgz          # stock control userland
_build/toaru-userland-tcc/ramdisk.igz        # complete TinyCC userland
_build/toaru-userland-tcc/ramdisk.tgz        # uncompressed form
_build/toaru-userland-tcc/summary.txt
```

To start the result manually:

```sh
KERNEL="$PWD/_build/toaru-kernel-tcc/kernel.mb" \
INITRD="$PWD/_build/toaru-userland-tcc/ramdisk.igz" \
WORK="$PWD/_build/toaruos-tcc-vm" \
VISIBLE=0 HEADLESS=1 ./scripts/toaru-vm.sh start
```

Stop that VM with the same `WORK` and `./scripts/toaru-vm.sh stop`.

## run-toaru.sh payload

After building the userland, `tests/build-toaru-tcc.sh` runs
`prepare-payload.sh`. It builds mini-commander and Tiny IDE when needed and adds
this layout to the ramdisk:

```text
/extras/mc
/extras/tiny-ide
/extras/tcc/{bin/tcc,include,lib}
/extras/tcc_test
/extras/hello
/extras/examples/*.c
/extras/compile_examples.sh
/extras/nuklear.h
```

`/bin/mc`, `/bin/tcc` and `/bin/tiny-ide` are symlinks to those payload files.
The `/extras/tcc` sysroot is the same one used by `run-toaru.sh`; it is separate
from the newly compiled system libc. Payload files belong to UID/GID 1000
(`local`), so the graphical user can edit the examples. Files from the
repository's `user/` directory are copied into `/extras` as well.

## What is built

All ToaruOS C is compiled by `x86_64-toaru-tcc`:

- 57 kernel C sources;
- 167 libc sources;
- 33 sources from `lib/`;
- 42 Kuroko library/module sources, the interpreter and bim;
- 143 applications;
- `linker.c`;
- 16 x86-64 modules.

Applications are statically linked against the newly built `libc.a`,
`libtoaru.a` and `libkuroko.a`. The final userland ramdisk does not take
application binaries from the release ISO. GNU `as`, `ld`, `ar` and `ranlib`
handle assembly, the two linker scripts and archives. Host GCC is used by
`mktcc.sh` to build TinyCC itself, not to compile ToaruOS.

## Compatibility changes

`patch-kernel.py` replaces GCC inline assembly and builtins with the helpers in
`kernel-rt-x86_64.S`, prepares the x87/SSE startup state and generates the
required header definitions. `ap-bootstrap-x86_64.S` contains the AP startup
code that cannot be expressed as TinyCC C.

The patched module loader accepts TinyCC's `R_X86_64_PLT32` and
`R_X86_64_GOTPCREL` relocations. Undefined calls receive a nearby absolute-jump
trampoline through caller-saved `r11`. Converting those calls directly to PC32
would overflow: modules start at `0xffffffff80000000`, while this kernel is
linked near 1 MiB.

`patch-userland.py` selects the existing scalar `NO_SSE` paths, moves nested
comparators to file scope, replaces unsupported C constructs and supplies x87
and setjmp helpers in `libc-rt-x86_64.S`. In `esh`, `qsort(commands, ...)`
avoids TinyCC's incorrect `&VLA` result (the address of a local pointer slot
instead of the array storage). The original libc quicksort remains in use.
`patch-kuroko.py` handles the compiler-version macro, the `clz` builtin-name
collision and bim's UTF-32 literal.

Static applications cannot load JPEG/PNG decoders, panel widgets or decoration
themes with `dlopen`. The patch registers the copies already present in
`libtoaru.a` directly, including all eight panel widgets and the fancy theme.
It also initializes libc before walking `.ctors`: the icon-cache and menu
constructors use stdio and may otherwise run before `_libc_init`, which made
`panel` and `file-browser` crash before `main`. The VLA allocation macros for
Yutani advertisements and clipboard messages use array decay instead of
TinyCC's invalid `&VLA` address; both clients and the compositor must be rebuilt
with the same header.

## Verification

`tests/build-toaru-tcc.sh` boots the resulting kernel and complete ramdisk in a
headless QEMU VM, waits for `root@livecd` and checks `uname -a`, `ps`, `hello`
and `esh -v`. `check-guest.sh` also runs `tcc_test`, compiles `tcc_hello.c` and
all other examples inside the guest. With `PAYLOAD_TEST=1`, it also checks
mini-commander's command line and F9/F10 handling and builds/runs the example
from Tiny IDE with F5. The interactive checks are opt-in because serial-terminal
timing is slower and less deterministic than the compiler checks. Startup
modules must load without relocation errors or a kernel panic. The graphical
session is the default; use `VISIBLE=0 HEADLESS=1` for a
serial-only VM. The graphical build was also checked with a QEMU `screendump`:
the wallpaper, desktop icons, notifications, populated top panel and the
"Welcome to ToaruOS!" tutorial window appear without PEX errors.
