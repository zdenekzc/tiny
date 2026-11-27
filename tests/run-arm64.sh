#!/usr/bin/env bash
# ------------------------------------------------------------
# "One-click" ToaruOS ARM64 in QEMU — the aarch64 counterpart of
# tests/run-toaru.sh:
#
#   ./tests/run-arm64.sh
#
# What the script does (everything can be deleted and run again at any time):
#   1. downloads the official aarch64-virt.zip from the ToaruOS 2.3.2 release
#      into _import/download/ and extracts bootstub + misaka-kernel +
#      ramdisk.igz (a local ./scripts/build-toaruos.sh -a native build is
#      used instead only when the release cannot be downloaded),
#   2. builds TinyCC for aarch64 ToaruOS (scripts/mktcc-aarch64.sh) and
#      repacks the ramdisk with the payload: /extras/tcc (guest tcc + whole
#      sysroot), /extras/examples with the sample sources, a cross-compiled
#      /extras/hello, mini-commander (/extras/mc, /bin/mc symlink) and
#      a /bin/tcc symlink (see tcc/toaru/README-aarch64.md),
#      NOTE: when a payload component fails to COMPILE (TinyCC, mini-commander,
#      tiny-ide, nuklear-ide, the cross hello), the script prints a prominent
#      warning and CONTINUES — ToaruOS itself is always built and booted, only
#      the missing component (and what depends on it) is left out of the
#      ramdisk, and the automatic check skips it,
#   3. starts a HEADLESS (no window) control VM on the serial line and
#      verifies that the guest reaches the login prompt, answers commands
#      and compiles/runs tcc_hello.c with the in-guest tcc,
#   4. starts a VISIBLE ToaruOS ARM64 in QEMU and leaves it running.
#
# Differences from the x86_64 run-toaru.sh, dictated by the aarch64 port:
#   - no ISO exists for aarch64: bootstub + misaka-kernel + ramdisk.igz are
#     handed to QEMU through fw_cfg (kernel8.img is for a Raspberry Pi 400),
#   - the aarch64 kernel has no block device driver (kernel/arch/aarch64/
#     virtio.c implements input devices only), so there is no /share disk
#     and no prebuilt payload (mc, tcc) — the guest userland is the one
#     built into ramdisk.igz,
#   - toaru-vm.sh is x86_64-only, so this script talks to QEMU through a
#     serial pipe directly.
#
# Shutdown:  ./scripts/toaru-vm.sh stop   (works: kills the last-started QEMU)  or
#            pkill -f qemu-system-aarch64
#
# Optional environment variables:
#   VISIBLE=0     no QEMU window (serial line only; automatic check still runs)
#   DEMO=0        skip the automatic control VM
# ------------------------------------------------------------

set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD_DIR="${REPO_ROOT}/_build"
IMPORT_DIR="${REPO_ROOT}/_import"
WORK="${BUILD_DIR}/work-arm64"

VISIBLE=${VISIBLE:-1}
DEMO=${DEMO:-1}

die() { echo "error: $*" >&2; exit 1; }

# big_warn <component> <line>... — an UNMISSABLE warning that a payload
# component failed to compile.  Per design the build does NOT stop: ToaruOS
# itself still boots, only the missing component (and whatever depends on
# it) is left out of the ramdisk.
big_warn() {
    local comp=$1; shift
    {
        echo
        echo "********************************************************************************"
        echo "***  VAROVÁNÍ / WARNING: kompilace „${comp}“ SELHALA — build pokračuje bez něj."
        local l
        for l in "$@"; do
            echo "***  ${l}"
        done
        echo "********************************************************************************"
        echo
    } >&2
}

. "$REPO_ROOT/scripts/need.sh"   # need(): dependency check with package-install hints

need qemu-system-aarch64
need curl
need unzip
need fakeroot

# ------------------------------------------------------- 1) artefacts
# The official v2.3.2 release ships aarch64-virt.zip with exactly the three
# artifacts this script boots (verified 2026-11-17).  A LOCAL build (made by
# ./scripts/build-toaruos.sh -a, with toaruos-patches applied — e.g. the
# virtio keyboard keys fix) is preferred when present, because it fixes
# upstream issues the release kernel has; the release is the fallback.
REL_DIR="${IMPORT_DIR}/download/aarch64-virt"
REL_ZIP="${IMPORT_DIR}/download/aarch64-virt.zip"
REL_URL="https://github.com/klange/toaruos/releases/download/v2.3.2/aarch64-virt.zip"

if [[ -d "${BUILD_DIR}/toaruos-native-aarch64/src" ]] ||
   [[ -d "${BUILD_DIR}/toaruos-docker-aarch64/src" ]]; then
    echo "== using the local ToaruOS aarch64 build (toaruos-patches applied)"
fi

if [[ ! -f "${REL_DIR}/misaka-kernel" ]]; then
    if [[ ! -f "${REL_ZIP}" ]]; then
        echo "== downloading the official aarch64-virt.zip ..."
        mkdir -p "${IMPORT_DIR}/download"
        curl -L --fail -o "${REL_ZIP}.part" "${REL_URL}" \
            || { rm -f "${REL_ZIP}.part"; REL_ZIP=""; }
        [[ -n "${REL_ZIP}" ]] && mv "${REL_ZIP}.part" "${REL_ZIP}"
    fi
    if [[ -f "${REL_ZIP}" ]]; then
        mkdir -p "${REL_DIR}"
        unzip -o "${REL_ZIP}" -d "${REL_DIR}" > /dev/null || die "unzip aarch64-virt.zip"
    fi
fi

SRC=""
if [[ -d "${BUILD_DIR}/toaruos-native-aarch64/src" ]]; then
    SRC="${BUILD_DIR}/toaruos-native-aarch64/src"
elif [[ -d "${BUILD_DIR}/toaruos-docker-aarch64/src" ]]; then
    SRC="${BUILD_DIR}/toaruos-docker-aarch64/src"
elif [[ -f "${REL_DIR}/bootstub" && -f "${REL_DIR}/misaka-kernel" &&
        -f "${REL_DIR}/ramdisk.igz" ]]; then
    SRC="${REL_DIR}"
fi

if [[ -z "${SRC}" || ! -f "${SRC}/bootstub" || ! -f "${SRC}/misaka-kernel" ||
      ! -f "${SRC}/ramdisk.igz" ]]; then
    echo "== ARM64 artefacts missing — building with ./scripts/build-toaruos.sh -a native ..."
    "${REPO_ROOT}/scripts/build-toaruos.sh" -a native || die "build-toaruos.sh -a native"
    if [[ -d "${BUILD_DIR}/toaruos-native-aarch64/src" ]]; then
        SRC="${BUILD_DIR}/toaruos-native-aarch64/src"
    elif [[ -d "${BUILD_DIR}/toaruos-docker-aarch64/src" ]]; then
        SRC="${BUILD_DIR}/toaruos-docker-aarch64/src"
    else
        die "unable to locate the ARM64 build output after building"
    fi
fi
for f in bootstub misaka-kernel ramdisk.igz; do
    [[ -f "${SRC}/${f}" ]] || die "missing ${f} in ${SRC}"
done
echo "== artefacts: ${SRC}"

# --------------------------------------------- 2) payload inside the ramdisk
# The guest gets the same /extras treatment as the x86_64 ISO: a guest tcc
# with the whole sysroot under /extras/tcc (plus a /bin/tcc symlink), the
# example sources and a cross-compiled hello.  The stock release ramdisk is
# repacked into _build/ramdisk-a64.tgz; the kernel and bootstub stay stock.
TCC_A64="${BUILD_DIR}/tcc-toaru-aarch64"
RAMDISK_A64="${BUILD_DIR}/ramdisk-a64.tgz"
PUSH_A64="${BUILD_DIR}/push-a64"
MC_A64="${BUILD_DIR}/output/mc-aarch64"

# ---- payload components: a failure is a prominent warning, NOT the end of
# the build.  Whatever did compile still goes into the ramdisk, ToaruOS boots
# regardless, and the automatic check below only verifies what exists.
if [[ ! -x "${TCC_A64}/tcc-guest-aarch64" || ! -f "${TCC_A64}/lib/libtcc1.a" ]]; then
    echo "== building TinyCC for aarch64 ToaruOS ..."
    if ! "${REPO_ROOT}/scripts/mktcc-aarch64.sh"; then
        big_warn TinyCC \
            "no aarch64 cross tcc and no guest tcc — /bin/tcc will be missing and" \
            "tiny-ide / mini-commander cannot be cross-compiled in this run either." \
            "ToaruOS ARM64 itself still boots."
    fi
fi

# Nuklear IDE: compiled by the aarch64-unknown-toaru gcc from the local build
# tree (see tcc/toaru/README-aarch64.md); the IDE is a static Yutani program.
# The toolchain only exists after ./scripts/build-toaruos.sh -a native — skip
# with a note instead of failing the whole run when it is not there.
NUKLEAR_IDE_A64="${BUILD_DIR}/output/nuklear-ide-toaru-aarch64"
TC_LOCAL="${BUILD_DIR}/toaruos-native-aarch64/gcc_local"
NS_A64="${BUILD_DIR}/netsurf-a64/netsurf-3.11"
if [[ ! -x "${NUKLEAR_IDE_A64}" && -x "${TC_LOCAL}/bin/aarch64-unknown-toaru-gcc" ]]; then
    echo "== building Nuklear IDE for aarch64 ToaruOS ..."
    if ! { PATH="${TC_LOCAL}/bin:$PATH" \
    LD_LIBRARY_PATH="${TC_LOCAL}/x86_64-pc-linux-gnu/aarch64-unknown-toaru/lib:${TC_LOCAL}/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
    SYSROOT="${TCC_A64}/lib" TOARU_SRC="${SRC}" \
    CC=aarch64-unknown-toaru-gcc LD=aarch64-unknown-toaru-ld AR=aarch64-unknown-toaru-ar \
    ARCH_FLAGS="-fno-stack-protector" LINK_EMU="-m elf64toaru_aarch64" LINK_BASE=0x400000 \
    EXTRA_LINK="-la64lite" OUT="${NUKLEAR_IDE_A64}" \
        "${REPO_ROOT}/nuklear-ide/toaru/build.sh"; }; then
        big_warn "Nuklear IDE (aarch64)" \
            "/extras/nuklear-ide will be missing in the guest." \
            "ToaruOS ARM64 itself still boots."
    fi
fi
if [[ ! -x "${NUKLEAR_IDE_A64}" ]]; then
    echo "note: Nuklear IDE for aarch64 not built (missing ${TC_LOCAL}) — /extras/nuklear-ide will be missing"
fi

# Tiny IDE: the ncurses IDE over the shared mc-toaru curses shim, plain C —
# the aarch64 cross tcc compiles it with the same recipe as the x86_64 one.
TINY_IDE_A64_DIR="${BUILD_DIR}/output/tiny-ide-aarch64"
TINY_IDE_A64="${TINY_IDE_A64_DIR}/tiny-ide"
if [[ ! -x "${TINY_IDE_A64}" && ! -x "${TCC_A64}/bin/aarch64-toaru-tcc" ]]; then
    echo "note: Tiny IDE skipped — no aarch64 cross tcc to compile it with"
fi
if [[ ! -x "${TINY_IDE_A64}" && -x "${TCC_A64}/bin/aarch64-toaru-tcc" ]]; then
    echo "== building Tiny IDE for aarch64 ToaruOS ..."
    if ! { TCC="${TCC_A64}/bin/aarch64-toaru-tcc" SYSROOT="${TCC_A64}/lib" \
        OUT="${TINY_IDE_A64_DIR}" "${REPO_ROOT}/tiny-ide/build-toaru.sh"; }; then
        big_warn "Tiny IDE (aarch64)" \
            "/extras/tiny-ide (and /bin/tiny-ide) will be missing in the guest." \
            "ToaruOS ARM64 itself still boots."
    fi
fi

# mini-commander: the mc-toaru port (ncurses shim + compat) is plain C, so the
# aarch64 build is the same recipe with our aarch64 cross tcc.  The sources
# were cloned by tests/build-toaru.sh (x86_64) into _import; seed the build
# tree from there when the clone already exists.
if [[ -d "${IMPORT_DIR}/mini-commander" && ! -d "${BUILD_DIR}/minicmd/mini-commander" ]]; then
    mkdir -p "${BUILD_DIR}/minicmd"
    cp -a "${IMPORT_DIR}/mini-commander" "${BUILD_DIR}/minicmd/"
fi
if [[ ! -x "${MC_A64}/mc" && ! -x "${TCC_A64}/bin/aarch64-toaru-tcc" ]]; then
    echo "note: mini-commander skipped — no aarch64 cross tcc to compile it with"
fi
if [[ ! -x "${MC_A64}/mc" && -x "${TCC_A64}/bin/aarch64-toaru-tcc" ]]; then
    echo "== building mini-commander for aarch64 ToaruOS ..."
    if ! { TCC="${TCC_A64}/bin/aarch64-toaru-tcc" SYSROOT="${TCC_A64}/lib" \
        OUT="${MC_A64}" "${REPO_ROOT}/mc-toaru/build.sh" mc; }; then
        big_warn "mini-commander (aarch64)" \
            "/extras/mc (and /bin/mc) will be missing in the guest." \
            "ToaruOS ARM64 itself still boots."
    fi
fi

# What is actually available (possibly from an earlier run) decides what goes
# into the payload; a failed compilation only shrinks the payload, it never
# stops the ToaruOS build.
HAVE_TCC=0; HAVE_MC=0; HAVE_TI=0; HAVE_NI=0; HAVE_NS=0
if [[ -x "${TCC_A64}/tcc-guest-aarch64" && -f "${TCC_A64}/lib/libtcc1.a" &&
      -x "${TCC_A64}/bin/aarch64-toaru-tcc" ]]; then HAVE_TCC=1; fi
if [[ -x "${MC_A64}/mc" ]]; then HAVE_MC=1; fi
if [[ -x "${TINY_IDE_A64}" ]]; then HAVE_TI=1; fi
if [[ -x "${NUKLEAR_IDE_A64}" ]]; then HAVE_NI=1; fi
if [[ -x "${NS_A64}/netsurf" ]]; then HAVE_NS=1; fi

if [[ ! -x "${PUSH_A64}/tcc/bin/tcc" || ! -x "${PUSH_A64}/mc" ||
      ! -x "${PUSH_A64}/tiny-ide" || ! -f "${PUSH_A64}/netsurf-test.html" ]]; then
    echo "== preparing the ramdisk payload ..."
    rm -rf "${PUSH_A64}"
    W="${PUSH_A64}"
    mkdir -p "${W}"
    mkdir -p "${W}/extras/tcc/bin" "${W}/extras/tcc/lib" "${W}/extras/examples"
    mkdir -p "${W}/bin"     # the payload symlinks live here (push-a64 is a
                            # plain payload dir, not an extracted ramdisk)
    if [[ "${HAVE_TCC}" == 1 ]]; then
        install -m 755 "${TCC_A64}/tcc-guest-aarch64" "${W}/extras/tcc/bin/tcc"
    else
        echo "  (payload: leaving out /extras/tcc — TinyCC is not built)"
    fi
    if [[ "${HAVE_MC}" == 1 ]]; then
        install -m 755 "${MC_A64}/mc" "${W}/extras/mc"
        ln -s /extras/mc "${W}/bin/mc"
    else
        echo "  (payload: leaving out mini-commander — not built)"
    fi
    if [[ "${HAVE_TI}" == 1 ]]; then
        install -m 755 "${TINY_IDE_A64}" "${W}/extras/tiny-ide"
        ln -s /extras/tiny-ide "${W}/bin/tiny-ide"
    else
        echo "  (payload: leaving out tiny-ide — not built)"
    fi
    if [[ "${HAVE_NI}" == 1 ]]; then
        install -m 755 "${NUKLEAR_IDE_A64}" "${W}/extras/nuklear-ide"
    fi
    # NetSurf for aarch64 (built by netsurf-toaru/build.sh with the a64
    # toolchain driver); reused when present, payload skips it otherwise.
    if [[ "${HAVE_NS}" == 1 ]]; then
        mkdir -p "${W}/extras/netsurf"
        install -m 755 "${NS_A64}/netsurf" "${W}/extras/netsurf/netsurf"
        cp -a "${NS_A64}/resources/." "${W}/extras/netsurf/"
        install -m 644 "${NS_A64}/frontends/toaru/res/en/Messages" \
            "${W}/extras/netsurf/Messages"
        cat > "${W}/extras/netsurf-test.html" <<'GUEST_EOF'
<!DOCTYPE html>
<html><head><title>NetSurf on ToaruOS</title></head>
<body style="background:#ffffff;color:#102040;font-family:sans-serif">
<h1>Hello from NetSurf!</h1>
<p>This page is rendered by NetSurf 3.11 as a static ToaruOS executable.</p>
<ul><li>HTML parsing</li><li>CSS layout</li><li>Yutani window</ul>
<p style="color:#a00000">If you can read this, the port works.</p>
</body></html>
GUEST_EOF
    else
        echo "note: aarch64 NetSurf not built — /extras/netsurf will be missing"
    fi
    if [[ "${HAVE_TCC}" == 1 ]]; then
        install -m 644 "${TCC_A64}/lib/crt0.o" "${TCC_A64}/lib/crti.o" \
                       "${TCC_A64}/lib/crtn.o" "${TCC_A64}/lib/libc.a" \
                       "${TCC_A64}/lib/libtcc1.a" "${W}/extras/tcc/lib/"
        cp -a "${TCC_A64}/lib/include" "${W}/extras/tcc/include"
    fi
    cp "${REPO_ROOT}/tests/examples/"*.c "${W}/extras/examples/"
    cp "${REPO_ROOT}/tcc/toaru/test.c" "${W}/extras/examples/tcc_test.c"
    cat > "${W}/extras/examples/README.txt" <<'GUEST_EOF'
Example sources for TinyCC
==========================

Run them with:

    tcc -o /tmp/hello /extras/examples/tcc_hello.c ; /tmp/hello
    /extras/compile_examples.sh

mini-commander:

    mc /extras/examples      (also /bin/mc)

Tiny IDE (also /bin/tiny-ide):

    tiny-ide /extras/examples/tcc_hello.c
GUEST_EOF
    # a cross-compiled hello: works even before any guest-side compilation
    if [[ "${HAVE_TCC}" == 1 ]]; then
        if "${TCC_A64}/bin/aarch64-toaru-tcc" -o "${W}/extras/hello" \
               "${REPO_ROOT}/tests/examples/tcc_hello.c" 2>/dev/null; then
            chmod 755 "${W}/extras/hello"
            ln -s /extras/tcc/bin/tcc "${W}/bin/tcc"
        else
            big_warn "cross-compiled /extras/hello (aarch64)" \
                "the aarch64 cross tcc did not produce it; the demo check of" \
                "/extras/hello will be skipped.  ToaruOS ARM64 itself still boots."
        fi
    fi
    # ToaruOS's esh has no for loop and splits commands at ';', so the file
    # list is generated here (same approach as build-toaru.sh on x86).
    {
        cat <<'GUEST_EOF'
#!/bin/sh
# Compiles and runs all *.c in /extras/examples with /bin/tcc.  Output goes
# to /tmp so nothing is written to the ramdisk.
#
#   /extras/compile_examples.sh
GUEST_EOF
        for src in "${REPO_ROOT}"/tests/examples/*.c; do
            name=$(basename "$src" .c)
            printf 'echo "== /extras/examples/%s.c"\n' "$name"
            printf 'if stat -q "/tmp/%s" then rm "/tmp/%s"\n' "$name" "$name"
            printf '/bin/tcc -o "/tmp/%s" "/extras/examples/%s.c"\n' "$name" "$name"
            printf 'if stat -q "/tmp/%s" then "/tmp/%s"\n' "$name" "$name"
            printf 'if not stat -q "/tmp/%s" then echo "   tcc failed on /extras/examples/%s.c"\n\n' "$name" "$name"
        done
    } > "${W}/extras/compile_examples.sh"
    chmod 755 "${W}/extras/compile_examples.sh"
    # Everything belongs to the guest's "local" user (uid/gid 1000): the
    # extraction already flattened the stock owners, and our own payload
    # files would otherwise carry the Linux user's uid (measured 2026-11-18:
    # the whole tree including home/local/ came out as the host uid, so the
    # local user could not enter its own home).  Same lesson as mkiso.sh.
fi

# Final availability as seen in the payload itself (this also covers payloads
# reused from an earlier run): the demo below only checks what is really there.
HAVE_HELLO=0
if [[ -x "${PUSH_A64}/extras/tcc/bin/tcc" ]]; then HAVE_TCC=1; fi
if [[ -x "${PUSH_A64}/extras/mc" ]]; then HAVE_MC=1; fi
if [[ -x "${PUSH_A64}/extras/tiny-ide" ]]; then HAVE_TI=1; fi
if [[ -x "${PUSH_A64}/extras/hello" ]]; then HAVE_HELLO=1; fi

# Pack the payload onto the ramdisk base.  The base is the RELEASE userland:
# the local build's ramdisk is not trustworthy (the native build reported an
# ignored libgcc_s.so error and its compositor segfaulted, measured
# 2026-11-18), while the release userland runs fine with the patched kernel.
BASE_RAMDISK="${REL_DIR}/ramdisk.igz"
[[ -f "${BASE_RAMDISK}" ]] || BASE_RAMDISK="${SRC}/ramdisk.igz"
echo "== packing the payload onto $(basename "${BASE_RAMDISK}") ..."
# The repack runs as a non-root user, so a plain extraction loses the stock
# ownership AND the setuid bits (/bin/sudo is setuid root upstream — the
# previous tar forced owner 1000 on everything and sudo answered "effective
# uid is not 0").  Under fakeroot the extraction keeps uid 0 and the setuid
# bit; only our payload is mapped to the guest's "local" user (1000:1000).
# Without fakeroot fall back to the old flattening (sudo stays broken).
W=$(mktemp -d "${BUILD_DIR}/a64pack.XXXXXX")
if command -v fakeroot > /dev/null 2>&1; then
    fakeroot -- bash -c '
        set -eu
        W="$1"; BASE="$2"; PUSH="$3"; OUT="$4"
        gzip -dc "$BASE" | tar --same-owner -xf - -C "$W"
        cp -a "$PUSH/." "$W/"
        # the payload was built by the host user; make it "local" in the guest
        find "$W/extras" -exec chown 1000:1000 {} +
        ( cd "$W" && find . -mindepth 1 -maxdepth 1 -printf "%P\0" |
            tar --null --numeric-owner -cf - -T - ) | gzip -9 -n > "$OUT"
    ' repack "$W" "${BASE_RAMDISK}" "${PUSH_A64}" "${RAMDISK_A64}"
    echo "  (fakeroot: stock owners and setuid bits preserved)"
else
    echo "  note: fakeroot missing — owners flattened to 1000, sudo/Packages stay broken"
    gzip -dc "${BASE_RAMDISK}" | tar --same-owner -xf - -C "${W}"
    cp -a "${PUSH_A64}/." "${W}/"
    ( cd "${W}" && find . -mindepth 1 -maxdepth 1 -printf '%P\0' |
        tar --null --owner=1000 --group=1000 -cf - -T - ) \
        | gzip -9 -n > "${RAMDISK_A64}"
fi
rm -rf "${W}"
echo "== ramdisk: ${RAMDISK_A64}"
# Expose the boot artifacts next to the ramdisk the same way mkiso.sh does
# for x86_64 (_build/kernel.mb + _build/ramdisk.tgz), so a VM can be started
# without the source tree:
#   qemu-system-aarch64 -M virt -cpu cortex-a72 \
#     -kernel _build/bootstub-a64 -append "root=/dev/ram0 migrate start=--headless" \
#     -fw_cfg name=opt/org.toaruos.initrd,file=_build/ramdisk-a64.tgz \
#     -fw_cfg name=opt/org.toaruos.kernel,file=_build/kernel-a64
install -m 644 "${SRC}/misaka-kernel" "${BUILD_DIR}/kernel-a64"
install -m 755 "${SRC}/bootstub" "${BUILD_DIR}/bootstub-a64"

# ------------------------------------------------------- 2) QEMU helpers
# toaru-vm.sh is x86_64-only; here QEMU runs directly and the serial line is
# a pipe: the guest writes to <p>.out, commands are written into <p>.in.
# QEMU does not create the FIFOs itself — mkfifo is mandatory.
QEMU_PID=0
CAT_PID=0
qemu_start() {   # qemu_start <visible 0|1> <logfile>
    local visible=$1 log=$2
    mkdir -p "${WORK}"
    rm -f "${WORK}/serial.in" "${WORK}/serial.out" "${WORK}/serial.log"
    mkfifo "${WORK}/serial.in" "${WORK}/serial.out"
    local -a display=() extra=() append=()
    if [[ "${visible}" == 1 ]]; then
        # graphical session (the upstream `make ARCH=aarch64 run` target)
        display=(-display gtk)
        extra=(-device ramfb -device virtio-tablet-pci -device virtio-keyboard-pci -device AC97)
        append=(-append "root=/dev/ram0 migrate start=live-session ramfb vid=preset")
    else
        # headless session with a getty on the serial line (upstream `shell`)
        display=(-display none)
        extra=(-fw_cfg name=opt/org.toaruos.gettyargs,string='-a local /dev/ttyS0 115200 xterm')
        append=(-append "root=/dev/ram0 migrate start=--headless")
    fi
    qemu-system-aarch64 -M virt -cpu cortex-a72 -m 4G -smp 4 \
        "${display[@]}" -no-reboot -d guest_errors \
        -kernel "${SRC}/bootstub" \
        "${append[@]}" \
        -fw_cfg name=opt/org.toaruos.initrd,file="${RAMDISK_A64}" \
        -fw_cfg name=opt/org.toaruos.kernel,file="${SRC}/misaka-kernel" \
        "${extra[@]}" \
        -serial pipe:"${WORK}/serial" \
        > "${log}" 2>&1 &
    QEMU_PID=$!
    # A FIFO needs a permanent reader: drain the guest output into a plain
    # file so log polling never blocks and QEMU never stalls on a full pipe.
    # stderr goes to /dev/null: an inherited stderr would keep the caller's
    # pipe open after the script exits (the "hangs forever" trap that
    # toaru-vm.sh works around as well).
    cat "${WORK}/serial.out" > "${WORK}/serial.log" 2> /dev/null &
    CAT_PID=$!
}

qemu_stop() {
    [[ "${QEMU_PID}" != 0 ]] && kill "${QEMU_PID}" 2> /dev/null || true
    [[ "${CAT_PID}" != 0 ]] && kill "${CAT_PID}" 2> /dev/null || true
    QEMU_PID=0
    CAT_PID=0
}
trap qemu_stop EXIT

serial_send() {   # serial_send <text> - one command line to the guest
    printf '%s\n' "$1" > "${WORK}/serial.in"
}

serial_log() {    # serial_log [lines] - last lines of the guest serial output
    # CSI and OSC sequences are stripped (like toaru-vm.sh log does): mc draws
    # cell by cell with SGR between the fragments, so patterns would never
    # match the raw stream.
    tail -n "${1:-40}" "${WORK}/serial.log" 2> /dev/null |
        tr -d '\r' |
        sed 's/\x1b\[[0-9;?]*[a-zA-Z]//g; s/\x1b\][^\a]*\a//g'
}

wait_for() {      # wait_for <regex> [timeout s] - watch the serial log
    local pattern=$1 timeout=${2:-120} i
    for i in $(seq 1 "${timeout}"); do
        if serial_log 2000 | grep -a "${pattern}" > /dev/null; then return 0; fi
        kill -0 "${QEMU_PID}" 2> /dev/null || return 1
        sleep 1
    done
    return 1
}

wait_for_exact() {  # like wait_for, but the line must BE the pattern; the
                    # getty echoes every typed command, so a substring match
                    # would hit the echo of "echo __MARKER__" long before the
                    # command actually runs (measured 2026-11-20)
    local pattern=$1 timeout=${2:-120} i
    for i in $(seq 1 "${timeout}"); do
        if serial_log 2000 | grep -ax "${pattern}" > /dev/null; then return 0; fi
        kill -0 "${QEMU_PID}" 2> /dev/null || return 1
        sleep 1
    done
    return 1
}

# ------------------------------------------------------- 3) automatic check
demo() {
    local rc=0
    echo "== starting the control ToaruOS ARM64 ..."
    echo "  [$(date +%T)] booting"
    qemu_start 0 "${WORK}/qemu-check.log"

    # The guest takes a while to decompress the ramdisk and start init.
    # The serial getty auto-logs in as "local" (opt/org.toaruos.gettyargs).
    if ! wait_for 'local@livecd' 180; then
        echo "  *** guest did not reach a shell within 180 s; last serial output:"
        serial_log 30 | sed 's/^/      /'
        rc=1
        return $rc
    fi
    sleep 1
    serial_send 'echo __BOOT_OK__'
    echo "  [$(date +%T)] shell reached"
    if ! wait_for_exact '__BOOT_OK__' 30; then
        echo "  *** guest did not answer on the serial line"
        rc=1
        return $rc
    fi

    # The payload works: the cross-built hello first, then the in-guest tcc
    # compiling tcc_hello.c by itself (tcg emulation is slow — long timeout).
    # Both print the same "55, argc = 1", so each check needs its OWN marker:
    # waiting for the output alone would match the previous check's stale
    # lines and let the compile keep running in the background (it then
    # competes for the CPU with everything that follows — measured 2026-11-20).
    # A component whose compilation failed is skipped with a note, not an
    # error: the boot itself is still verified.
    if [[ "${HAVE_HELLO}" == 1 ]]; then
        serial_send '/extras/hello; echo __HELLO_OK__'
        if ! wait_for_exact '__HELLO_OK__' 60; then
            echo "  *** /extras/hello (cross-compiled) did not run"
            rc=1
            return $rc
        fi
    else
        echo "  (skipping /extras/hello — not built)"
    fi
    if [[ "${HAVE_TCC}" == 1 ]]; then
        serial_send '/bin/tcc -o /tmp/tcc_hello /extras/examples/tcc_hello.c ; /tmp/tcc_hello; echo __TCC_OK__'
        if ! wait_for_exact '__TCC_OK__' 180; then
            echo "  *** the in-guest tcc did not compile/run tcc_hello.c"
            rc=1
            return $rc
        fi
    else
        echo "  (skipping the in-guest tcc check — TinyCC is not in the payload)"
    fi

    # mini-commander: panels must draw and F10 must return to the shell.
    if [[ "${HAVE_MC}" == 1 ]]; then
        serial_send '/bin/mc /extras/examples'
        echo "  [$(date +%T)] starting mini-commander"
        # tcg emulation of aarch64 is slow: mc's first draw took >30 s (measured),
        # hence the generous timeout; the panels must be visible before F10.
        if ! wait_for '+-- /extras/examples ' 120; then
            echo "  *** mini-commander did not draw its panels"
            rc=1
            return $rc
        fi
        sleep 2
        # F10 must be sent RAW, without the trailing newline serial_send adds —
        # the getty line discipline delivers the sequence differently then and
        # mc does not quit (measured; the raw sequence quits within seconds).
        printf '\033[21~' > "${WORK}/serial.in"
        sleep 2
        # The shell must answer afterwards: "echo __MC_QUIT__" only executes if
        # mc really exited (with mc alive it would sit in mc's command line),
        # and a prompt has to follow the marker — the old prompts stay in the
        # 2000-line log window, so the marker alone would match too early.
        serial_send 'echo __MC_QUIT__'
        if ! wait_for_exact '__MC_QUIT__' 60; then
            echo "  *** mini-commander did not exit on F10"
            rc=1
            return $rc
        fi
        if ! awk -v m="__MC_QUIT__" '$0 == m { seen = 1; next }
                seen && /local@livecd/ { found = 1 }
                END { exit !found }' <<< "$(serial_log 2000)"; then
            echo "  *** F10 did not return mini-commander to the shell"
            rc=1
            return $rc
        fi
    else
        echo "  (skipping mini-commander — not built)"
    fi

    # Tiny IDE: draws the blue ncurses UI, F5 builds and runs tcc_hello.c
    # with the in-guest tcc ("1+2+...+10 = 55") and F10 returns to the shell.
    # tcg emulation is slow — the first draw and the compile both take a
    # while, hence the generous timeouts.  The output pane is drawn cell by
    # cell, so spaces already on the screen are not re-sent; match with and
    # without them.
    # tcc -O2 inside tcg-emulated aarch64 takes ~30 minutes even for
    # tcc_hello.c (measured 2026-11-19); the IDE therefore compiles with
    # IDE_CFLAGS=-g0 here — no optimization, seconds instead of half an hour.
    if [[ "${HAVE_TI}" == 1 ]]; then
        serial_send 'export IDE_CFLAGS=-g0'
        sleep 1
        serial_send '/bin/tiny-ide /extras/examples/tcc_hello.c'
        echo "  [$(date +%T)] tiny-ide starting"
        if ! wait_for 'EXPLORER' 240; then
            echo "  *** tiny-ide did not draw its UI"
            rc=1
            return $rc
        fi
        printf '\033[15~' > "${WORK}/serial.in"   # F5 - build + run
        echo "  [$(date +%T)] F5 sent - waiting for the in-guest compile and run"
        ( for sj in $(seq 1 90); do
              echo "$(date +%T) $(stat -c%s "${WORK}/serial.log" 2>/dev/null)"
              sleep 10
          done ) > "${WORK}/size.log" & SIZE_PID=$!
        # wait_for greps in BASIC regex mode, so the pattern must be BRE-safe:
        # plain "+" and "[.]" instead of "\+", and "*" as the only quantifier.
        # The output pane is drawn cell by cell, so spaces already on the screen
        # are not re-sent; match with and without them.
        if ! wait_for '1+2+[.][.][.]+10 *= *55' 600; then
            # the compile can finish right at the edge of the window; give the
            # serial log a little extra time before declaring failure
            local fj
            for fj in $(seq 1 30); do
                serial_log 2000 | grep -a '1+2+[.][.][.]+10 *= *55' > /dev/null && break
                sleep 1
            done
            if ! serial_log 2000 | grep -a '1+2+[.][.][.]+10 *= *55' > /dev/null; then
                echo "  *** tiny-ide F5 did not build and run tcc_hello.c (55)"
                echo "  debug: size log:"; cat "${WORK}/size.log" 2>/dev/null | tail -20
                kill "${SIZE_PID}" 2>/dev/null
                serial_log 2000 > "${WORK}/cleaned-at-failure.txt" 2>/dev/null
                echo "  debug: serial.log $(wc -c < "${WORK}/serial.log" 2>/dev/null) bytes," \
                     "$(wc -l < "${WORK}/serial.log" 2>/dev/null) lines," \
                     "raw '1+2+' hits: $(grep -ac '1+2+' "${WORK}/serial.log" 2>/dev/null)," \
                     "needle hits now: $(serial_log 2000 | grep -ac '1+2+[.][.][.]+10 *= *55' 2>/dev/null)," \
                     "needle hits in saved stream: $(grep -ac '1+2+[.][.][.]+10 *= *55' "${WORK}/cleaned-at-failure.txt" 2>/dev/null)"
                serial_log 8 | tail -4 | cut -c1-90
                rc=1
                return $rc
            fi
            echo "  (note: the output appeared near the end of the wait window)"
        fi
        echo "  [$(date +%T)] F5 compile+run confirmed"
        printf '\033[21~' > "${WORK}/serial.in"   # F10 - quit
        sleep 2
        serial_send 'echo __TI_QUIT__'
        echo "  [$(date +%T)] quitting tiny-ide"
        if ! wait_for_exact '__TI_QUIT__' 60; then
            echo "  *** tiny-ide did not exit on F10"
            rc=1
            return $rc
        fi
        if ! awk -v m="__TI_QUIT__" '$0 == m { seen = 1; next }
                seen && /local@livecd/ { found = 1 }
                END { exit !found }' <<< "$(serial_log 2000)"; then
            echo "  *** tiny-ide did not return to the shell"
            rc=1
            return $rc
        fi
    else
        echo "  (skipping tiny-ide — not built)"
    fi

    qemu_stop

    if [[ $rc == 0 ]]; then
        local checked=""
        if [[ "${HAVE_HELLO}" == 1 ]]; then checked="${checked}hello "; fi
        if [[ "${HAVE_TCC}" == 1 ]]; then checked="${checked}in-guest-tcc "; fi
        if [[ "${HAVE_MC}" == 1 ]]; then checked="${checked}mc "; fi
        if [[ "${HAVE_TI}" == 1 ]]; then checked="${checked}tiny-ide "; fi
        echo "== check OK: ToaruOS ARM64 boots and answers; checked: ${checked:-nothing}"
    else
        echo "== check FOUND A PROBLEM (see above)"
    fi
    return $rc
}

if [[ "${DEMO}" == 1 ]]; then
    if ! demo; then
        echo "Automatic check failed." >&2
        exit 1
    fi
fi

# --------------------------------------- 4) visible ToaruOS for the user
if [[ "${VISIBLE}" == 1 && -z "${DISPLAY:-}" && -z "${WAYLAND_DISPLAY:-}" ]]; then
    echo "warning: no DISPLAY - cannot open a QEMU window, using the serial line" >&2
    VISIBLE=0
fi

if [[ "${VISIBLE}" == 1 ]]; then
    echo "== starting visible ToaruOS ARM64 in QEMU ..."
    qemu_start 1 "${WORK}/qemu-visible.log"
    echo "QEMU pid=${QEMU_PID} log=${WORK}/qemu-visible.log"
else
    echo "== starting ToaruOS ARM64 without a window (serial line) ..."
    qemu_start 0 "${WORK}/qemu-visible.log"
    echo "QEMU pid=${QEMU_PID} log=${WORK}/qemu-visible.log"
    echo "serial output: ${WORK}/serial.log"
    echo "send commands: echo 'command' > ${WORK}/serial.in"
fi

# do not kill the user's VM on exit
trap - EXIT
QEMU_PID=0

cat <<EOF

Done. ToaruOS ARM64 is running (payload: tcc, mc and examples under /extras).

Shutting down the VM:  ./scripts/toaru-vm.sh stop   (or: pkill -f qemu-system-aarch64)
Serial line:           ${WORK}/serial.log
EOF
