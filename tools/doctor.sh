#!/bin/bash
# tools/doctor.sh: is everything needed to build an image in place?
# Run it with `make doctor`, which supplies the settings. Changes nothing.

PATH="$PATH:/usr/sbin:/sbin"
A="${ARKMICRO_DIR:?run this with: make doctor}"
bad=0

have() {    # have DESCRIPTION FIX PATH...
    local what="$1" fix="$2" p
    shift 2
    for p in "$@"; do
        if [[ ! -e "$p" ]]; then
            echo "  MISSING  $what  ->  $fix"
            bad=1
            return
        fi
    done
    echo "  ok       $what"
}

missing=""
for entry in parted:parted mkfs.fat:dosfstools mcopy:mtools mkfs.ext4:e2fsprogs depmod:kmod \
             fakeroot:fakeroot rsync:rsync python3:python3 xz:xz-utils readelf:binutils \
             gcc:build-essential bison:bison flex:flex bc:bc curl:curl git-lfs:git-lfs; do
    command -v "${entry%%:*}" >/dev/null || missing="$missing ${entry##*:}"
done
if [[ -n "$missing" ]]; then
    echo "  MISSING  programs  ->  sudo apt install$missing"
    bad=1
else
    echo "  ok       programs"
fi

have "submodules"      "make setup"  custom_ui/third_party/lvgl/lvgl.h custom_ui/third_party/nanopb/pb.h
have "linux-arkmicro"  "make setup"  "$A/linux" "$A/u-boot"
have "main compiler"   "make setup"  "$A/buildroot-external/toolchain/$TC_ROOTFS"
have "kernel compiler" "make setup"  "$A/buildroot-external/toolchain/$TC_KERNEL"
have "source packages" "make setup"  "$A"/buildroot-external/local-src/{openssl-1.1.1w,dbus-1.12.20,hostapd-2.10,wpa_supplicant-2.10,fakeroot-1.31} \
                                     build/openssl-3.5.10
have "kernel"          "make kernel" "$A/linux/arch/arm/boot/zImage" "$A/linux/System.map"
have "GPU driver"      "make gpu"    "$A/compiled_modules/lib/modules/4.19.192/galcore.ko"
have "U-Boot"          "make uboot"  "$A/u-boot/u-boot.bin"
have "root filesystem" "make rootfs" "$A/buildroot/output/images/rootfs.tar"

now="$(git -C "$A" rev-parse HEAD 2>/dev/null || echo none)"
if [[ "$now" == "$ARKMICRO_REV" ]]; then
    echo "  ok       linux-arkmicro is at the matching commit"
else
    echo "  note     linux-arkmicro is at $now"
    echo "           this version was made with $ARKMICRO_REV"
fi

if [[ $bad == 0 ]]; then echo "Ready: make image"; fi
exit $bad
