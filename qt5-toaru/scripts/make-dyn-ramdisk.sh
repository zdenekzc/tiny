#!/bin/bash
# make-dyn-ramdisk.sh - stage the shared Qt into a ToaruOS ramdisk at
# /usr/lib (libraries), /usr/lib/qt5/plugins/platforms (QPA plugin) and
# /extras (test programs + fonts), so a plain dynamic Qt application can
# start with no LD_LIBRARY_PATH at all.
#
#   sh scripts/make-dyn-ramdisk.sh
#   INITRD=_build/qt5-dyn-ramdisk.tgz HEADLESS=1 ./scripts/toaru-vm.sh start
#
# Uses the stock ISO's ramdisk as the base; ownership is preserved through
# fakeroot (as mc-toaru/mkiso.sh does).
set -e
if [ -z "${MK_DYN_FR:-}" ] && command -v fakeroot > /dev/null 2>&1; then
    exec fakeroot -- env MK_DYN_FR=1 bash "$0" "$@"
fi
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/.." && pwd)
ISO=${TOARU_ISO:-$ROOT/_import/download/image.iso}
QTB=${QTB:-$ROOT/_build/qt5-build-shared}
SF=${TOARU_SYSROOT:-$ROOT/_build/qt5-sysroot}
TC=${TOARU_GCC_LOCAL:-/abc/tiny/_library/gcc_local}
STAGE=${STAGE:-$ROOT/_build/qt5-stage}
PAYLOAD=${PAYLOAD:-$ROOT/_build/qt5-dyn-payload}
OUT=${OUT:-$ROOT/_build/qt5-dyn-ramdisk.tgz}

[ -f "$ISO" ] || { echo "missing ISO: $ISO"; exit 1; }
[ -e "$QTB/lib/libQt5Core.so" ] || { echo "missing shared Qt (run scripts/build-qt5-shared.sh)"; exit 1; }

echo "== staging Qt into $STAGE/usr"
rm -rf "$STAGE"
mkdir -p "$STAGE/usr/lib/qt5/plugins/platforms"
cp -a "$QTB"/lib/libQt5Core.so* "$QTB"/lib/libQt5Gui.so* "$QTB"/lib/libQt5Widgets.so* \
    "$STAGE/usr/lib/"
cp -a "$QTB/plugins/platforms/libqminimal.so" "$STAGE/usr/lib/qt5/plugins/platforms/"
case "${WITH_QTOARU:-auto}" in
    0|no) ;;
    *) QPA=${QPA:-$ROOT/_build/qt5-qpa-toaru/libqtoaru.so}
       if [ -f "$QPA" ]; then
           cp -a "$QPA" "$STAGE/usr/lib/qt5/plugins/platforms/"
       elif [ "${WITH_QTOARU:-auto}" = yes ]; then
           echo "missing $QPA (run scripts/build-qpa-toaru.sh)"; exit 1
       fi ;;
esac
cp -L "$TC/x86_64-pc-toaru/lib/libstdc++.so.6.0.28" "$STAGE/usr/lib/"
ln -sf libstdc++.so.6.0.28 "$STAGE/usr/lib/libstdc++.so.6"
ln -sf libstdc++.so.6 "$STAGE/usr/lib/libstdc++.so"
cp "$SF/dyn/libtoaru-compat.so" "$STAGE/usr/lib/"
# Qt links -lpthread/-ldl/-lrt; on ToaruOS they all live in libc.so
ln -sf /lib/libc.so "$STAGE/usr/lib/libpthread.so"
ln -sf /lib/libc.so "$STAGE/usr/lib/libdl.so"
ln -sf /lib/libc.so "$STAGE/usr/lib/librt.so"
chmod -R a+rX "$STAGE/usr"

echo "== repacking the stock ramdisk with /usr/lib"
TMP=$(mktemp -d "$ROOT/_tmp/dynrd.XXXXXX")
trap 'rm -rf "$TMP"' EXIT
isoinfo -R -i "$ISO" -x /ramdisk.igz > "$TMP/r.igz" || { echo "cannot extract ramdisk.igz"; exit 1; }
mkdir -p "$TMP/root"
gzip -dc "$TMP/r.igz" | tar --same-owner -xf - -C "$TMP/root"
cp -a "$STAGE/usr/lib/." "$TMP/root/usr/lib/"
if [ -d "$PAYLOAD" ]; then
    echo "== copying payload $PAYLOAD into /extras"
    mkdir -p "$TMP/root/extras"
    cp -a "$PAYLOAD"/. "$TMP/root/extras/"
    # Same PATH links as mc-toaru/mkiso.sh: the binaries stay in /extras.
    [ -f "$TMP/root/extras/mc" ] && ln -sf /extras/mc "$TMP/root/bin/mc"
    [ -f "$TMP/root/extras/tcc/bin/tcc" ] && ln -sf /extras/tcc/bin/tcc "$TMP/root/bin/tcc"
    [ -f "$TMP/root/extras/qedit" ] && ln -sf /extras/qedit "$TMP/root/bin/qedit"
    true
fi

# A "Tiny" submenu in the panel's Applications menu: mc, qedit and tcc (the
# latter opens a terminal that prints tcc's usage and waits for Enter).
MENU="$TMP/root/etc/panel.menu"
if [ -f "$MENU" ] && ! grep -q '^&tiny,' "$MENU"; then
    echo "== adding the Tiny submenu to /etc/panel.menu"
    awk '1; $0 == ":_" { print "&tiny,star,Tiny" }' "$MENU" > "$MENU.new" && mv "$MENU.new" "$MENU"
    cat >>"$MENU" <<'EOS'

:tiny
exec mc,folder,mini-commander
exec qedit,file,qedit
exec terminal /bin/sh /extras/tcc-usage.sh,utilities-terminal,tcc
EOS
fi
if [ -n "${AUTOSTART:-}" ]; then
    echo "== autostarting $AUTOSTART in the graphical session"
    YUTANIRC="$TMP/root/home/local/.yutanirc"
    [ -f "$YUTANIRC" ] || { echo "missing $YUTANIRC"; exit 1; }
    touch "$TMP/root/home/local/.tutorial-shown"
    EXTRA_ENV=""
    [ -n "${AUTOSTART_ANIM:-}" ] && EXTRA_ENV="$EXTRA_ENV\nexport QTWIN_ANIM=1"
    [ -n "${AUTOSTART_STATIC:-}" ] && EXTRA_ENV="$EXTRA_ENV\nexport QTWIN_STATIC=1"
    [ -n "${AUTOSTART_DEBUG:-}" ] && EXTRA_ENV="$EXTRA_ENV\nexport QTOARU_DEBUG=1"
    [ -n "${AUTOSTART_WARP:-}" ] && EXTRA_ENV="$EXTRA_ENV\nexport QTOARU_WARP=$AUTOSTART_WARP"
    [ -n "${AUTOSTART_SELFTEST:-}" ] && EXTRA_ENV="$EXTRA_ENV\nexport QTOARU_SELFTEST=1"
    sed -i "s|^exec panel|export QT_QPA_PLATFORM=toaru\nexport QT_QPA_FONTDIR=/extras/fonts$EXTRA_ENV\n$AUTOSTART \&\nexec panel|" "$YUTANIRC"
fi
# same packing as mc-toaru/mkiso.sh: top-level names without a "./" prefix
bash -c 'cd "$1" && find . -mindepth 1 -maxdepth 1 -printf "%P\0" \
     | tar --null --numeric-owner -cf - -T -' _ "$TMP/root" | gzip -9 -n > "$OUT"
echo "ramdisk: $OUT"
echo "boot: INITRD=$OUT HEADLESS=1 $ROOT/scripts/toaru-vm.sh start"
