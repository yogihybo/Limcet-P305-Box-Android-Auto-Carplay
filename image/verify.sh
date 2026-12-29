#!/bin/bash
# Check a built custom_ui SD image without booting it (no root needed).
#
# Usage: image/verify.sh IMAGE [--release]
#   --release   also fail on SSH keys, which must never be distributed
#
# Checks: filesystems are clean and U-Boot/3.4-compatible, boot files are
# present, every module symbol resolves, every ELF file's libraries exist,
# and permissions/ownership are sane.
set -uo pipefail
export PATH="$PATH:/usr/sbin:/sbin"
IMAGE="${1:?usage: image/verify.sh IMAGE [--release]}"; RELEASE="${2:-}"
[[ -f "$IMAGE" ]] || { echo "No such image: $IMAGE" >&2; exit 2; }
W="$(mktemp -d)"; trap 'chmod -R u+rwX "$W" 2>/dev/null; rm -rf "$W"' EXIT
fails=0
ok()  { echo "  ok    $*"; }
bad() { echo "  FAIL  $*"; fails=$((fails + 1)); }
check() { local d="$1"; shift; if "$@" >/dev/null 2>&1; then ok "$d"; else bad "$d"; fi; }

# Partition n -> file, using the image's own partition table.
part() {
    local line s c
    line="$(parted -sm "$IMAGE" unit s print | grep "^$1:")"
    s="$(cut -d: -f2 <<<"$line" | tr -d s)"; c="$(cut -d: -f4 <<<"$line" | tr -d s)"
    dd if="$IMAGE" of="$W/p$1" bs=1M iflag=skip_bytes,count_bytes \
        skip=$((s * 512)) count=$((c * 512)) conv=sparse status=none
}
for n in 1 2 3; do part $n; done

echo "Filesystems"
check "p1 FAT is clean" fsck.fat -n "$W/p1"
for n in 2 3; do
    check "p$n ext4 is clean" e2fsck -fn "$W/p$n"
    if dumpe2fs -h "$W/p$n" 2>/dev/null | grep -E '^Filesystem features' | grep -qE '64bit|metadata_csum|orphan_file'; then
        bad "p$n has ext4 features the boot chain can't read"
    else ok "p$n ext4 features are compatible"; fi
done

echo "Boot partition"
for f in UBOOT.BIN zImage ark1668_limcet_p305.dtb uEnv.txt bootlogo.raw bootlogo_sd.raw bootlogo_usb.raw bootlogo_nand.raw arkdata.ini uboot_stock.bin zImage_stock reversingtrack.raw; do
    check "$f" env MTOOLS_SKIP_CHECK=1 mcopy -n -i "$W/p1" "::$f" "$W/$f"
done
check "UBOOT.BIN is where the factory loader looks: among the first two entries" python3 -I -c '
import struct,sys
f=open(sys.argv[1],"rb"); v=f.read(512); n=v[16]*struct.unpack_from("<I",v,36)[0]; spc=v[13]; res,=struct.unpack_from("<H",v,14); clus,=struct.unpack_from("<I",v,44)
f.seek((res+n+(clus-2)*spc)*512); d=f.read(64); sys.exit(b"UBOOT   BIN" not in (d[:11],d[32:43]))' "$W/p1"
check "UBOOT.BIN has the ARK header" python3 -I -c 'import struct,sys; sys.exit(struct.unpack_from("<I",open(sys.argv[1],"rb").read(64),60)[0]!=0x12345678)' "$W/UBOOT.BIN"
check "uEnv.txt keeps U-Boot's own start order" sh -c "! grep -qE '^(uenvcmd|bootcmd)=' '$W/uEnv.txt'"
check "uEnv.txt starts with a read-only root" grep -qE '^bootargs_common=.* ro ' "$W/uEnv.txt"
check "U-Boot tries USB, then SD, then stock" grep -aqF 'if bootcheck; then if bootusb; then true; elif bootmmc; then true; else run nandboot; fi;' "$W/UBOOT.BIN"

echo "Root filesystem"
mkdir "$W/r"; debugfs -R "rdump / $W/r" "$W/p2" >/dev/null 2>&1
R="$W/r"
sed 's/^/        /' "$R/etc/prado-release"
for f in usr/bin/custom_ui usr/bin/androidauto-sidecar usr/bin/video-decoder usr/bin/bluetooth-chip usr/bin/bt-agent usr/bin/hci-updown usr/sbin/bluetoothd usr/sbin/sshd usr/libexec/sshd-session usr/libexec/sshd-auth usr/bin/ssh-keygen usr/bin/e2fsck etc/rc.d/rcS etc/wifi_ap.sh; do
    if [[ -x "$R/$f" ]]; then ok "$f"; else bad "$f missing or not executable"; fi
done
val="$(sed -n "s/^ssid=//p" "$R/etc/hostapd/hostapd-custom_ui.conf")"
check "Android Auto program uses the access point's name" sh -c 'test -n "$1" && strings -n 4 "$2" | grep -qxF "$1"' _ "$val" "$R/usr/bin/androidauto-sidecar"
check "no Wi-Fi password in the access point's settings" sh -c '! grep -qE "^(wpa_passphrase|wpa_psk)=" "$1"' _ "$R/etc/hostapd/hostapd-custom_ui.conf"
check "Android Auto program makes the Wi-Fi password" sh -c 'strings "$1" | grep -qxF -- "--wifi-password" && ! strings "$1" | grep -qxF 88888888' _ "$R/usr/bin/androidauto-sidecar"
check "wifi_ap.sh parses" sh -n "$R/etc/wifi_ap.sh"
check "Android Auto program uses OpenSSL 3, not 1.1" sh -c 'strings "$1" | grep -q "^OpenSSL 3\." && ! strings "$1" | grep -q "^OpenSSL 1\."' _ "$R/usr/bin/androidauto-sidecar"
check "nothing uses the closed video library, and it isn't here" sh -c '! find "$1/usr" "$1/lib" -name "libmfc*" | grep -q . && ! grep -rlF libmfc.so "$1/usr/bin" "$1/usr/sbin" "$1/usr/lib" "$1/usr/libexec"' _ "$R"
check "no open shell on the serial port" sh -c 'grep -q "respawn:/usr/sbin/serial-shell" "$1/etc/inittab" && [ -x "$1/usr/sbin/serial-shell" ] && ! grep -qE "^[^#]*:-?/bin/(a?sh)" "$1/etc/inittab"' _ "$R"
check "one version of BlueZ" sh -c 'v=$(strings "$1/usr/sbin/bluetoothd" | grep -xE "5\.[0-9]+" | head -1); [ -n "$v" ] && strings "$1/usr/bin/bluetoothctl" | grep -qx "$v" && [ ! -e "$1/usr/bin/bluetoothd" ]' _ "$R"
check "no OpenSSL 1.1 in the image" sh -c '! grep -rlE "OpenSSL 1\.[01]\." "$1/usr" "$1/lib"' _ "$R"
check "rcS parses" sh -n "$R/etc/rc.d/rcS"
check "root has a password" grep -qE '^root:\$6\$' "$R/etc/shadow"
own="$(debugfs -R 'stat /usr/bin/custom_ui' "$W/p2" 2>/dev/null | grep -oE 'User: +[0-9]+ +Group: +[0-9]+' | tr -s ' ')"
if [[ "$own" == "User: 0 Group: 0" ]]; then ok "files are owned by root"; else bad "custom_ui ownership: $own"; fi
ww="$(find "$R" -type f -perm /022 | sed "s|$R||")"
if [[ -z "$ww" ]]; then ok "no group/world-writable files"; else bad "writable by others: $ww"; fi
KVER="$(ls "$R/lib/modules")"
kver_img="$(python3 -I - "$W/zImage" "$W/kernel" <<'P'
import sys,re,zlib,lzma,subprocess
def lzop(b): # ends with an error, because more follows the packed kernel
    return subprocess.run(['lzop','-dc'],input=b,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL).stdout
d=open(sys.argv[1],'rb').read()
for magic,fn in ((b'\x89LZO\0\r\n\x1a\n',lzop),(b'\x1f\x8b\x08',lambda b:zlib.decompressobj(31).decompress(b)),(b'\xfd7zXZ\0',lambda b:lzma.LZMADecompressor().decompress(b)),(b'\x5d\0\0',lambda b:lzma.LZMADecompressor(lzma.FORMAT_ALONE).decompress(b))):
    i=d.find(magic)
    while i>=0:
        try:
            k=fn(d[i:])
            m=re.search(rb'Linux version (\d\S+)',k)
            if m: open(sys.argv[2],'wb').write(k); print(m[1].decode()); sys.exit()
        except Exception: pass
        i=d.find(magic,i+1)
P
)"
if [[ -z "$kver_img" ]]; then echo "  --    the kernel in zImage could not be unpacked (is lzop installed?); the build itself checks modules against System.map"
elif [[ "$kver_img" == "$KVER" ]]; then ok "zImage and modules are both $KVER"
else bad "zImage is $kver_img, modules are $KVER"; fi
if [[ -s "$W/kernel" ]]; then
    check "the kernel has the video decoder's driver" grep -qF hantro-vpu "$W/kernel"
fi
check "modules.dep lists Wi-Fi" grep -q 'rtw88_8821cu.ko' "$R/lib/modules/$KVER/modules.dep"
check "Bluetooth: driver, firmware and one loader" sh -c 'grep -q "hci_uart.ko" "$2" && [ -s "$1/lib/firmware/rtl_bt/rtl8761b_fw.bin" ] && [ -s "$1/lib/firmware/rtl_bt/rtl8761b_config.bin" ] && [ ! -e "$1/usr/bin/rtk_hciattach" ]' _ "$R" "$R/lib/modules/$KVER/modules.dep"
check "Bluetooth firmware is Realtek's 9DC6_D922" sh -c 'echo "4c50dac2714bad1a75944d1b770304fa3fbf84cd898942489c7eb2ef497ad53b  $1" | sha256sum --quiet -c -' _ "$R/lib/firmware/rtl_bt/rtl8761b_fw.bin"
check "the device tree has the Bluetooth chip" grep -aqF "realtek,rtl8761btv-bt" "$W/ark1668_limcet_p305.dtb"
check "Wi-Fi firmware is present" test -s "$R/lib/firmware/rtw88/rtw8821c_fw.bin"

# Every NEEDED library of every ELF file must exist in the image.
missing="$(python3 -I - "$R" <<'P'
import os,struct,sys
root=sys.argv[1]; libs=set(); elfs=[]
for d,_,fs in os.walk(root):
    for f in fs:
        libs.add(f); p=os.path.join(d,f)
        # directfb-*: plugin left over in Buildroot's output, nothing loads it.
        if os.path.islink(p) or '/lib/modules/' in p or '/lib/directfb-' in p: continue
        try: b=open(p,'rb').read()
        except OSError: continue
        if b[:5]==b'\x7fELF\x01': elfs.append((p,b))
for p,b in elfs:
    phoff,=struct.unpack_from('<I',b,28); n,=struct.unpack_from('<H',b,44)
    ph=[struct.unpack_from('<8I',b,phoff+32*i) for i in range(n)]
    dyn=[x for x in ph if x[0]==2]
    if not dyn: continue
    def off(v): return next((v-x[2]+x[1] for x in ph if x[0]==1 and x[2]<=v<x[2]+x[4]),0)
    need=[];st=0;o=dyn[0][1]
    while True:
        t,v=struct.unpack_from('<II',b,o); o+=8
        if t==0: break
        if t==1: need.append(v)
        if t==5: st=off(v)
    for v in need:
        s=b[st+v:b.index(b'\0',st+v)].decode()
        if s not in libs: print(os.path.relpath(p,root),'needs',s)
P
)"
if [[ -z "$missing" ]]; then ok "every ELF file's libraries are present"; else bad "missing libraries:"; sed 's/^/          /' <<<"$missing"; fi

if [[ "$RELEASE" == --release ]]; then
    echo "Release"
    keys="$(cd "$R" && find etc/ssh root -name 'ssh_host_*key*' -o -name authorized_keys 2>/dev/null)"
    if [[ -z "$keys" ]]; then ok "no SSH keys in the image"; else bad "SSH keys in the image: $keys"; fi
    if grep -q '^FIRMWARE_COMMIT=.*-dirty' "$R/etc/prado-release"; then bad "built from uncommitted changes"; else ok "built from a clean commit"; fi
fi
echo; if ((fails)); then echo "$fails check(s) failed"; exit 1; else echo "All checks passed"; fi
