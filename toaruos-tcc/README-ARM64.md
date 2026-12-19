# Complete ARM64 ToaruOS built with TinyCC

Use the repository-level entry point:

```sh
./tests/build-arm64-tcc.sh                 # build, verify, open the graphical session
RUN=0 ./tests/build-arm64-tcc.sh           # build only
DEMO=0 ./tests/build-arm64-tcc.sh          # build and start without guest checks
VISIBLE=0 HEADLESS=1 ./tests/build-arm64-tcc.sh  # leave a serial-only VM running
```

The script downloads the ToaruOS sources and official `aarch64-virt.zip` when
needed. The release supplies only the initial cross-TinyCC sysroot; the final
ramdisk is built from source. `scripts/mktcc-aarch64.sh` uses the verified
TinyCC revision `79ba990875c3c316f8cd06672896063e38f40887` and
`tcc/toaru/tcc-aarch64-toaru.patch`.

## Outputs

```text
_build/toaru-kernel-arm64/misaka-kernel
_build/toaru-kernel-arm64/bootstub
_build/toaru-userland-arm64/ramdisk.igz
_build/toaru-userland-arm64/ramdisk.tgz
```

QEMU uses `-M virt -cpu cortex-a72`. The graphical session uses `ramfb`,
`virtio-tablet-pci` and `virtio-keyboard-pci`. The headless session logs in as
`local` on `/dev/ttyS0` and writes `$WORK/serial.log`.

## What is built

- 57 kernel and 3 bootstub C sources;
- 167 libc sources;
- 33 sources from `lib/`;
- 42 Kuroko library/module sources, interpreter and bim;
- 143 applications;
- `linker.c`;
- all six modules enabled by upstream for aarch64: `ac97`, `dospart`, `e1000`,
  `ext2`, `iso9660` and `test`.

Applications are statically linked against the newly built `libc.a`,
`libtoaru.a`, `libkuroko.a`, `liba64lite.a` and `libtcc1.a`. GNU `as`, `ld`,
`ar` and `ranlib` handle assembly, archives and linker scripts. Host GCC is used
only to build TinyCC itself, not ToaruOS.

## ARM64-specific compatibility

`patch-kernel-arm64.py` replaces system-register, cache, barrier, FPU and other
inline assembly with GNU as helpers in `kernel-rt-aarch64.S` and
`bootstub-rt-aarch64.S`. It also replaces the `this_core` register variable with
`TPIDR_EL1` and supplies limits and compiler-version definitions.

`libc-rt-aarch64.S` supplies `setjmp`, `longjmp`, `sqrt`, `__builtin_inf(f)`,
`__builtin_fabs` and the spinlock helpers. `__sync_lock_test_and_set` forwards
to `__aarch64_swp4_acq` with the register order expected by libatomic (pointer
in `x1`, value in `w0`).

The ARM64-specific TinyCC patch adds `svc #imm16` to the assembler, which the
libc syscall macros require. The pinned revision matches the kernel and full
userland tested in this directory.

`patch-userland-arm64.py` includes the generic static-userland fixes (direct
JPEG/PNG decoders, static panel widgets and decorations, libc-first constructor
ordering, Yutani VLA messages, nested comparators and `qsort` VLA handling) and
replaces the ARM64 cache/barrier instructions in `ac97` and `e1000` with GNU as
helpers. ARM64 `setjmp` and `sqrt` are assembled separately.

## Payload

`prepare-arm64-payload.sh` adds the same layout as `run-arm64.sh`:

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

`/bin/mc`, `/bin/tcc` and `/bin/tiny-ide` are symlinks. Payload files belong to
UID/GID 1000 (`local`) so the examples are editable in Tiny IDE. Files from
`user/` are copied into `/extras` too.

## Verification

`check-arm64-guest.sh` boots the resulting kernel and ramdisk, waits for
`local@livecd` and checks `uname`, `hello`, `esh -v`, `/extras/hello`,
`/extras/tcc_test`, in-guest compilation of `tcc_hello.c` and all examples via
`/extras/compile_examples.sh`. A QEMU screendump also confirmed the Welcome
window, wallpaper, desktop icons and populated top panel. Tiny IDE built and
ran `tcc_hello.c` with F5, producing `1+2+...+10 = 55`.
