#!/bin/bash
# build.sh — builds miniCommander (and test programs) FOR TOARUOS with the cross
# compiler from ../scripts/mktcc.sh, i.e. without QEMU and without compiling inside the guest.
#
#   ./build.sh probe            ttyprobe (termios / terminal size)
#   ./build.sh mc               miniCommander  => _build/output/mc
#   ./build.sh clean            deletes _build/output
#
# Sources: _build/minicmd/mini-commander is an **unmodified** git clone of
# https://github.com/Tomas-M/mini-commander.  It is built from a copy in _build/output/src, to
# which patches/mc-toaru.patch is applied (generated from that same tree:
#   cd _build/output/src && git diff --no-index ... — see patches/README).
# The ToaruOS-specific layer is toaru/ (ncurses shim + compat + missing
# headers); it is not copied into the sources, it is only given precedence over the
# system headers via -I.
#
# Compiler: _build/tcc-toaru/bin/x86_64-toaru-tcc (../scripts/mktcc.sh), sysroot with
# libc.a, crt*.o and ToaruOS headers from the ISO.  Every image is verified with
# toaru-elfpad.py — the ToaruOS loader maps PT_LOAD page by page from p_vaddr,
# so an unaligned segment loses its last page (README §5i).
set -u

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
TOP=$(cd "$HERE/.." && pwd)
TCC=${TCC:-$TOP/_build/tcc-toaru/bin/x86_64-toaru-tcc}
SYSROOT=${SYSROOT:-$TOP/_build/tcc-toaru/lib}
SRC=${SRC:-$TOP/_build/minicmd/mini-commander}   # unmodified miniCommander sources
OUT=${OUT:-$TOP/_build/output}
WORK=$OUT/src
PATCH=$HERE/patches/mc-toaru.patch
ELFPAD=$TOP/scripts/toaru-elfpad.py

# The port patch was generated against this upstream commit and applies to it
# exactly.  Newer snapshots (the Nov 2026 archive-browser/editor commits) add
# code that needs further porting, so pin the sources like scripts/mktcc.sh
# pins TinyCC.  MC_COMMIT=0 disables the pin.
MC_COMMIT=${MC_COMMIT:-f5024ed4bdee4645a906e2526115defd2f2415f9}

die() { echo "error: $*" >&2; exit 1; }
[[ -x $TCC ]] || die "missing cross compiler $TCC — run ../scripts/mktcc.sh"
[[ -d $SYSROOT/include ]] || die "missing sysroot $SYSROOT — run ../scripts/mktcc.sh"

CC="$TCC -B$SYSROOT -I$HERE/toaru"
mkdir -p "$OUT"

check() {  # image format per the ToaruOS loader requirements
    file "$1" | sed 's/,.*//' | sed "s|^|  image: |"
    python3 -I "$ELFPAD" --check "$1" || die "bad image format $1"
}

pin() {  # check out MC_COMMIT in a git clone (fetching history if needed)
    [[ -n $MC_COMMIT && $MC_COMMIT != 0 ]] || return 0
    local have
    have=$(git -C "$SRC" rev-parse HEAD 2>/dev/null || true)
    [[ $have == "$MC_COMMIT" ]] && return 0
    if ! git -C "$SRC" cat-file -e "${MC_COMMIT}^{commit}" 2>/dev/null; then
        if [[ $(git -C "$SRC" rev-parse --is-shallow-repository 2>/dev/null) == true ]]; then
            git -C "$SRC" fetch --unshallow origin || die "git fetch --unshallow $SRC"
        else
            git -C "$SRC" fetch origin || die "git fetch $SRC"
        fi
    fi
    git -C "$SRC" checkout --detach "$MC_COMMIT" > /dev/null \
        || die "cannot check out mini-commander $MC_COMMIT in $SRC"
    echo "pinned mini-commander to ${MC_COMMIT:0:7}"
}

stage() {  # _build/output/src = clean sources + our patch, from scratch every time
    [[ -d $SRC ]] || die "missing miniCommander sources: $SRC (SRC=/path)"
    rm -rf "$WORK"; mkdir -p "$WORK"
    # Always from HEAD, not from the working tree: it may have changes already applied
    # (and git apply would then fail). The patch in patches/ is the only carrier of the port.
    if git -C "$SRC" rev-parse --git-dir > /dev/null 2>&1; then
        pin
        git -C "$SRC" archive HEAD | tar x -C "$WORK" || die "git archive $SRC"
    else
        (cd "$SRC" && tar cf - --exclude=.git .) | (cd "$WORK" && tar xf -) || die "copy of sources"
    fi
    if [[ -f $PATCH ]]; then
        # patch(1), not "git apply": _build/output/ is inside the project repository
        # and git apply silently skips files that .gitignore matches.
        # --batch never stops at a prompt; --no-backup-if-mismatch stops patch
        # from dropping *.orig files into the tree (an older patch even carried
        # an init.c.orig "file" and collided with such a backup).
        (cd "$WORK" && patch -p1 -s --batch --no-backup-if-mismatch < "$PATCH") \
            || die "patch $PATCH failed to apply"
        echo "applied patch: $(basename "$PATCH")"
    else
        echo "warning: without patch $PATCH — original sources"
    fi
}

case "${1:-mc}" in
    clean) rm -rf "$OUT"; echo "deleted $OUT"; exit 0 ;;

    probe)
        $CC -o "$OUT/ttyprobe" "$HERE/probe/ttyprobe.c" || die "ttyprobe"
        check "$OUT/ttyprobe"
        echo "done: $OUT/ttyprobe ($(stat -c%s "$OUT/ttyprobe") B)"
        ;;

    stage) stage; echo "sources prepared in $WORK" ;;

    mc)
        stage
        # header order: toaru/ before the system sysroot — ncurses.h,
        # wctype.h, grp.h, sys/syscall.h, linux/fs.h are our own
        $CC -o "$OUT/mc" \
            "$WORK/mc.c" "$WORK/cmd.c" "$WORK/operations.c" "$WORK/dialog.c" \
            "$WORK/filelist.c" "$WORK/init.c" "$WORK/panel.c" "$WORK/ui.c" \
            "$WORK/view_edit.c" "$WORK/progress.c" \
            "$HERE/toaru/compat.c" "$HERE/toaru/curses.c" \
            -D_LARGEFILE_SOURCE -D_LARGEFILE64_SOURCE -D_FILE_OFFSET_BITS=64 \
            || die "miniCommander"
        check "$OUT/mc"
        echo "done: $OUT/mc ($(stat -c%s "$OUT/mc") B)"
        ;;

    *) die "don't know what to build: $1 (probe | stage | mc | clean)" ;;
esac
