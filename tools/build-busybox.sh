#!/usr/bin/env bash
# tools/build-busybox.sh OUTPUT: build the box's BusyBox (basic commands, init).
# In the image it comes from linux-arkmicro:
#   buildroot-external/board/arkmicro/ark1668-ft-dyn/busybox_overlay/bin/busybox
# It has to be static: a dynamic one once stopped the box from starting.
# Needs: gcc-arm-linux-gnueabihf, curl.
set -euo pipefail
OUT="$(realpath "${1:?usage: $0 OUTPUT}")"
TOP="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$TOP/build/busybox}"
VERSION=1.38.0
SHA256=34f9ea6ff8636f2c9241153b9114eefa9e65674a45318ae1ef95bb5f31c53bb2
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-

mkdir -p "$WORK"
cd "$WORK"
TAR="busybox-$VERSION.tar.bz2"
[ -f "$TAR" ] || curl -fL --retry 2 -o "$TAR" "https://busybox.net/downloads/$TAR"
echo "$SHA256  $TAR" | sha256sum -c --quiet -
[ -d "busybox-$VERSION" ] || tar -xf "$TAR"

# A static glibc crashes when it looks up host names or loads plugins. Send
# those calls to a stub that answers "not found"; see tools/nss-stub/README.md.
${CROSS_COMPILE}gcc -O2 -c -o nss_stub.o "$TOP/tools/nss-stub/nss_stub_busybox.c"
WRAP="-Wl"
for f in getaddrinfo freeaddrinfo gai_strerror gethostbyname gethostbyname2 gethostbyaddr \
	getservbyname getservbyport dlopen dlerror dlsym dlclose; do WRAP="$WRAP,--wrap=$f"; done

cd "busybox-$VERSION"
make defconfig >/dev/null 2>&1
sed -i "s|# CONFIG_STATIC is not set|CONFIG_STATIC=y|
	s|^CONFIG_EXTRA_LDFLAGS=.*|CONFIG_EXTRA_LDFLAGS=\"$WRAP,$WORK/nss_stub.o\"|" .config
make oldconfig </dev/null >/dev/null 2>&1 || true
for o in STATIC FEATURE_MDEV_DAEMON UDHCPD; do
	grep -q "^CONFIG_$o=y" .config || { echo "CONFIG_$o isn't on" >&2; exit 1; }
done
make -j"${JOBS:-$(nproc)}"
file busybox | grep -q 'statically linked' || { echo "busybox isn't static" >&2; exit 1; }
install -m 755 busybox "$OUT"
echo "Wrote $OUT"
