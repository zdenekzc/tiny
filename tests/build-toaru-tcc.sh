#!/usr/bin/env bash
# build-toaru-tcc.sh — build the complete x86-64 ToaruOS 2.3.2 with TinyCC.
#
#   ./tests/build-toaru-tcc.sh       # build, verify headless, open the graphical session
#   RUN=0 ./tests/build-toaru-tcc.sh # build only (no QEMU)
#   DEMO=0 ./tests/build-toaru-tcc.sh # build and start without the smoke test
#   VISIBLE=0 HEADLESS=1 ./tests/build-toaru-tcc.sh
#                                    # verify headless, leave a headless VM running
#
# All ToaruOS C sources are compiled by _build/tcc-toaru/bin/x86_64-toaru-tcc:
# the kernel, libc, libraries, Kuroko/bim, applications, ld.so and modules.
# GNU binutils handles assembly, archives and the two linker scripts; GCC is
# used only by mktcc.sh to build the TinyCC compiler itself, not for ToaruOS.
#
# Outputs:
#   _build/toaru-kernel-tcc/kernel.mb
#   _build/toaru-userland-tcc/ramdisk.igz (and uncompressed ramdisk.tgz)
#
# The stock ISO is needed only for the control ramdisk of the standalone kernel
# build and for the initial TinyCC sysroot. The final userland ramdisk contains
# newly compiled static applications, not applications copied from the ISO.
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD="$REPO_ROOT/_build"
DOWNLOAD="$REPO_ROOT/_import/download"
ISO="$DOWNLOAD/image.iso"
TOARU_SRC="$DOWNLOAD/toaruos-src"
TCC_SRC="$DOWNLOAD/tinycc"
TCC="$BUILD/tcc-toaru/bin/x86_64-toaru-tcc"
KERNEL="$BUILD/toaru-kernel-tcc/kernel.mb"
INITRD="$BUILD/toaru-userland-tcc/ramdisk.igz"
VM="$REPO_ROOT/scripts/toaru-vm.sh"
RUN=${RUN:-1}
DEMO=${DEMO:-1}
VISIBLE=${VISIBLE:-1}
HEADLESS=${HEADLESS:-0}
FINAL_VISIBLE=$VISIBLE
FINAL_HEADLESS=$HEADLESS
(( RUN == 0 )) && DEMO=0

die() { echo "error: $*" >&2; exit 1; }
. "$REPO_ROOT/scripts/need.sh"
need git
need curl
need gcc
need python3
need gzip
need isoinfo
(( RUN == 0 )) || need qemu-system-x86_64

mkdir -p "$DOWNLOAD"
if [[ ! -f $ISO ]]; then
    echo "== downloading ToaruOS 2.3.2 ISO ..."
    curl -L --fail -o "$ISO.part" \
        https://github.com/klange/toaruos/releases/download/v2.3.2/image.iso \
        || die "ToaruOS ISO download"
    mv "$ISO.part" "$ISO"
fi
if [[ ! -d $TOARU_SRC/.git ]]; then
    echo "== downloading ToaruOS 2.3.2 sources ..."
    git clone --depth 1 --branch v2.3.2 \
        https://github.com/klange/toaruos.git "$TOARU_SRC" || die "git clone ToaruOS"
fi
if [[ ! -x $TCC || ! -f $BUILD/tcc-toaru/lib/libtcc1.a || ! -d $TCC_SRC/include ]]; then
    echo "== building the ToaruOS cross TinyCC ..."
    "$REPO_ROOT/scripts/mktcc.sh" || die "mktcc.sh"
fi

echo "== building the ToaruOS kernel with TinyCC ..."
sh "$REPO_ROOT/toaruos-tcc/build-kernel-tcc.sh"
echo "== building the complete ToaruOS userland with TinyCC ..."
sh "$REPO_ROOT/toaruos-tcc/build-userland-tcc.sh"
[[ -s $KERNEL && -s $INITRD ]] || die "build finished without kernel.mb/ramdisk.igz"
gzip -t "$INITRD"

VM_TEST_STARTED=0
cleanup() {
    if (( VM_TEST_STARTED )); then
        WORK="$BUILD/toaruos-tcc-demo-vm" "$VM" stop >/dev/null 2>&1 || true
    fi
}
trap cleanup EXIT

if (( DEMO )); then
    echo "== checking the complete TinyCC system in a headless VM ..."
    export WORK="$BUILD/toaruos-tcc-demo-vm"
    export KERNEL INITRD VISIBLE=0 HEADLESS=1
    "$VM" stop >/dev/null 2>&1 || true
    "$VM" start || die "starting the verification VM"
    VM_TEST_STARTED=1

    prompt=0
    answered=0
    for _ in $(seq 1 60); do
        if "$VM" log 5 2>/dev/null | grep -q 'root@livecd'; then
            prompt=1
            break
        fi
        # ttysize asks the terminal for its size. Its own timeout works, but an
        # immediate answer makes the automated boot deterministic.
        if (( ! answered )) && grep -Fq "$(printf '\033')[6n" "$WORK/out.log" 2>/dev/null; then
            "$VM" send "$(printf '\033[24;80R')" >/dev/null 2>&1 || true
            answered=1
        fi
        sleep 1
    done
    if (( ! prompt )); then
        "$VM" log 100 || true
        die "the TinyCC system did not reach root@livecd"
    fi

    "$VM" send 'echo TOARU_TCC_"OK"; uname -a; ps; hello; esh -v; echo TOARU_TCC_"DONE"'
    finished=0
    for _ in $(seq 1 20); do
        if grep -q 'TOARU_TCC_DONE' "$WORK/out.log" 2>/dev/null; then
            finished=1
            break
        fi
        sleep 1
    done
    (( finished )) || die "the guest did not finish the smoke-test commands"
    for expected in 'Misaka ' 'PID CMD' 'Hello, world.' 'esh 1.'; do
        grep -Fq "$expected" "$WORK/out.log" || die "missing guest output: $expected"
    done
    if grep -Eq 'Segmentation fault|Panic!|unsupported relocation|TRACE ' "$WORK/out.log"; then
        "$VM" log 100 || true
        die "the guest reported a boot/runtime failure"
    fi
    echo "== TinyCC guest smoke test passed: uname, ps, hello and esh -v"
    cleanup
    VM_TEST_STARTED=0
fi

if (( RUN )); then
    export WORK="$BUILD/toaruos-tcc-vm" KERNEL INITRD
    export VISIBLE="$FINAL_VISIBLE" HEADLESS="$FINAL_HEADLESS"
    "$VM" stop >/dev/null 2>&1 || true
    "$VM" start || die "starting ToaruOS"
    echo "== ToaruOS is running (WORK=$WORK)"
    echo "   serial log:  $WORK/out.log"
    if (( FINAL_HEADLESS )); then
        echo "   commands:    WORK=$WORK $VM send 'uname -a'"
    else
        echo "   display:     graphical QEMU window (live-session)"
    fi
    echo "   stop:        WORK=$WORK $VM stop"
else
    echo "== build complete (RUN=0):"
    echo "   $KERNEL"
    echo "   $INITRD"
fi
