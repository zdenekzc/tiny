#!/usr/bin/env bash
# build-arm64.sh — one-click start of ToaruOS ARM64 in QEMU with a visible window.
#
#   ./tests/build-arm64.sh
#
# What the script does (everything can be deleted and run again at any time):
#   1. checks the host tools it needs (qemu-system-aarch64, curl, unzip),
#   2. obtains the ARM64 artefacts (bootstub, misaka-kernel, ramdisk.igz):
#        a) a local build in _build/toaruos-{native,docker}-aarch64/src, if any,
#        b) otherwise the official aarch64-virt.zip from the ToaruOS 2.3.2
#           release, downloaded into _import/download/ and extracted,
#        c) otherwise a native build via ./scripts/build-toaruos.sh -a native,
#   3. starts QEMU-system-aarch64 with those artefacts and opens a GTK window.
#
# Optional environment variables:
#   REBUILD=1     ignore the release download and build from source
#
# The script is intended for use in CI or local testing. It mirrors the
# functionality of tests/build-toaru.sh for x86_64, but uses the aarch64 artefacts.

set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD_DIR="${REPO_ROOT}/_build"
IMPORT_DIR="${REPO_ROOT}/_import"
REL_DIR="${IMPORT_DIR}/download/aarch64-virt"
REL_ZIP="${IMPORT_DIR}/download/aarch64-virt.zip"
REL_URL="https://github.com/klange/toaruos/releases/download/v2.3.2/aarch64-virt.zip"
REBUILD=${REBUILD:-0}

die() { echo "error: $*" >&2; exit 1; }
. "${REPO_ROOT}/scripts/need.sh"   # need(): dependency check with package-install hints

need qemu-system-aarch64
need curl
need unzip
need fakeroot

# Return the directory holding a usable local build, or nothing.
local_build_src() {
    local d
    for d in "${BUILD_DIR}/toaruos-native-aarch64/src" "${BUILD_DIR}/toaruos-docker-aarch64/src"; do
        if [[ -f "${d}/bootstub" && -f "${d}/misaka-kernel" && -f "${d}/ramdisk.igz" ]]; then
            echo "$d"; return
        fi
    done
}

# Download and extract the official release if it is not already there.
fetch_release() {
    if [[ ! -f "${REL_DIR}/misaka-kernel" ]]; then
        if [[ ! -f "${REL_ZIP}" ]]; then
            echo "== downloading the official aarch64-virt.zip ..."
            mkdir -p "${IMPORT_DIR}/download"
            if curl -L --fail -o "${REL_ZIP}.part" "${REL_URL}"; then
                mv "${REL_ZIP}.part" "${REL_ZIP}"
            else
                rm -f "${REL_ZIP}.part"
                echo "warning: release download failed" >&2
                return 1
            fi
        fi
        mkdir -p "${REL_DIR}"
        unzip -o "${REL_ZIP}" -d "${REL_DIR}" > /dev/null || die "unzip aarch64-virt.zip"
    fi
    [[ -f "${REL_DIR}/bootstub" && -f "${REL_DIR}/misaka-kernel" && -f "${REL_DIR}/ramdisk.igz" ]]
}

# ------------------------------------------------------- 1) artefacts
SRC=$(local_build_src)
if [[ -n "$SRC" ]]; then
    echo "== using the local ToaruOS ARM64 build: ${SRC}"
elif [[ "$REBUILD" != 1 ]] && fetch_release; then
    SRC="${REL_DIR}"
    echo "== using the official ToaruOS 2.3.2 aarch64-virt artefacts: ${SRC}"
else
    echo "== building ARM64 ToaruOS with ./scripts/build-toaruos.sh -a native ..."
    "${REPO_ROOT}/scripts/build-toaruos.sh" -a native || die "build-toaruos.sh -a native failed"
    SRC=$(local_build_src)
    [[ -n "$SRC" ]] || die "unable to locate the ARM64 build output after building"
fi

for f in bootstub misaka-kernel ramdisk.igz; do
    [[ -f "${SRC}/${f}" ]] || die "missing ${f} in ${SRC}"
done

# ------------------------------------------------------- 2) run
echo "== starting ToaruOS ARM64 in QEMU (window will appear)..."
qemu-system-aarch64 -M virt -cpu cortex-a72 -m 2G -smp 2 \
    -display gtk \
    -kernel "${SRC}/bootstub" \
    -append "root=/dev/ram0 start=--headless" \
    -fw_cfg name=opt/org.toaruos.kernel,file="${SRC}/misaka-kernel" \
    -fw_cfg name=opt/org.toaruos.initrd,file="${SRC}/ramdisk.igz"
