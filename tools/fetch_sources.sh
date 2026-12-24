#!/bin/bash
# tools/fetch_sources.sh: download the source packages that aren't in git.
# Run it with `make setup`. Anything already in place is left alone.
#
# The first five go into linux-arkmicro, where Buildroot expects them
# (buildroot-external/package-overrides.mk). It doesn't patch packages supplied
# this way, so the few changes they need are made here.
# OpenSSL 3.5 is only for the Android Auto program, and stays in this repository's build/.
set -euo pipefail

A="${ARKMICRO_DIR:?run this with: make setup}"
SRC="$A/buildroot-external/local-src"
OWN="$(cd "$(dirname "$0")/.." && pwd)/build"
mkdir -p "$SRC" "$OWN"
WORK="$(mktemp -d "$OWN/fetch.XXXXXX")"
trap 'rm -rf "${WORK:?}"' EXIT

# fetch DEST_DIR NAME SHA256 URL [FUNCTION]: unpack elsewhere, change, then move into place,
# so an interrupted run never leaves half a package behind.
fetch() {
    local dest="$1" name="$2" sha="$3" url="$4" change="${5:-}"
    if [[ -d "$dest/$name" ]]; then echo "$name: found, left as it is"; return; fi
    echo "$name: downloading"
    curl -fsSL --retry 3 -o "$WORK/$name.tar.gz" "$url"
    echo "$sha  $WORK/$name.tar.gz" | sha256sum --quiet -c -
    tar -xzf "$WORK/$name.tar.gz" -C "$WORK"
    if [[ -n "$change" ]]; then "$change" "$WORK/$name"; fi
    mv "$WORK/$name" "$dest/$name"
}

openssl_patches() {
    local p
    for p in "$A"/buildroot/package/libopenssl/*.patch; do patch -s -p1 -d "$1" < "$p"; done
}
# DPP (Wi-Fi Easy Connect) isn't used, and doesn't build with these settings.
hostapd_config() {
    sed -i -e 's/^CONFIG_DPP=y/#CONFIG_DPP=y/' -e 's/^CONFIG_DPP2=y/#CONFIG_DPP2=y/' "$1/hostapd/defconfig"
}
# MACsec isn't used, and the compiler's kernel headers are too old for it.
wpa_config() {
    sed -i -e 's/^CONFIG_DRIVER_MACSEC_LINUX=y/#CONFIG_DRIVER_MACSEC_LINUX=y/' \
           -e 's/^CONFIG_MACSEC=y/#CONFIG_MACSEC=y/' "$1/wpa_supplicant/defconfig"
}

fetch "$SRC" openssl-1.1.1w cf3098950cb4d853ad95c0841f1f9c6d3dc102dccfcacd521d93925208b76ac8 \
    https://www.openssl.org/source/openssl-1.1.1w.tar.gz openssl_patches
fetch "$SRC" dbus-1.12.20 f77620140ecb4cdc67f37fb444f8a6bea70b5b6461f12f1cbe2cec60fa7de5fe \
    https://dbus.freedesktop.org/releases/dbus/dbus-1.12.20.tar.gz
fetch "$SRC" hostapd-2.10 206e7c799b678572c2e3d12030238784bc4a9f82323b0156b4c9466f1498915d \
    https://w1.fi/releases/hostapd-2.10.tar.gz hostapd_config
fetch "$SRC" wpa_supplicant-2.10 20df7ae5154b3830355f8ab4269123a87affdea59fe74fe9292a91d0d7e17b2f \
    https://w1.fi/releases/wpa_supplicant-2.10.tar.gz wpa_config
fetch "$SRC" fakeroot-1.31 63886d41e11c56c7170b9d9331cca086421b350d257338ef14daad98f77e202f \
    https://deb.debian.org/debian/pool/main/f/fakeroot/fakeroot_1.31.orig.tar.gz
fetch "$OWN" openssl-3.5.10 809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03 \
    https://github.com/openssl/openssl/releases/download/openssl-3.5.10/openssl-3.5.10.tar.gz
