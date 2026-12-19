#!/usr/bin/env bash
# build-arm64-tcc.sh — build complete ARM64 ToaruOS 2.3.2 with TinyCC.
#
#   ./tests/build-arm64-tcc.sh        # build, verify headless, open ramfb desktop
#   RUN=0 ./tests/build-arm64-tcc.sh  # build only (no QEMU)
#   DEMO=0 ./tests/build-arm64-tcc.sh # build and start without guest checks
#   VISIBLE=0 HEADLESS=1 ./tests/build-arm64-tcc.sh
#                                    # verify and leave a serial-only VM running
#
# Outputs:
#   _build/toaru-kernel-arm64/{misaka-kernel,bootstub}
#   _build/toaru-userland-arm64/{ramdisk.tgz,ramdisk.igz}
#
# Kernel, libc, libraries, Kuroko/bim, applications, ld.so and all six upstream
# ARM64 modules are compiled by aarch64-toaru-tcc. GNU binutils handles the
# assembly, archives and linker scripts. The /extras payload matches
# run-arm64.sh: mini-commander, Tiny IDE, guest tcc and examples.
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD="$REPO_ROOT/_build"
DOWNLOAD="$REPO_ROOT/_import/download"
TOARU_SRC="$DOWNLOAD/toaruos-src"
A64="$BUILD/tcc-toaru-aarch64"
KERNEL="$BUILD/toaru-kernel-arm64/misaka-kernel"
BOOTSTUB="$BUILD/toaru-kernel-arm64/bootstub"
INITRD="$BUILD/toaru-userland-arm64/ramdisk.igz"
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
need unzip
(( RUN == 0 )) || need qemu-system-aarch64

mkdir -p "$DOWNLOAD"
if [[ ! -d $TOARU_SRC/.git ]]; then
    echo "== downloading ToaruOS 2.3.2 sources ..."
    git clone --depth 1 --branch v2.3.2 \
        https://github.com/klange/toaruos.git "$TOARU_SRC" || die "git clone ToaruOS"
fi
if [[ ! -f $DOWNLOAD/aarch64-virt/ramdisk.igz ]]; then
    echo "== downloading the official ARM64 release (TinyCC sysroot) ..."
    if [[ ! -f $DOWNLOAD/aarch64-virt.zip ]]; then
        curl -L --fail -o "$DOWNLOAD/aarch64-virt.zip.part" \
            https://github.com/klange/toaruos/releases/download/v2.3.2/aarch64-virt.zip \
            || die "aarch64-virt.zip download"
        mv "$DOWNLOAD/aarch64-virt.zip.part" "$DOWNLOAD/aarch64-virt.zip"
    fi
    mkdir -p "$DOWNLOAD/aarch64-virt"
    unzip -oq "$DOWNLOAD/aarch64-virt.zip" -d "$DOWNLOAD/aarch64-virt" || die "unzip aarch64-virt"
fi
if [[ ! -x $A64/bin/aarch64-toaru-tcc || ! -f $A64/tcc-guest-aarch64 || ! -f $A64/lib/libtcc1.a ]]; then
    echo "== building the ARM64 cross and guest TinyCC ..."
    "$REPO_ROOT/scripts/mktcc-aarch64.sh" || die "mktcc-aarch64.sh"
fi

echo "== building the ARM64 kernel and bootstub with TinyCC ..."
sh "$REPO_ROOT/toaruos-tcc/build-kernel-arm64.sh"
echo "== building the complete ARM64 userland with TinyCC ..."
sh "$REPO_ROOT/toaruos-tcc/build-userland-arm64.sh"
echo "== adding mini-commander, Tiny IDE, guest tcc and examples ..."
bash "$REPO_ROOT/toaruos-tcc/prepare-arm64-payload.sh"
[[ -s $KERNEL && -s $BOOTSTUB && -s $INITRD ]] || die "missing ARM64 build outputs"
gzip -t "$INITRD"

if (( DEMO )); then
    bash "$REPO_ROOT/toaruos-tcc/check-arm64-guest.sh"
fi

if (( ! RUN )); then
    echo "== build complete (RUN=0):"
    echo "   $KERNEL"
    echo "   $BOOTSTUB"
    echo "   $INITRD"
    exit 0
fi

WORK="$BUILD/toaru-arm64-tcc-vm"
mkdir -p "$WORK"
if [[ -f $WORK/qemu.pid ]]; then
    old=$(cat "$WORK/qemu.pid" 2>/dev/null || true)
    if [[ -n $old && -r /proc/$old/cmdline ]] &&
       tr '\0' ' ' < "/proc/$old/cmdline" | grep -q "qemu-system-aarch64.*$WORK"; then
        kill "$old" 2>/dev/null || true
        sleep 1
    fi
fi
rm -f "$WORK/serial.in" "$WORK/serial.out" "$WORK/serial.log"
mkfifo "$WORK/serial.in" "$WORK/serial.out"

args=(-M virt -cpu cortex-a72 -m 4G -smp 4 -no-reboot
      -kernel "$BOOTSTUB"
      -fw_cfg name=opt/org.toaruos.initrd,file="$INITRD"
      -fw_cfg name=opt/org.toaruos.kernel,file="$KERNEL"
      -qmp "unix:$WORK/qmp.sock,server,nowait"
      -serial "pipe:$WORK/serial")
if (( FINAL_VISIBLE )); then
    if [[ -z ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]]; then
        echo "warning: no display, using serial-only mode" >&2
        FINAL_VISIBLE=0
        FINAL_HEADLESS=1
    else
        args+=(-display gtk -device ramfb -device virtio-tablet-pci -device virtio-keyboard-pci
               -append "root=/dev/ram0 migrate start=live-session ramfb vid=preset")
    fi
fi
if (( ! FINAL_VISIBLE )); then
    args+=(-display none
           -fw_cfg "name=opt/org.toaruos.gettyargs,string=-a local /dev/ttyS0 115200 xterm"
           -append "root=/dev/ram0 migrate start=--headless")
fi

qemu-system-aarch64 "${args[@]}" > "$WORK/qemu.log" 2>&1 &
qpid=$!
echo "$qpid" > "$WORK/qemu.pid"
cat "$WORK/serial.out" > "$WORK/serial.log" 2>/dev/null &
echo $! > "$WORK/cat.pid"
sleep 1
kill -0 "$qpid" 2>/dev/null || { cat "$WORK/qemu.log" >&2; die "QEMU failed to start"; }

echo "== ToaruOS ARM64 is running (pid $qpid; TCG desktop may take a minute)"
echo "   kernel:    $KERNEL"
echo "   bootstub:  $BOOTSTUB"
echo "   ramdisk:   $INITRD"
echo "   serial:    $WORK/serial.log"
if (( FINAL_VISIBLE )); then
    echo "   display:   GTK + ramfb"
else
    echo "   commands:  printf 'uname -a\\n' > $WORK/serial.in"
fi
echo "   stop:      kill \$(cat $WORK/qemu.pid)"
