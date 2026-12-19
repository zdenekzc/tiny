#!/usr/bin/env bash
# build-toaru-tcc.sh — build the complete x86-64 ToaruOS 2.3.2 with TinyCC.
#
#   ./tests/build-toaru-tcc.sh       # build, verify headless, open the graphical session
#   RUN=0 ./tests/build-toaru-tcc.sh # build only (no QEMU)
#   DEMO=0 ./tests/build-toaru-tcc.sh # build and start without the smoke test
#   PAYLOAD_TEST=1 ./tests/build-toaru-tcc.sh
#                                    # also run MC/Tiny IDE interactive UI checks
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
# prepare-payload.sh then adds the run-toaru.sh payload under /extras:
# mini-commander, Tiny IDE, guest tcc, tcc_test, hello and all examples.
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
PAYLOAD_TEST=${PAYLOAD_TEST:-0}
export PAYLOAD_TEST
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
if [[ ! -x $TCC || ! -f $BUILD/tcc-toaru/lib/libtcc1.a || ! -d $TCC_SRC/include ||
      ! -f $BUILD/tcc-toaru/tcc-guest || ! -f $BUILD/tcc-toaru/test ]]; then
    echo "== building the ToaruOS cross TinyCC ..."
    "$REPO_ROOT/scripts/mktcc.sh" || die "mktcc.sh"
fi

echo "== building the ToaruOS kernel with TinyCC ..."
sh "$REPO_ROOT/toaruos-tcc/build-kernel-tcc.sh"
echo "== building the complete ToaruOS userland with TinyCC ..."
sh "$REPO_ROOT/toaruos-tcc/build-userland-tcc.sh"
echo "== adding mini-commander, Tiny IDE, guest tcc and examples ..."
bash "$REPO_ROOT/toaruos-tcc/prepare-payload.sh"
[[ -s $KERNEL && -s $INITRD ]] || die "build finished without kernel.mb/ramdisk.igz"
gzip -t "$INITRD"

if (( DEMO )); then
    bash "$REPO_ROOT/toaruos-tcc/check-guest.sh"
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
