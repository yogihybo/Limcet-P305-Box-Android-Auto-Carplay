#!/usr/bin/env bash
# tools/build-bluez.sh: build bluetoothd and bluetoothctl for the box.
# They're static, so they don't depend on the versions of the libraries in the
# image. The results go to image/rootfs/usr/sbin and image/rootfs/usr/bin.
# Needs: gcc-arm-linux-gnueabihf, meson, ninja, pkg-config (or pkgconf), curl.
set -euo pipefail
TOP="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$TOP/build/bluez}"
DL="${DL:-$WORK/dl}"
STAGE="$WORK/stage"
HOST=arm-linux-gnueabihf
JOBS="${JOBS:-$(nproc)}"
mkdir -p "$DL" "$STAGE"

fetch() { # SHA256 URL
	local f="$DL/${2##*/}"
	[ -f "$f" ] || { curl -fL --retry 2 -o "$f.part" "$2" && mv "$f.part" "$f"; }
	echo "$1  $f" | sha256sum -c --quiet -
}
fetch b0dea9df23c863a7a50e825440f3ebffabd65df1497108e5d437747843895a4e https://github.com/libffi/libffi/releases/download/v3.4.6/libffi-3.4.6.tar.gz
fetch e2a53984ff0b07dfdb5ae4486bbb9b21cca8e7df2434096cc9bf1b728c350bcb https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.43/pcre2-10.43.tar.bz2
fetch 4f11c512053d7bab8d9e9b89bde3575add3e4c50a383b42ef6cb837035fc5a7c https://zlib.net/zlib-1.4.tar.xz
fetch 24b8e0672dca120cc32d394bccb85844e732e04fe75d18bb0573b2dbc7548f63 https://download.gnome.org/sources/glib/2.78/glib-2.78.4.tar.xz
fetch 61e7614b602201c28a189dafee78f5bceaee192bbde46a930752ff09cf5542fa https://github.com/libexpat/libexpat/releases/download/R_2_11_0/expat-2.11.0.tar.xz
fetch ba1f21d2bd9d339da2d4aa8780c09df32fea87998b73da24f49ab9df1e36a50f https://dbus.freedesktop.org/releases/dbus/dbus-1.14.10.tar.xz
fetch 6952c39eb5f8b0ee712cc50ab3bcff03be17c410dd97ca640f4849d9a1653ba3 https://mirrors.edge.kernel.org/pub/linux/bluetooth/bluez-5.88.tar.xz
fetch aa057eeeb4a14d470101eff4597d5833dcef5965331be3528c08d99cebaa0d17 https://ftp.gnu.org/gnu/ncurses/ncurses-6.1.tar.gz
fetch e339f51971478d369f8a053a330a190781acb9864cf4c541060f12078948e461 https://ftp.gnu.org/gnu/readline/readline-8.0.tar.gz

export PKG_CONFIG_LIBDIR="$STAGE/usr/lib/pkgconfig" PKG_CONFIG_SYSROOT_DIR="$STAGE" PKG_CONFIG_PATH=
export CPPFLAGS="-I$STAGE/usr/include" LDFLAGS="-L$STAGE/usr/lib -no-pie" CFLAGS="-O2 -fno-pie"

unpack() { cd "$WORK"; [ -d "$1" ] || tar -xf "$DL"/"$1".tar.*; cd "$1"; }
lib() { # NAME CONFIGURE_ARGS...
	[ ! -f "$STAGE/$1.done" ] || return 0
	unpack "$1"; shift
	./configure --host=$HOST --prefix=/usr --disable-shared --enable-static "$@"
	make -j"$JOBS"
	make ${TARGETS:-install} DESTDIR="$STAGE"
	find "$STAGE" -name '*.la' -delete
	touch "$STAGE/$(basename "$PWD").done"
}

lib libffi-3.4.6 --disable-docs
lib pcre2-10.43
lib expat-2.11.0 --without-docbook --without-tests --without-examples
lib dbus-1.14.10 --disable-tests --disable-doxygen-docs --disable-xml-docs --disable-systemd --without-x \
	--with-system-socket=/var/run/dbus/system_bus_socket
TARGETS="install.libs install.includes" lib ncurses-6.1 --without-cxx --without-cxx-binding --without-ada --without-progs --without-tests --without-manpages \
	--without-debug --disable-database --with-fallbacks=linux,vt100,xterm --disable-widec
lib readline-8.0 --with-curses
if [ ! -f "$STAGE/zlib.done" ]; then
	unpack zlib-1.4
	CHOST=$HOST ./configure --prefix=/usr --static
	make -j"$JOBS" libz.a && make install DESTDIR="$STAGE" && touch "$STAGE/zlib.done"
fi
if [ ! -f "$STAGE/glib.done" ]; then
	unpack glib-2.78.4
	cat > "$WORK/cross.ini" <<-CROSS
	[binaries]
	c = '$HOST-gcc'
	cpp = '$HOST-g++'
	ar = '$HOST-ar'
	strip = '$HOST-strip'
	pkgconfig = 'pkg-config'
	[properties]
	sys_root = '$STAGE'
	pkg_config_libdir = '$STAGE/usr/lib/pkgconfig'
	[host_machine]
	system = 'linux'
	cpu_family = 'arm'
	cpu = 'armv7'
	endian = 'little'
	CROSS
	[ -d out ] || env -u CPPFLAGS -u LDFLAGS -u CFLAGS meson setup out --cross-file "$WORK/cross.ini" --prefix=/usr --libdir=lib \
		--default-library=static --wrap-mode=nodownload -Dtests=false -Dman=false -Dgtk_doc=false -Dselinux=disabled \
		-Dlibmount=disabled -Ddtrace=false -Dsystemtap=false -Dxattr=false -Dnls=disabled "-Dc_args=-fno-pie -I$STAGE/usr/include" "-Dc_link_args=-no-pie"
	ninja -C out -j"$JOBS"
	DESTDIR="$STAGE" ninja -C out install
	touch "$STAGE/glib.done"
fi

# A static glibc crashes when it looks up users or host names, or loads plugins.
# The stub answers those calls instead; see tools/nss-stub/README.md.
$HOST-gcc -O2 -c -o "$WORK/nss_stub.o" "$TOP/tools/nss-stub/nss_stub.c"
WRAP=""
for f in $($HOST-nm "$WORK/nss_stub.o" | sed -n 's/.* T __wrap_//p'); do WRAP="$WRAP,--wrap=$f"; done

unpack bluez-5.88
if [ ! -f .patched ]; then
	for p in "$TOP"/tools/bluetoothd-test/patches/bluez-*.patch; do patch -p1 < "$p"; done
	touch .patched
fi
# Settings are read from /usr/etc/bluetooth, and pairings kept in /usr/var/lib/bluetooth.
[ -f Makefile ] || ./configure --host=$HOST --prefix=/usr --sysconfdir=/usr/etc --localstatedir=/usr/var \
	--disable-shared --enable-static --disable-obex --disable-cups --disable-manpages --disable-udev \
	--disable-systemd --disable-datafiles --disable-monitor --disable-tools --disable-mesh --enable-client \
	--with-dbusconfdir=/etc
make src/builtin.h
make -j"$JOBS" src/bluetoothd client/bluetoothctl \
	LDFLAGS="-L$STAGE/usr/lib -all-static -no-pie -Wl$WRAP $WORK/nss_stub.o" LIBS=-lncurses
for f in src/bluetoothd client/bluetoothctl; do
	file "$f" | grep -q 'statically linked' || { echo "$f isn't static" >&2; exit 1; }
done
$HOST-strip -o "$TOP/image/rootfs/usr/sbin/bluetoothd" src/bluetoothd
$HOST-strip -o "$TOP/image/rootfs/usr/bin/bluetoothctl" client/bluetoothctl
echo "Updated bluetoothd and bluetoothctl in image/rootfs"
