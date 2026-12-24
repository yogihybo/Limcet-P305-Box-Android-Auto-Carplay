#!/bin/bash
# tools/fetch_sources.sh: download the source packages that aren't in git.
# Run it with `make setup`. Anything already in place is left alone.
#
# D-Bus and fakeroot go into linux-arkmicro, where Buildroot expects them
# (buildroot-external/package-overrides.mk). It doesn't patch packages supplied
# this way.
# OpenSSL is only for the Android Auto program, and stays in this repository's build/.
set -euo pipefail

A="${ARKMICRO_DIR:?run this with: make setup}"
SRC="$A/buildroot-external/local-src"
OWN="$(cd "$(dirname "$0")/.." && pwd)/build"
mkdir -p "$SRC" "$OWN"
WORK="$(mktemp -d "$OWN/fetch.XXXXXX")"
trap 'rm -rf "${WORK:?}"' EXIT

# fetch DEST_DIR NAME SHA256 URL: unpack elsewhere, then move into place,
# so an interrupted run never leaves half a package behind.
fetch() {
    local dest="$1" name="$2" sha="$3" url="$4"
    if [[ -d "$dest/$name" ]]; then echo "$name: found, left as it is"; return; fi
    echo "$name: downloading"
    curl -fsSL --retry 3 -o "$WORK/$name.tar.gz" "$url"
    echo "$sha  $WORK/$name.tar.gz" | sha256sum --quiet -c -
    tar -xzf "$WORK/$name.tar.gz" -C "$WORK"
    mv "$WORK/$name" "$dest/$name"
}

fetch "$SRC" dbus-1.12.20 f77620140ecb4cdc67f37fb444f8a6bea70b5b6461f12f1cbe2cec60fa7de5fe \
    https://dbus.freedesktop.org/releases/dbus/dbus-1.12.20.tar.gz
fetch "$SRC" fakeroot-1.31 63886d41e11c56c7170b9d9331cca086421b350d257338ef14daad98f77e202f \
    https://deb.debian.org/debian/pool/main/f/fakeroot/fakeroot_1.31.orig.tar.gz
fetch "$OWN" openssl-3.5.10 809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03 \
    https://github.com/openssl/openssl/releases/download/openssl-3.5.10/openssl-3.5.10.tar.gz
