#!/usr/bin/env bash
# ------------------------------------------------------------
# ToaruOS + Qt 5.6.3 + qedit in one command:
#
#   ./tests/run-qt5.sh
#
# What the script does (everything under _build can be deleted and rebuilt):
#   1. makes sure the Qt sysroot exists (_build/qt5-sysroot, from the stock
#      ToaruOS ISO; only the dyn/ part is needed for the shared build),
#   2. makes sure the shared Qt 5.6.3 libraries exist
#      (_build/qt5-build-shared; the first run takes a long time),
#   3. rebuilds the Yutani QPA plugin (_build/qt5-qpa-toaru/libqtoaru.so),
#   4. rebuilds qedit against the shared Qt (_build/qedit-toaru/qedit),
#   5. builds/stages the guest toolchain from tests/run-toaru.sh: TinyCC
#      (tcc-guest + sysroot), mini-commander and /extras/examples,
#   6. stages Qt, the plugin, qedit, the font and that toolchain into an
#      initramfs (_build/qt5-dyn-ramdisk.tgz) whose graphical session
#      autostarts qedit on /extras/examples/avl.c; qedit, mc and tcc are
#      also on PATH and in the panel's Tiny submenu,
#   7. boots ToaruOS in QEMU and leaves the VM running.
#
# The Qt application is installed in the guest as /extras/qedit; the QPA
# plugin is loaded from /usr/lib/qt5/plugins/platforms/libqtoaru.so.
# qedit's Examples menu compiles and runs the files in /extras/examples with
# /extras/tcc/bin/tcc (tcc and mc are also on PATH as /bin/tcc, /bin/mc).
#
# Optional environment variables:
#   VISIBLE=0|1    open a QEMU window (default: 1 when DISPLAY or
#                  WAYLAND_DISPLAY is set, otherwise 0 = headless graphical
#                  session, still usable through screendumps)
#   STOP=0         do not stop an already running VM first
#   REBUILD=1      force the (slow) shared Qt build
#   JOBS=N         parallel make jobs (default: nproc)
#   QTOARU_DEBUG=0 do not enable the QPA debug log in the guest
#   RAM=...        memory size, passed through to scripts/toaru-vm.sh
#
# Shutdown: ./scripts/toaru-vm.sh stop
# Serial:   _build/work/ttyS0.log       QEMU: _build/work/out.log
# Headless screenshot:
#   ./scripts/toaru-vm.sh mon 'screendump /tmp/qt5.ppm'
# ------------------------------------------------------------

set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD="${BUILD:-${REPO_ROOT}/_build}"
ISO="${TOARU_ISO:-${REPO_ROOT}/_import/download/image.iso}"
QTB="${QTB:-${BUILD}/qt5-build-shared}"
QT_SRC="${QT_SRC:-${BUILD}/qt5-src/qtbase}"
SF="${TOARU_SYSROOT:-${BUILD}/qt5-sysroot}"
TC="${TOARU_GCC_LOCAL:-${REPO_ROOT}/_library/gcc_local}"
QEDIT_BUILD="${QEDIT_BUILD:-${BUILD}/qedit-toaru}"
TCC="${TCC:-${BUILD}/tcc-toaru/bin/x86_64-toaru-tcc}"
TCC_GUEST="${TCC_GUEST:-${BUILD}/tcc-toaru/tcc-guest}"
TCC_SYSROOT="${TCC_SYSROOT:-${BUILD}/tcc-toaru/lib}"
MC_BIN="${MC_BIN:-${BUILD}/output/mc}"
PAYLOAD="${PAYLOAD:-${BUILD}/qt5-dyn-payload}"
RAMDISK="${RAMDISK:-${BUILD}/qt5-dyn-ramdisk.tgz}"
VM="${REPO_ROOT}/scripts/toaru-vm.sh"
SPEC="${QT_SRC}/mkspecs/linux-toaru-g++-dyn"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 2)}"

STOP="${STOP:-1}"
REBUILD="${REBUILD:-0}"
DEBUG="${QTOARU_DEBUG:-1}"

if [[ -z ${VISIBLE:-} ]]; then
    if [[ -n ${DISPLAY:-} || -n ${WAYLAND_DISPLAY:-} ]]; then
        VISIBLE=1
    else
        VISIBLE=0
    fi
fi
if [[ ${VISIBLE} == 1 && -z ${DISPLAY:-} && -z ${WAYLAND_DISPLAY:-} ]]; then
    echo "warning: no DISPLAY/WAYLAND_DISPLAY; using a headless graphical session" >&2
    VISIBLE=0
fi

die() { echo "error: $*" >&2; exit 1; }

. "${REPO_ROOT}/scripts/need.sh"
need qemu-system-x86_64
need fakeroot
need isoinfo
need tar
need gzip

[[ -f ${ISO} ]] || die "missing ToaruOS ISO: ${ISO}
  download it with ./tests/run-toaru.sh (or tests/build-toaru.sh), or set TOARU_ISO=/path/to/image.iso"

[[ -d ${REPO_ROOT}/qedit && -f ${REPO_ROOT}/qedit/qedit.pro ]] \
    || die "missing qedit sources: ${REPO_ROOT}/qedit"
[[ -d /abc/qt-headers ]] \
    || die "missing /abc/qt-headers (qedit.pro includes the shared support tree)"

export TOARU_QT_BIN="${REPO_ROOT}/qt5-toaru/hybrid"
export TOARU_SYSROOT="${SF}"
export TOARU_GCC_LOCAL="${TC}"
export TOARU_ISO="${ISO}"
export QTB QT_SRC JOBS
export LD_LIBRARY_PATH="${TC}/x86_64-pc-linux-gnu/x86_64-pc-toaru/lib:${TC}/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"

# ------------------------------------------------------------ 1) sysroot
if [[ ! -f ${SF}/dyn/libtoaru_yutani.so ]]; then
    echo "== making the Qt sysroot from the ToaruOS ISO ..."
    "${REPO_ROOT}/qt5-toaru/scripts/make-sysroot.sh"
fi

# ------------------------------------------------------------ 2) shared Qt
if [[ ${REBUILD} == 1 || ! -x ${QTB}/bin/qmake || ! -e ${QTB}/lib/libQt5Widgets.so ]]; then
    echo "== building shared Qt 5.6.3 (the first run takes a long time) ..."
    "${REPO_ROOT}/qt5-toaru/scripts/build-qt5-shared.sh"
fi
[[ -x ${QTB}/bin/qmake && -e ${QTB}/lib/libQt5Widgets.so ]] \
    || die "shared Qt is not usable in ${QTB}"

# ------------------------------------------------------------ 3) QPA plugin
echo "== building the toaru QPA plugin ..."
if ! "${REPO_ROOT}/qt5-toaru/scripts/build-qpa-toaru.sh" >"${BUILD}/qt5-qpa-build.log" 2>&1; then
    tail -40 "${BUILD}/qt5-qpa-build.log" >&2
    die "QPA plugin build failed (log: ${BUILD}/qt5-qpa-build.log)"
fi
[[ -f ${BUILD}/qt5-qpa-toaru/libqtoaru.so ]] \
    || die "missing ${BUILD}/qt5-qpa-toaru/libqtoaru.so"

# ------------------------------------------------------------ 4) qedit
echo "== building qedit ..."
mkdir -p "${QEDIT_BUILD}"
if ! (
    cd "${QEDIT_BUILD}"
    "${QTB}/bin/qmake" -spec "${SPEC}" "${REPO_ROOT}/qedit/qedit.pro"
    make -j"${JOBS}"
) >"${BUILD}/qedit-build.log" 2>&1; then
    tail -40 "${BUILD}/qedit-build.log" >&2
    die "qedit build failed (log: ${BUILD}/qedit-build.log)"
fi
[[ -x ${QEDIT_BUILD}/qedit ]] || die "missing ${QEDIT_BUILD}/qedit"

# ---------------------------------------- 5) TinyCC, mini-commander, examples
# The same guest toolchain payload as tests/run-toaru.sh: the example sources
# in /extras/examples are compiled with the in-guest tcc (qedit's Examples
# menu uses /extras/tcc/bin/tcc).
if [[ ! -x ${TCC} || ! -f ${TCC_GUEST} || ! -f ${TCC_SYSROOT}/libc.a ]]; then
    echo "== building TinyCC (cross compiler and guest tcc; this takes a while) ..."
    "${REPO_ROOT}/scripts/mktcc.sh"
fi
[[ -x ${TCC} && -f ${TCC_GUEST} && -f ${TCC_SYSROOT}/libc.a ]] \
    || die "TinyCC is not usable (run scripts/mktcc.sh)"

if [[ ! -x ${MC_BIN} ]]; then
    echo "== building mini-commander ..."
    "${REPO_ROOT}/mc-toaru/build.sh" mc
fi
[[ -x ${MC_BIN} ]] || die "missing ${MC_BIN} (run mc-toaru/build.sh mc)"

echo "== staging TinyCC, mini-commander and examples ..."
rm -rf "${PAYLOAD}/tcc" "${PAYLOAD}/examples"
mkdir -p "${PAYLOAD}/tcc/bin" "${PAYLOAD}/tcc/lib" "${PAYLOAD}/examples"
install -m 755 "${TCC_GUEST}" "${PAYLOAD}/tcc/bin/tcc"
install -m 644 "${TCC_SYSROOT}"/crt0.o "${TCC_SYSROOT}"/crti.o "${TCC_SYSROOT}"/crtn.o \
               "${TCC_SYSROOT}"/libc.a "${TCC_SYSROOT}"/libtcc1.a "${PAYLOAD}/tcc/lib/"
cp -a "${TCC_SYSROOT}/include" "${PAYLOAD}/tcc/include"
install -m 755 "${MC_BIN}" "${PAYLOAD}/mc"

cp "${REPO_ROOT}/tests/examples/"*.c "${PAYLOAD}/examples/"
cp "${REPO_ROOT}/tcc/toaru/test.c" "${PAYLOAD}/examples/tcc_test.c"

# ToaruOS's esh has no for loop and splits commands at ';', so generate the
# list of examples here (same helper as tests/run-toaru.sh).
{
    cat <<'GUEST_EOF'
#!/bin/sh
# Compiles and runs every *.c in /extras/examples.
if not stat -q /extras/tcc/bin/tcc then echo "tcc is missing from the ramdisk"
if not stat -q /extras/tcc/bin/tcc then exit 1

GUEST_EOF
    for src in "${PAYLOAD}"/examples/*.c; do
        name=$(basename "$src" .c)
        printf 'echo "== /extras/examples/%s.c"\n' "$name"
        printf 'if stat -q "/tmp/%s" then rm "/tmp/%s"\n' "$name" "$name"
        printf '/extras/tcc/bin/tcc -o "/tmp/%s" "/extras/examples/%s.c"\n' "$name" "$name"
        printf 'if stat -q "/tmp/%s" then "/tmp/%s"\n' "$name" "$name"
        printf 'if not stat -q "/tmp/%s" then echo "   tcc failed on /extras/examples/%s.c"\n\n' "$name" "$name"
    done
} >"${PAYLOAD}/compile_examples.sh"
chmod +x "${PAYLOAD}/compile_examples.sh"

# The panel's Tiny -> tcc entry opens a terminal running this: tcc prints its
# usage and the terminal stays open until Enter.
cat >"${PAYLOAD}/tcc-usage.sh" <<'EOS'
#!/bin/sh
tcc
echo
echo "Press Enter to close."
read line
EOS
chmod +x "${PAYLOAD}/tcc-usage.sh"

# ------------------------------------------------------------ 6) ramdisk
echo "== staging the payload ..."
mkdir -p "${PAYLOAD}/fonts"
cp -f "${QEDIT_BUILD}/qedit" "${PAYLOAD}/qedit"
if [[ ! -f ${PAYLOAD}/fonts/DejaVuSans.ttf ]]; then
    FONT="${QT_SRC}/lib/fonts/DejaVuSans.ttf"
    [[ -f ${FONT} ]] || FONT="${BUILD}/toaruos-src/base/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
    [[ -f ${FONT} ]] || die "cannot find DejaVuSans.ttf (looked in the qtbase and ToaruOS source trees)"
    cp -f "${FONT}" "${PAYLOAD}/fonts/DejaVuSans.ttf"
fi

# The launcher runs in the guest's graphical session; make-dyn-ramdisk.sh
# puts it on the "exec panel" line of ~/.yutanirc.
cat >"${PAYLOAD}/run-qedit.sh" <<'EOS'
#!/bin/sh
# generated by tests/run-qt5.sh - start qedit in the Yutani session
export QT_QPA_PLATFORM=toaru
export QT_QPA_FONTDIR=/extras/fonts
EOS
if [[ ${DEBUG} == 1 ]]; then
    echo 'export QTOARU_DEBUG=1' >>"${PAYLOAD}/run-qedit.sh"
fi
cat >>"${PAYLOAD}/run-qedit.sh" <<'EOS'
echo "RUNTEST: starting qedit" > /dev/ttyS0
if [ -f /extras/examples/avl.c ]; then
    /extras/qedit /extras/examples/avl.c >> /dev/ttyS0 2>&1
else
    /extras/qedit >> /dev/ttyS0 2>&1
fi
echo "RUNTEST: qedit exit=$?" > /dev/ttyS0
EOS
chmod +x "${PAYLOAD}/run-qedit.sh"

echo "== building the initramfs ..."
OUT="${RAMDISK}" AUTOSTART=/extras/run-qedit.sh \
    "${REPO_ROOT}/qt5-toaru/scripts/make-dyn-ramdisk.sh"

# ------------------------------------------------------------ 7) VM
if [[ ${STOP} == 1 ]]; then
    "${VM}" stop >/dev/null 2>&1 || true
fi

echo "== starting ToaruOS (VISIBLE=${VISIBLE}, graphical session) ..."
VISIBLE="${VISIBLE}" HEADLESS=0 INITRD="${RAMDISK}" "${VM}" start

# Wait for the autostart marker so the user gets a clear "it is running".
LOG="${BUILD}/work/ttyS0.log"
STARTED=0
for _ in $(seq 1 60); do
    if grep -aq "RUNTEST: starting qedit" "${LOG}" 2>/dev/null; then
        STARTED=1
        break
    fi
    sleep 1
done

echo
if [[ ${STARTED} == 1 ]]; then
    echo "== ToaruOS is running with qedit"
else
    echo "warning: qedit did not report its start within 60 s" >&2
    echo "         see ${LOG} and ${BUILD}/work/out.log" >&2
fi

cat <<EOF

qedit autostarts in the graphical session (binary: /extras/qedit in the guest).

  serial log: ${LOG}
  QEMU log:   ${BUILD}/work/out.log
  stop:       ./scripts/toaru-vm.sh stop
EOF

if [[ ${VISIBLE} == 1 ]]; then
    echo "  The QEMU window is open; qedit runs on the ToaruOS desktop."
else
    cat <<EOF

The QEMU window is disabled (no DISPLAY).  Capture the desktop with:

  ./scripts/toaru-vm.sh mon 'screendump /tmp/qt5.ppm'
  python3 -I -c "from PIL import Image; Image.open('/tmp/qt5.ppm').save('/tmp/qt5.png')"
EOF
fi
