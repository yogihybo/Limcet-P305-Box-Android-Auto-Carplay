#!/bin/bash
# Makes an image that runs the box's factory interface from a microSD card or a
# USB stick. Nothing in the box is written.
#
#   stock/build_factory_image.sh [IMAGE]     (default: dist/factory-interface.img)
#
# The factory's own Linux 3.4 can't start from a card or stick, so the image has
# the factory's programs on this project's old Linux 4.19:
#   firmware_source/         the factory's files
#   stock/firmware_overlay/  changes they need to run on 4.19
#   LINUX_4_19               a linux-arkmicro folder with Linux 4.19 built in it
#                            (default: ../linux-arkmicro-4.19, then ../linux-arkmicro)
# stock/README.md says how to build 4.19.
#
# Needs fakeroot, rsync, sfdisk, mkfs.fat, mkfs.ext4, mtools and depmod. No root.
set -euo pipefail
export PATH="$PATH:/usr/sbin:/sbin"
TOP="$(cd "$(dirname "$0")/.." && pwd)"
die() { echo "$*" >&2; exit 1; }

IMAGE="${1:-$TOP/dist/factory-interface.img}"
case "$IMAGE" in
    -*) sed -n '2,17s/^# \{0,1\}//p' "$0"; exit 1 ;;
    /dev/*) die "Give an image file, not a device. Then write it with Etcher." ;;
esac
for t in fakeroot rsync sfdisk mkfs.fat mkfs.ext4 e2fsck mcopy depmod; do
    command -v $t >/dev/null || die "$t is missing: sudo apt install fakeroot rsync fdisk dosfstools e2fsprogs mtools kmod"
done
# Files in the image must belong to root. fakeroot does that without being root.
[[ -n "${FAKEROOTKEY:-}" ]] || exec fakeroot -- "$0" "$@"

K=""
for d in "${LINUX_4_19:-}" "$TOP/../linux-arkmicro-4.19" "$TOP/../linux-arkmicro"; do
    if [[ -n "$d" && -f "$d/linux/arch/arm/boot/zImage" && -d "$d/compiled_modules/lib/modules" ]]; then K="$d"; break; fi
done
[[ -n "$K" ]] || die "No built Linux 4.19 found. See stock/README.md."
KVER="$(basename "$K"/compiled_modules/lib/modules/4.19.*)"
MODULES="$K/compiled_modules/lib/modules/$KVER"
[[ -f "$MODULES/galcore.ko" ]] || die "$MODULES has no galcore.ko, the factory interface's graphics driver. See stock/README.md."

SRC="$TOP/firmware_source"; OVERLAY="$TOP/stock/firmware_overlay"; BOOT="$TOP/image/boot"
mkdir -p "$TOP/build" "$(dirname "$IMAGE")"
W="$(mktemp -d "$TOP/build/factory.XXXXXX")"; trap 'rm -rf "${W:?}" "${IMAGE:?}.part"' EXIT
R="$W/root"; B="$W/boot"; D="$W/data"; mkdir "$R" "$B" "$D"

echo "Factory files"
rsync -a --exclude=.gitkeep "$SRC/mtd6_rootfs/" "$R/"
rsync -a --exclude=/README.md --exclude=/busybox-applets.manifest "$OVERLAY/" "$R/"
rsync -a --exclude=.gitkeep "$SRC/mtd7_userdata/" "$D/"
mkdir -p "$R"/{proc,sys,dev,tmp,data,media,var,nanddata}
for f in mtd8_bootlogo/bootlogo mtd9_bootanimation/bootanimation mtd10_reversingtrack/reversingtrack mtd11_unicode/unicode; do
    if [[ -s "$SRC/$f" ]]; then cp "$SRC/$f" "$R/nanddata/"; fi
done

# Git here has neither the links nor the permissions of the factory's files.
while read -r link target; do
    mkdir -p "$(dirname "$R/$link")"; ln -sfn "$target" "$R/$link"
done < <(cat "$TOP/stock/rootfs.symlinks" "$OVERLAY/busybox-applets.manifest" | tr -d '\r' | grep -v '^#')
find "$R/etc" -type f \( -name '*.sh' -o -name rcS -o -name inittab -o -name profile -o -name fstab \) -exec sed -i 's/\r$//' {} +
find "$R" -type f \( -path '*/bin/*' -o -path '*/sbin/*' -o -path '*/etc/rc.d/*' -o -name '*.sh' -o -name '*.so' -o -name '*.so.*' \) -exec chmod 755 {} +
find "$R" -type f ! -name '*.ko' ! -perm -u+x -print0 | while IFS= read -r -d '' f; do
    case "$(head -c 4 "$f" | od -An -tx1 | tr -d ' \n')" in 7f454c46|2321*) chmod 755 "$f" ;; esac
done

echo "Linux $KVER from $K"
rm -rf "$R/lib/modules"; mkdir -p "$R/lib/modules/$KVER"
rsync -a --exclude=/build --exclude=/source "$MODULES/" "$R/lib/modules/$KVER/"
ln -s "$KVER" "$R/lib/modules/3.4.0"     # the path the factory's programs use
( cd "$R/lib/modules/$KVER"               # and the names they use for Wi-Fi drivers
  find kernel/drivers/net/wireless/realtek -name '*.ko' | while read -r m; do ln -s "$m" "wlan_${m##*/}"; done
  ln -sfn kernel/drivers/net/wireless/realtek/rtl8811cu/rtl8811cu.ko wlan_rtl8821cu.ko; [[ -e wlan_rtl8821cu.ko ]] )
bad="$(depmod -b "$R" -e -F "$K/linux/System.map" "$KVER" 2>&1 | grep 'needs unknown symbol' || true)"
[[ -z "$bad" ]] || die "The modules don't match the kernel: $bad"
chown -R 0:0 "$R" "$D"

cp "$K/linux/arch/arm/boot/zImage" "$K/linux/arch/arm/boot/dts/ark1668_limcet_p305.dtb" \
   "$BOOT"/{UBOOT.BIN,arkdata.ini,zImage_stock,bootlogo.raw,bootlogo_sd.raw,bootlogo_usb.raw,bootlogo_nand.raw} "$B/"
cp "$SRC/mtd10_reversingtrack/reversingtrack" "$B/reversingtrack.raw"
sed 's/ ro / rw /' "$BOOT/uEnv.txt" > "$B/uEnv.txt"

echo "Image"
P="$IMAGE.part"; rm -f "$P"; truncate -s 1024M "$P"
printf '%s\n' 'start=1MiB, size=63MiB, type=c, bootable' 'start=65MiB, size=700MiB, type=83' 'start=766MiB, type=83' | sfdisk -q --label dos "$P"
truncate -s 63M "$W/p1"; truncate -s 700M "$W/p2"; truncate -s 258M "$W/p3"
mkfs.fat -F 32 -n BOOT -h 2048 "$W/p1" >/dev/null
# UBOOT.BIN first: the factory loader only looks at the first two entries of the root folder.
mcopy -i "$W/p1" "$B/UBOOT.BIN" ::
find "$B" -mindepth 1 -maxdepth 1 ! -name UBOOT.BIN -print0 | sort -z | xargs -0 sh -c 'mcopy -i "$0" "$@" ::' "$W/p1"
# Without these two features, so that U-Boot and older kernels can read it.
mkfs.ext4 -q -F -O ^64bit,^metadata_csum -L rootfs   -d "$R" "$W/p2"
mkfs.ext4 -q -F -O ^64bit,^metadata_csum -L userdata -d "$D" "$W/p3"
e2fsck -fn "$W/p2" >/dev/null 2>&1 || die "The root filesystem didn't pass its check."
dd if="$W/p1" of="$P" bs=1M seek=1   conv=notrunc,sparse status=none
dd if="$W/p2" of="$P" bs=1M seek=65  conv=notrunc,sparse status=none
dd if="$W/p3" of="$P" bs=1M seek=766 conv=notrunc,sparse status=none
mv "$P" "$IMAGE"
echo "Made $IMAGE"
