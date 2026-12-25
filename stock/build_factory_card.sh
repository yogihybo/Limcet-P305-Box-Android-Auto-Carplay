#!/bin/bash
# Makes a small microSD card image that starts the box's factory interface.
#
#   stock/build_factory_card.sh [IMAGE]      (default: dist/factory-interface.img)
#
# The factory system stays where it is, in the box's internal flash. The card
# only holds this project's U-Boot and one setting that tells it to start the
# factory system instead of looking for a USB stick first. Nothing in the box
# is written. Taking the card out starts the factory interface as well. The
# factory kernel is also on the card, for when U-Boot can't read the flash copy.
#
# Needs sfdisk, mkfs.fat and mtools. No root. Write the image to a microSD card
# with balenaEtcher or Raspberry Pi Imager.
set -euo pipefail
export PATH="$PATH:/usr/sbin:/sbin"
TOP="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE="${1:-$TOP/dist/factory-interface.img}"
BOOT="$TOP/image/boot"

case "$IMAGE" in
    -*) sed -n '2,14s/^# \{0,1\}//p' "$0"; exit 1 ;;
    /dev/*) echo "Give an image file, not a device. Then write it with Etcher." >&2; exit 1 ;;
esac
for t in sfdisk mkfs.fat mcopy; do
    command -v $t >/dev/null || { echo "$t is missing: sudo apt install fdisk dosfstools mtools" >&2; exit 1; }
done

mkdir -p "$(dirname "$IMAGE")"
tmp="$(mktemp -d)"; trap 'rm -rf "${tmp:?}" "${IMAGE:?}.part"' EXIT
printf 'uenvcmd=run nandboot\n' > "$tmp/uEnv.txt"

rm -f "$IMAGE.part"
truncate -s 65M "$IMAGE.part"
echo 'start=2048, type=c, bootable' | sfdisk -q --label dos "$IMAGE.part"
mkfs.fat -F 32 -n FACTORY --offset 2048 "$IMAGE.part" 65536 >/dev/null
mcopy -i "$IMAGE.part@@1M" "$BOOT/UBOOT.BIN" "$BOOT/bootlogo.raw" "$BOOT/bootlogo_nand.raw" \
    "$BOOT/zImage_stock" "$tmp/uEnv.txt" ::
for f in "$BOOT/UBOOT.BIN" "$BOOT/zImage_stock" "$tmp/uEnv.txt"; do
    mcopy -i "$IMAGE.part@@1M" "::${f##*/}" - | cmp - "$f"
done
mv "$IMAGE.part" "$IMAGE"
echo "Made $IMAGE"
