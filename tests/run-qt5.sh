#!/usr/bin/env bash
# ------------------------------------------------------------
# ToaruOS + Qt 5.6.3 + qedit in one command:
#
#   ./tests/run-qt5.sh
#
# What the script does (everything under _build can be deleted and rebuilt):
#   1. checks the required Fedora packages and downloads the stock ToaruOS ISO,
#      Qt 5.6.3 and the ToaruOS GCC runtime into _import (cached for later runs),
#   2. unpacks the GCC runtime into _build/gcc_local and prepares kernel.mb,
#   3. makes sure the Qt sysroot exists (_build/qt5-sysroot, from the stock
#      ToaruOS ISO),
#   4. makes sure the shared Qt 5.6.3 libraries exist
#      (_build/qt5-build-shared; the first run takes a long time),
#   5. rebuilds the Yutani QPA plugin (_build/qt5-qpa-toaru/libqtoaru.so),
#   6. rebuilds qedit against the shared Qt (_build/qedit-toaru/qedit),
#   7. downloads/builds/stages TinyCC (cross + guest), mini-commander and
#      /extras/examples, then packs everything into
#      _build/qt5-dyn-ramdisk.tgz; qedit autostarts on avl.c and qedit, mc and
#      tcc are also on PATH and in the panel's Tiny submenu,
#   8. boots ToaruOS in QEMU and leaves the VM running.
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
#   TOARU_ISO=...  use an existing ToaruOS 2.3.2 ISO instead of the cached one
#   GCC_TGZ=...    use an existing gcc_local archive
#   TOARU_GCC_LOCAL=...  use an already unpacked GCC runtime tree
#
# Shutdown: ./scripts/toaru-vm.sh stop
# Serial:   _build/work/ttyS0.log       QEMU: _build/work/out.log
# Headless screenshot:
#   ./scripts/toaru-vm.sh mon 'screendump /tmp/qt5.ppm'
# ------------------------------------------------------------

set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
IMPORT="${IMPORT:-${REPO_ROOT}/_import}"
DOWNLOAD="${IMPORT}/download"
BUILD="${BUILD:-${REPO_ROOT}/_build}"
ISO="${TOARU_ISO:-${DOWNLOAD}/image.iso}"
QT_TGZ="${QT_TGZ:-${IMPORT}/qt-everywhere-opensource-src-5.6.3.tar.xz}"
GCC_TGZ="${GCC_TGZ:-${IMPORT}/gcc_local.tgz}"
QTB="${QTB:-${BUILD}/qt5-build-shared}"
QT_SRC="${QT_SRC:-${BUILD}/qt5-src/qtbase}"
SF="${TOARU_SYSROOT:-${BUILD}/qt5-sysroot}"
TC="${TOARU_GCC_LOCAL:-${BUILD}/gcc_local}"
KERNEL="${KERNEL:-${BUILD}/kernel.mb}"
QEDIT_BUILD="${QEDIT_BUILD:-${BUILD}/qedit-toaru}"
TCC="${TCC:-${BUILD}/tcc-toaru/bin/x86_64-toaru-tcc}"
TCC_GUEST="${TCC_GUEST:-${BUILD}/tcc-toaru/tcc-guest}"
TCC_SYSROOT="${TCC_SYSROOT:-${BUILD}/tcc-toaru/lib}"
MC_SRC="${MC_SRC:-${DOWNLOAD}/mini-commander}"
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

# Check packages up front and print one install command instead of failing
# hours later in the middle of the Qt build. Fedora 43+ provides 7z in 7zip;
# older releases used p7zip-plugins.
check_fedora_packages() {
    local -a packages=(
        bash coreutils curl git gcc gcc-c++ glibc-devel binutils make patch
        tar gzip xz genisoimage fakeroot qemu-system-x86 python3
        file findutils gawk sed grep diffutils which perl-interpreter
    )
    local version missing
    version=$(. /etc/os-release; echo "${VERSION_ID:-0}")
    if (( 10#${version} >= 43 )); then
        packages+=(7zip)
    else
        packages+=(p7zip p7zip-plugins)
    fi
    missing=()
    local package
    for package in "${packages[@]}"; do
        rpm -q "${package}" >/dev/null 2>&1 || missing+=("${package}")
    done
    if (( ${#missing[@]} )); then
        printf 'error: missing Fedora packages:' >&2
        printf ' %s' "${missing[@]}" >&2
        printf '\nInstall them with:\n  sudo dnf install' >&2
        printf ' %s' "${missing[@]}" >&2
        printf '\n' >&2
        exit 1
    fi
}

if [[ -f /etc/fedora-release ]] && command -v rpm >/dev/null 2>&1; then
    check_fedora_packages
else
    . "${REPO_ROOT}/scripts/need.sh"
    for command_name in curl git gcc g++ make patch ar objcopy readelf \
            file perl python3 cmp which 7z qemu-system-x86_64 fakeroot isoinfo tar gzip; do
        need "${command_name}"
    done
fi

mkdir -p "${DOWNLOAD}" "${BUILD}" "${REPO_ROOT}/_tmp"

download() {
    local url=$1 destination=$2
    [[ -s ${destination} ]] && return 0
    mkdir -p "$(dirname "${destination}")"
    echo "== downloading $(basename "${destination}") ..."
    rm -f "${destination}.part"
    curl --fail --location --retry 3 --output "${destination}.part" "${url}" \
        || { rm -f "${destination}.part"; die "download failed: ${url}"; }
    mv "${destination}.part" "${destination}"
}

download "https://github.com/klange/toaruos/releases/download/v2.3.2/image.iso" "${ISO}"

toolchain_ready() {
    [[ -f ${TC}/x86_64-pc-toaru/include/c++/10.3.0/vector \
       && -f ${TC}/x86_64-pc-toaru/lib/libstdc++.so.6.0.28 \
       && -f ${TC}/lib/gcc/x86_64-pc-toaru/10.3.0/crtbegin.o ]]
}

if ! toolchain_ready; then
    [[ ${TC} == "${BUILD}/gcc_local" ]] \
        || die "TOARU_GCC_LOCAL does not contain the GCC 10.3.0 ToaruOS runtime: ${TC}"
    if [[ ! -s ${GCC_TGZ} ]]; then
        command -v docker >/dev/null 2>&1 || command -v podman >/dev/null 2>&1 \
            || die "fetching gcc_local needs Docker or Podman (Fedora: sudo dnf install podman)"
        echo "== fetching the ToaruOS GCC runtime archive ..."
        "${REPO_ROOT}/scripts/fetch-gcc-local.sh" -o "${GCC_TGZ}"
    fi
    echo "== unpacking the ToaruOS GCC runtime into ${TC} ..."
    tar -tzf "${GCC_TGZ}" | grep -x 'gcc_local/bin/x86_64-pc-toaru-gcc' >/dev/null \
        || die "unexpected GCC archive contents: ${GCC_TGZ}"
    tar -xzf "${GCC_TGZ}" -C "${BUILD}"
fi
toolchain_ready || die "the unpacked ToaruOS GCC runtime is incomplete: ${TC}"

download "https://download.qt.io/archive/qt/5.6/5.6.3/single/qt-everywhere-opensource-src-5.6.3.tar.xz" "${QT_TGZ}"

[[ -f ${REPO_ROOT}/qedit/qedit.pro && -f ${REPO_ROOT}/qedit/support/qview/opt.cc ]] \
    || die "qedit sources or their bundled support files are incomplete"

# QEMU's direct multiboot loader rejects the stock kernel's VBE request. The
# same small header adjustment is used by mc-toaru/mkiso.sh.
if [[ ! -s ${KERNEL} || ${ISO} -nt ${KERNEL} ]]; then
    echo "== preparing ${KERNEL} from the ToaruOS ISO ..."
    mkdir -p "$(dirname "${KERNEL}")"
    isoinfo -R -i "${ISO}" -x /kernel >"${KERNEL}.stock" \
        || die "cannot extract /kernel from ${ISO}"
    python3 -I - "${KERNEL}.stock" "${KERNEL}.part" <<'PY'
import struct, sys

data = bytearray(open(sys.argv[1], "rb").read())
idx = data.find(struct.pack("<I", 0x1BADB002))
if idx < 0:
    sys.exit("multiboot1 header not found in the kernel")
magic, flags, checksum = struct.unpack_from("<III", data, idx)
flags &= ~0x4
checksum = (-(magic + flags)) & 0xFFFFFFFF
struct.pack_into("<III", data, idx, magic, flags, checksum)
open(sys.argv[2], "wb").write(bytes(data))
PY
    mv "${KERNEL}.part" "${KERNEL}"
    rm -f "${KERNEL}.stock"
fi

export TOARU_QT_BIN="${REPO_ROOT}/qt5-toaru/hybrid"
export TOARU_ELFPAD="${REPO_ROOT}/scripts/toaru-elfpad.py"
export TOARU_SYSROOT="${SF}"
export TOARU_GCC_LOCAL="${TC}"
export TOARU_ISO="${ISO}"
export ISO
export QTB QT_SRC QT_TGZ JOBS PAYLOAD
export STAGE="${STAGE:-${BUILD}/qt5-stage}"
export LD_LIBRARY_PATH="${TC}/x86_64-pc-linux-gnu/x86_64-pc-toaru/lib:${TC}/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"

# ------------------------------------------------------------ 3) sysroot
if [[ ! -f ${SF}/dyn/libtoaru_yutani.so ]]; then
    echo "== making the Qt sysroot from the ToaruOS ISO ..."
    "${REPO_ROOT}/qt5-toaru/scripts/make-sysroot.sh"
fi

# ------------------------------------------------------------ 4) shared Qt
if [[ ${REBUILD} == 1 || ! -x ${QTB}/bin/qmake || ! -e ${QTB}/lib/libQt5Widgets.so ]]; then
    echo "== building shared Qt 5.6.3 (the first run takes a long time) ..."
    "${REPO_ROOT}/qt5-toaru/scripts/build-qt5-shared.sh"
fi
[[ -x ${QTB}/bin/qmake && -e ${QTB}/lib/libQt5Widgets.so ]] \
    || die "shared Qt is not usable in ${QTB}"

# ------------------------------------------------------------ 5) QPA plugin
echo "== building the toaru QPA plugin ..."
if ! "${REPO_ROOT}/qt5-toaru/scripts/build-qpa-toaru.sh" >"${BUILD}/qt5-qpa-build.log" 2>&1; then
    tail -40 "${BUILD}/qt5-qpa-build.log" >&2
    die "QPA plugin build failed (log: ${BUILD}/qt5-qpa-build.log)"
fi
[[ -f ${BUILD}/qt5-qpa-toaru/libqtoaru.so ]] \
    || die "missing ${BUILD}/qt5-qpa-toaru/libqtoaru.so"

# ------------------------------------------------------------ 6) qedit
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

# ---------------------------------------- 7) TinyCC, mini-commander, examples
# The same guest toolchain payload as tests/run-toaru.sh: the example sources
# in /extras/examples are compiled with the in-guest tcc (qedit's Examples
# menu uses /extras/tcc/bin/tcc).
if [[ ! -x ${TCC} || ! -f ${TCC_GUEST} || ! -f ${TCC_SYSROOT}/libc.a ]]; then
    echo "== building TinyCC (cross compiler and guest tcc; this takes a while) ..."
    "${REPO_ROOT}/scripts/mktcc.sh"
fi
[[ -x ${TCC} && -f ${TCC_GUEST} && -f ${TCC_SYSROOT}/libc.a ]] \
    || die "TinyCC is not usable (run scripts/mktcc.sh)"

if [[ ! -d ${MC_SRC}/.git ]]; then
    [[ ! -e ${MC_SRC} ]] || die "mini-commander source path exists but is not a git checkout: ${MC_SRC}"
    echo "== downloading mini-commander ..."
    git clone --depth 1 https://github.com/Tomas-M/mini-commander.git "${MC_SRC}" \
        || die "git clone mini-commander"
fi
if [[ ! -x ${MC_BIN} ]]; then
    echo "== building mini-commander ..."
    SRC="${MC_SRC}" TCC="${TCC}" SYSROOT="${TCC_SYSROOT}" OUT="${BUILD}/output" \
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

# ------------------------------------------------------------ 7) ramdisk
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

# ------------------------------------------------------------ 8) VM
if [[ ${STOP} == 1 ]]; then
    "${VM}" stop >/dev/null 2>&1 || true
fi

echo "== starting ToaruOS (VISIBLE=${VISIBLE}, graphical session) ..."
VISIBLE="${VISIBLE}" HEADLESS=0 INITRD="${RAMDISK}" KERNEL="${KERNEL}" "${VM}" start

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
