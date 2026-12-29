#!/bin/bash
# image/build.sh: assemble the custom_ui SD card image. `make image` runs this.
#
# Usage: image/build.sh [options]          (no root needed)
#
#   --release VERSION           Build a distributable image: leaves out
#                               image/rootfs.local/ (your SSH keys) and writes
#                               dist/prado-custom-ui-VERSION.img.xz with a
#                               manifest and SHA256SUMS. Needs a clean git tree.
#                               See docs/guide/RELEASING.md.
#   --image PATH                Output file (default: dist/prado-custom-ui-dev.img)
#   --size MB                   Image size (default: 1024)
#   --skip-build                Use the last custom_ui build instead of compiling
#   --arkmicro-dir DIR          linux-arkmicro checkout (default: $ARKMICRO_DIR,
#                               then ../linux-arkmicro)
#   --buildroot-output-dir DIR  Buildroot output/ (default: in linux-arkmicro)
#   --dyn-overlay DIR           Root filesystem overlay (default: image/rootfs)
#   --dry-run                   Show what would be done
#   --help                      Show this help
#
# What goes into the image:
#   p1 (FAT)   image/boot/, plus U-Boot, kernel and device tree from linux-arkmicro
#   p2 (ext4)  Buildroot's rootfs.tar, then image/rootfs/, custom_ui, the
#              programs in tools/*/, and the kernel modules
#   p3 (ext4)  empty; the box fills /data itself
#
# It only writes files. Copying the image to a card is a separate command,
# printed at the end. Partitions are staged in build/image-staging/ under
# fakeroot, so no root, loop devices or mounts are involved.
#
# Notes for maintainers:
#   - Kernel modules come from linux-arkmicro/kernel/modules, not from
#     rootfs.tar, whose copy is only as new as the last Buildroot run. The build
#     stops if a module needs a symbol this kernel doesn't have.
#   - uboot_stock.bin, uboot_hybrid.bin, zImage_stock and reversingtrack.raw on
#     p1 are used by U-Boot's recovery commands and early reversing camera, so
#     they belong here even though they are stock files.
#   - Nothing here depends on the stock-firmware scripts in stock/.

set -euo pipefail

export PATH="$PATH:/usr/sbin:/sbin"

# ---------------------------------------------------------------------------
# Colours + status helpers -- same palette/convention as
# the old stock card builder's own non-menu output, kept for visual
# consistency (not sourced -- this script has no other dependency on it).
# ---------------------------------------------------------------------------
RED='\033[0;31m'; YELLOW='\033[1;33m'; GREEN='\033[0;32m'
CYAN='\033[0;36m'; BOLD='\033[1m'; DIM='\033[2m'; RESET='\033[0m'
info()    { echo -e "${CYAN}  $*${RESET}"; }
success() { echo -e "${GREEN}  ✔ $*${RESET}"; }
warn()    { echo -e "${YELLOW}  ⚠ $*${RESET}"; }
die()     { echo -e "${RED}ERROR: $*${RESET}" >&2; exit 1; }

STEP_TOTAL=9
STEP_T0=0
begin_step() {
    STEP_T0=$(date +%s)
    echo ""
    echo -e "${CYAN}${BOLD}┌─ [$1/$STEP_TOTAL] $2${RESET}"
}
end_step() {
    local dt=$(( $(date +%s) - STEP_T0 ))
    if [[ "${1:-}" == "skip" ]]; then
        echo -e "${CYAN}└─${RESET} ${DIM}skipped${RESET}"
    else
        echo -e "${CYAN}└─${RESET} ${GREEN}done${RESET} ${DIM}(${dt}s)${RESET}"
    fi
}

SCRIPT_DIR="$(cd "$(dirname "$0")/.." && pwd)"    # repository root

# Ask git before entering fakeroot: there every file appears to have a new
# owner, so git would re-hash the whole tree (gigabytes of firmware_dumps/).
if [[ -z "${FIRMWARE_REV:-}" ]]; then
    FIRMWARE_REV="$(git -C "$SCRIPT_DIR" describe --always --dirty 2>/dev/null || echo unknown)"
    export FIRMWARE_REV
fi

# File ownership inside the image must be root's. fakeroot records that
# without real privileges (running under sudo still works too).
if [[ $EUID -ne 0 && -z "${FAKEROOTKEY:-}" ]]; then
    command -v fakeroot &>/dev/null || die "fakeroot not found, install: sudo apt install fakeroot"
    exec fakeroot -- "$SCRIPT_DIR/image/build.sh" "$@"
fi

DRY_RUN=false
run() { if $DRY_RUN; then echo -e "${DIM}  [dry-run] $*${RESET}"; else "$@"; fi; }

# ---------------------------------------------------------------------------
# Real invoking user's home, even under sudo -- $HOME is /root under sudo,
# not the real user's home. A real bug hit an earlier version of this
# script that silently pointed at a nonexistent /root/Downloads/... path.
# ---------------------------------------------------------------------------
REAL_HOME=""
if [[ -n "${SUDO_USER:-}" ]]; then
    REAL_HOME="$(getent passwd "$SUDO_USER" 2>/dev/null | cut -d: -f6)"
    [[ -z "$REAL_HOME" ]] && REAL_HOME="$(eval echo ~"$SUDO_USER" 2>/dev/null || true)"
fi
[[ -z "$REAL_HOME" ]] && REAL_HOME="$HOME"

ARKMICRO_DIR="${ARKMICRO_DIR:-$SCRIPT_DIR/../linux-arkmicro}"
[[ -d "$ARKMICRO_DIR" ]] && ARKMICRO_DIR="$(cd "$ARKMICRO_DIR" && pwd)"

BUILDROOT_OUTPUT_DIR=""
DYN_OVERLAY_DIR="$SCRIPT_DIR/image/rootfs"
OUTPUT_DIR="$SCRIPT_DIR/image/boot"
IMAGE=""
IMAGE_SIZE_MB=1024
P1_SIZE_MB=64
P2_SIZE_MB=512
SKIP_BUILD=false
RELEASE=""

usage() { sed -n '2,/^# What goes/{/^# What goes/d;s/^# \?//;p}' "$0"; exit 0; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --arkmicro-dir)         ARKMICRO_DIR="$2"; shift 2 ;;
        --buildroot-output-dir) BUILDROOT_OUTPUT_DIR="$2"; shift 2 ;;
        --dyn-overlay)          DYN_OVERLAY_DIR="$2"; shift 2 ;;
        --image)                IMAGE="$2"; shift 2 ;;
        --size)                 IMAGE_SIZE_MB="$2"; shift 2 ;;
        --skip-build)           SKIP_BUILD=true; shift ;;
        --release)              RELEASE="$2"; shift 2 ;;
        --dry-run)              DRY_RUN=true; shift ;;
        --help|-h)              usage ;;
        *)                      die "Unknown option: $1 (see --help)" ;;
    esac
done

[[ -z "$BUILDROOT_OUTPUT_DIR" ]] && BUILDROOT_OUTPUT_DIR="$ARKMICRO_DIR/buildroot/output"
BUILD_WORK_DIR="$SCRIPT_DIR/build"
STAGING="$BUILD_WORK_DIR/image-staging"
DIST_DIR="$SCRIPT_DIR/dist"
LOCAL_OVERLAY_DIR="$SCRIPT_DIR/image/rootfs.local"
if [[ -n "$RELEASE" ]]; then
    [[ "$RELEASE" =~ ^[0-9A-Za-z._-]+$ ]] || die "Bad --release version: $RELEASE"
    $SKIP_BUILD && die "--release always builds from source; drop --skip-build"
    [[ "$FIRMWARE_REV" != *-dirty && "$FIRMWARE_REV" != unknown ]] \
        || die "--release needs a clean git tree (commit or stash your changes first)"
    [[ -z "$IMAGE" ]] && IMAGE="$DIST_DIR/prado-custom-ui-$RELEASE.img"
fi
[[ -z "$IMAGE" ]] && IMAGE="$DIST_DIR/prado-custom-ui-dev.img"

ROOTFS_TAR="$BUILDROOT_OUTPUT_DIR/images/rootfs.tar"
# The linux-arkmicro commit this version was made with.
WANT_REV="$(cat "$SCRIPT_DIR/image/linux-arkmicro.rev")"
KERNEL_REV="$(git -C "$ARKMICRO_DIR" rev-parse HEAD 2>/dev/null || echo unknown)"
if [[ "$KERNEL_REV" != "$WANT_REV" ]]; then
    [[ -n "$RELEASE" ]] && die "linux-arkmicro is at $KERNEL_REV, but image/linux-arkmicro.rev says $WANT_REV"
    warn "linux-arkmicro is at ${KERNEL_REV:0:12}, not the expected ${WANT_REV:0:12}"
fi
# KERNEL_DIR and MODULES_DIR can point to another build of the kernel, for trying one out.
KERNEL_DIR="${KERNEL_DIR:-$ARKMICRO_DIR/kernel/build}"
KERNEL_BIN="$KERNEL_DIR/arch/arm/boot/zImage"
DTB_BIN="$KERNEL_DIR/arch/arm/boot/dts/arkmicro/ark1668_limcet_p305.dtb"
UBOOT_SRC="$ARKMICRO_DIR/u-boot/u-boot.bin"
UBOOT_BIN="$UBOOT_SRC"
CUSTOM_UI_DIR="$SCRIPT_DIR/custom_ui"
MODULES_DIR="${MODULES_DIR:-$ARKMICRO_DIR/kernel/modules/lib/modules}"
SYSTEM_MAP="$KERNEL_DIR/System.map"

# p1 boot-chain files that are genuinely load-bearing regardless of which
# rootfs is on p2 -- confirmed via the real U-Boot source, not stock
# leftovers (see this script's own header comment).
BOOTLOGO_RAW="$OUTPUT_DIR/bootlogo.raw"
ARKDATA_INI="$OUTPUT_DIR/arkdata.ini"
STOCK_UBOOT_BIN="$SCRIPT_DIR/firmware_source/mtd1-mtd2_uboot/uboot.bin"
HYBRID_UBOOT_BIN="$OUTPUT_DIR/uboot_hybrid.bin"
REVERSINGTRACK_RAW="$SCRIPT_DIR/firmware_source/mtd10_reversingtrack/reversingtrack"
ZIMAGE_STOCK="$OUTPUT_DIR/zImage_stock"

# ---------------------------------------------------------------------------
# Requirements
# ---------------------------------------------------------------------------
begin_step 1 "Build Script Requirements"
REQUIREMENTS=(
    "parted|partition the image|parted"
    "mkfs.fat|format p1 as FAT32|dosfstools"
    "mkfs.ext4|create p2/p3 as ext4|e2fsprogs"
    "mcopy|copy files onto p1|mtools"
    "depmod|index and check the kernel modules|kmod"
    "xz|compress a release image|xz-utils"
    "rsync|copy the overlay onto p2|rsync"
    "python3|inject the ARK U-Boot header|python3"
    "tar|extract rootfs.tar onto p2|tar"
)
any_missing=0
for entry in "${REQUIREMENTS[@]}"; do
    IFS='|' read -r tool desc pkg <<< "$entry"
    if command -v "$tool" &>/dev/null; then
        success "$tool  ($desc)"
    else
        warn "$tool  ($desc) — not found, install: sudo apt install $pkg"
        any_missing=1
    fi
done
[[ $any_missing -eq 1 ]] && die "Missing tools — install them and re-run."

[[ -f "$ROOTFS_TAR" ]] || die "rootfs.tar not found: $ROOTFS_TAR\n       Enable BR2_TARGET_ROOTFS_TAR and build ark1668_ft_dyn_defconfig first."
[[ -d "$DYN_OVERLAY_DIR" ]] || die "image/rootfs/ not found: $DYN_OVERLAY_DIR"
[[ -f "$KERNEL_BIN" ]] || die "Kernel not found: $KERNEL_BIN\n       Run: make kernel"
[[ -f "$DTB_BIN" ]] || die "DTB not found: $DTB_BIN"
[[ -d "$MODULES_DIR" && -f "$SYSTEM_MAP" ]] || die "Kernel modules or System.map not found under $ARKMICRO_DIR\n       Run: make kernel"
[[ -f "$UBOOT_SRC" ]] || die "U-Boot not found: $UBOOT_SRC\n       Build linux-arkmicro's u-boot first."
end_step

# ---------------------------------------------------------------------------
# Auto-build custom_ui/androidauto-sidecar
# ---------------------------------------------------------------------------
begin_step 2 "Building custom_ui + androidauto-sidecar"
if $DRY_RUN; then
    echo -e "${DIM}  [dry-run] make -C $CUSTOM_UI_DIR ui androidauto-sidecar${RESET}"
    end_step
else
    if $SKIP_BUILD; then
        warn "--skip-build: using the last build in custom_ui/build"
        [[ -f "$CUSTOM_UI_DIR/build/custom_ui" ]] || die "custom_ui has not been built yet; drop --skip-build"
    else
    # This build alone is ~300+ compile steps -- logged to a file, not the
    # terminal, with a one-line summary on success and the log's own tail
    # printed inline on failure so a real error is never harder to diagnose.
    info "Building from source (glibc 2.30 / Bootlin GCC 8.4.0 toolchain)..."
    BUILD_LOG="$SCRIPT_DIR/build/custom_ui_build.log"
    mkdir -p "$(dirname "$BUILD_LOG")"
    rm -f "$BUILD_LOG"    # may be root-owned, from when this script needed sudo
    echo -e "${DIM}    Full compiler output: $BUILD_LOG${RESET}"
    # HOME="$REAL_HOME": custom_ui/Makefile and its third_party/build_*.sh
    # sub-scripts have their own $(HOME)/build-deps-style defaults; under
    # sudo the ambient $HOME is /root, which silently breaks all of them
    # (a real dbus/dbus.h build failure this exact fix closed earlier).
    # Compile outside fakeroot: it isn't needed here and slows every file access.
    if ! env -u LD_PRELOAD -u FAKEROOTKEY HOME="$REAL_HOME" BUILDROOT_OUTPUT_DIR="$BUILDROOT_OUTPUT_DIR" make -j"$(nproc)" -C "$CUSTOM_UI_DIR" GIT_REV="$FIRMWARE_REV" ui androidauto-sidecar carplay-sidecar ladspa-eq > "$BUILD_LOG" 2>&1; then
        echo -e "${RED}ERROR: custom_ui/androidauto-sidecar build failed -- last 40 lines of $BUILD_LOG:${RESET}" >&2
        tail -n 40 "$BUILD_LOG" >&2
        exit 1
    fi
    success "Build succeeded ($(grep -c -- ' -c -o ' "$BUILD_LOG") compile steps) -- full output in $BUILD_LOG"
    # 2026-08-23: real papercut -- this whole block runs under sudo, so
    # every object/binary make just wrote under custom_ui/build/ ends up
    # root-owned. A normal, non-sudo `make` afterward (e.g. after a
    # quick source edit) then fails with Permission denied on those
    # files. Hand the tree back to the real invoking user once the
    # privileged build step is done.
    if [[ -n "${SUDO_USER:-}" ]]; then
        chown -R "$SUDO_USER":"$SUDO_USER" "$CUSTOM_UI_DIR/build"
    fi
    fi
    # Work on a copy, so a build never changes tracked files.
    mkdir -p "$BUILD_WORK_DIR/overlay"
    rsync -a --delete "$DYN_OVERLAY_DIR/" "$BUILD_WORK_DIR/overlay/"
    DYN_OVERLAY_DIR="$BUILD_WORK_DIR/overlay"
    mkdir -p "$DYN_OVERLAY_DIR/usr/bin"
    info "Adding custom_ui and androidauto-sidecar"
    if [[ -f "$CUSTOM_UI_DIR/micro_aap/build/micro-androidauto-sidecar" ]]; then
        cp -f "$CUSTOM_UI_DIR/micro_aap/build/micro-androidauto-sidecar" "$DYN_OVERLAY_DIR/usr/bin/androidauto-sidecar"
    else
        cp -f "$CUSTOM_UI_DIR/build/androidauto-sidecar" "$DYN_OVERLAY_DIR/usr/bin/androidauto-sidecar"
    fi
    cp -f "$CUSTOM_UI_DIR/build/custom_ui" \
          "$CUSTOM_UI_DIR/build/video-decoder" "$CUSTOM_UI_DIR/build/video-play" \
          "$CUSTOM_UI_DIR/build/hal.conf" "$CUSTOM_UI_DIR/build/default_settings.conf" \
          "$DYN_OVERLAY_DIR/usr/bin/"
    # Experimental: runs only when CarPlay is chosen in Settings. The licences of what it contains go with it.
    install -m 755 "$CUSTOM_UI_DIR/build/carplay-sidecar" "$DYN_OVERLAY_DIR/usr/bin/carplay-sidecar"
    install -D -m 644 "$CUSTOM_UI_DIR/micro_carplay/NOTICE" "$DYN_OVERLAY_DIR/usr/share/licenses/carplay-sidecar/NOTICE"
    install -m 644 "$SCRIPT_DIR/LICENSE" "$DYN_OVERLAY_DIR/usr/share/licenses/carplay-sidecar/GPL-3.0.txt"
    install -m 644 "$SCRIPT_DIR"/build/opus-1.6.1/COPYING "$DYN_OVERLAY_DIR/usr/share/licenses/carplay-sidecar/opus.txt"
    install -m 644 "$SCRIPT_DIR"/build/ffmpeg-8.1.4/COPYING.LGPLv2.1 "$DYN_OVERLAY_DIR/usr/share/licenses/carplay-sidecar/ffmpeg-LGPL-2.1.txt"
    rsync -a "$CUSTOM_UI_DIR/build/alsa/" "$DYN_OVERLAY_DIR/usr/bin/alsa/"
    install -D -m 755 "$CUSTOM_UI_DIR/build/ladspa/carpi_eq.so" "$DYN_OVERLAY_DIR/usr/lib/ladspa/carpi_eq.so"
    chmod +x "$DYN_OVERLAY_DIR/usr/bin/custom_ui" "$DYN_OVERLAY_DIR/usr/bin/androidauto-sidecar" "$DYN_OVERLAY_DIR/usr/bin/video-decoder"
    end_step
fi

# ---------------------------------------------------------------------------
# U-Boot: inject the ARK header if not already present, generate uEnv.txt
# ---------------------------------------------------------------------------
begin_step 3 "Preparing U-Boot"
mkdir -p "$OUTPUT_DIR" "$BUILD_WORK_DIR" "$(dirname "$IMAGE")"
ark_header_present() {
    python3 -c "
import struct, sys
with open('$1', 'rb') as f:
    data = f.read(0x40)
sys.exit(0 if len(data) >= 0x40 and struct.unpack_from('<I', data, 0x3c)[0] == 0x12345678 else 1)
" 2>/dev/null
}
if ark_header_present "$UBOOT_BIN"; then
    info "ARK header already present in $UBOOT_BIN — using as-is"
else
    info "No ARK header found — injecting via inject_ark_header.py..."
    run python3 "$SCRIPT_DIR/build_tools/inject_ark_header.py" "$UBOOT_BIN" "$BUILD_WORK_DIR/UBOOT.BIN"
    UBOOT_BIN="$BUILD_WORK_DIR/UBOOT.BIN"
fi
UENV_OUT="$BUILD_WORK_DIR/uEnv.txt"
if $DRY_RUN; then
    echo -e "${DIM}  [dry-run] write $UENV_OUT${RESET}"
else
    # 2026-09-06: root flipped rw -> ro -- USB/SD flash controllers can
    # corrupt an in-flight write on an ignition-off power cut (simpler
    # wear-leveling/write-buffering than onboard eMMC/NAND); a
    # read-only root is immune to that class of corruption by
    # construction, since the kernel will never issue a single write to
    # p2. Only safe now because rcS's own two rootfs writes (ssh host
    # key chmod, root's shadow password) were moved to build time --
    # see this script's own shadow-sed step below and its commit
    # message (e2aeaaf) for the full rootfs-write sweep confirming
    # these were the only two. p3 (/data, userdata) is unaffected --
    # still mounted rw at runtime by rcS, that's the one partition
    # that's actually supposed to take writes.
    #
    # No uenvcmd: U-Boot's built-in order runs instead. Behind `bootcheck`
    # that is bootusb, then bootmmc, then nandboot (stock). Too many
    # unconfirmed starts go straight to nandboot; rcS clears the counter once
    # the system is up. bootusb/bootmmc build bootargs as "root=<device>
    # ${bootargs_common}", so the read-only root is set here for both.
    # To skip USB, add this line to uEnv.txt on the card:
    #   uenvcmd=bootcheck && bootmmc
    cp "$SCRIPT_DIR/image/boot/uEnv.txt" "$UENV_OUT"
fi
success "U-Boot: $UBOOT_BIN, uEnv.txt: $UENV_OUT"
end_step

# ---------------------------------------------------------------------------
# Staging directories (one per partition)
# ---------------------------------------------------------------------------
begin_step 4 "Preparing staging directories"
MNT1="$STAGING/p1"; MNT2="$STAGING/p2"
run rm -rf "$STAGING"
run mkdir -p "$MNT1" "$MNT2"
success "$STAGING"
end_step

# ---------------------------------------------------------------------------
# Populate p1 (boot FAT)
# ---------------------------------------------------------------------------
begin_step 5 "Populating p1 (boot FAT)"
run cp "$UBOOT_BIN" "$MNT1/UBOOT.BIN"
run cp "$KERNEL_BIN" "$MNT1/zImage"
run cp "$DTB_BIN" "$MNT1/ark1668_limcet_p305.dtb"
run cp "$UENV_OUT" "$MNT1/uEnv.txt"
label="UBOOT.BIN + zImage + DTB + uEnv.txt"
for f in bootlogo.raw bootlogo_usb.raw bootlogo_nand.raw bootlogo_sd.raw; do
    [[ -f "$OUTPUT_DIR/$f" ]] && { run cp "$OUTPUT_DIR/$f" "$MNT1/$f"; label="$label + $f"; }
done
[[ -f "$ARKDATA_INI" ]] && { run cp "$ARKDATA_INI" "$MNT1/arkdata.ini"; label="$label + arkdata.ini"; }
# Real, load-bearing boot-chain files, not stock leftovers (see header).
[[ -f "$STOCK_UBOOT_BIN" ]] && { run cp "$STOCK_UBOOT_BIN" "$MNT1/uboot_stock.bin"; label="$label + uboot_stock.bin"; }
[[ -f "$HYBRID_UBOOT_BIN" ]] && { run cp "$HYBRID_UBOOT_BIN" "$MNT1/uboot_hybrid.bin"; label="$label + uboot_hybrid.bin"; }
[[ -f "$REVERSINGTRACK_RAW" ]] && { run cp "$REVERSINGTRACK_RAW" "$MNT1/reversingtrack.raw"; label="$label + reversingtrack.raw"; }
[[ -f "$ZIMAGE_STOCK" ]] && { run cp "$ZIMAGE_STOCK" "$MNT1/zImage_stock"; label="$label + zImage_stock"; }
success "$label written to p1"
end_step

# ---------------------------------------------------------------------------
# Populate p2 (rootfs) — tar extract (real permissions/ownership/symlinks,
# no repair step needed) + our own overlay on top + diagnostic tools.
# ---------------------------------------------------------------------------
begin_step 6 "Populating p2 (rootfs)"
if $DRY_RUN; then
    echo -e "${DIM}  [dry-run] tar -xf $ROOTFS_TAR -C $MNT2${RESET}"
    echo -e "${DIM}  [dry-run] rsync -a $DYN_OVERLAY_DIR/ $MNT2/${RESET}"
else
    tar -xf "$ROOTFS_TAR" -C "$MNT2"
    # Closed vendor libraries for video and graphics, and what needs them. Nothing of ours does.
    rm -f "$MNT2"/usr/lib/libmfc.so "$MNT2"/usr/bin/ark1668ft "$MNT2"/usr/lib/libGAL*.so \
          "$MNT2"/usr/lib/directfb-*/gfxdrivers/libdirectfb_gal.so "$MNT2"/etc/gal_config
    # The old Bluetooth loader: the kernel's driver does its work now.
    rm -rf "$MNT2"/usr/bin/rtk_hciattach "$MNT2"/lib/firmware/rtlbt
    success "rootfs.tar extracted (real symlinks/permissions/ownership/kernel modules, no repair step needed)"
    rsync -a "$DYN_OVERLAY_DIR/" "$MNT2/"
    success "image/rootfs/ applied on top"
    # Your own keys and tweaks, never committed and never in a release. A
    # device without host keys here generates its own (see rcS).
    if [[ -z "$RELEASE" && -d "$LOCAL_OVERLAY_DIR" ]]; then
        rsync -a "$LOCAL_OVERLAY_DIR/" "$MNT2/"
        success "image/rootfs.local/ applied on top"
    fi
    chown -R 0:0 "$MNT2/root"
    # 2026-08-23: CRITICAL, hardware-confirmed real bug -- the reasoning
    # for dropping apply_rootfs_perms.sh (tar -x as real root faithfully
    # restores archive permissions now that fakeroot is fixed) only ever
    # covered the tar-extraction step above. This rsync is a SEPARATE
    # copy from a live source directory, not a tar archive -- it just
    # faithfully carries whatever mode bits are actually on disk in
    # image/rootfs/, which reflects the git index's own recorded
    # mode. Real root cause found and fixed at the source (etc/rc.d/rcS
    # and etc/wifi_ap.sh were genuinely 644 in the git index -- not a
    # vboxsf/mount illusion this time, confirmed on this real local-disk
    # checkout with core.fileMode=true, so a normal checkout faithfully
    # reproduced the wrong bit on real disk too), but this exact bug
    # class has recurred enough times this session that a cheap,
    # explicit defensive pass here is worth keeping regardless of
    # whether the git index is currently correct.
    chmod +x "$MNT2/etc/rc.d/rcS" 2>/dev/null || true
    find "$MNT2/etc" -maxdepth 1 -name "*.sh" -exec chmod +x {} + 2>/dev/null || true
    find "$MNT2/usr/bin" "$MNT2/usr/sbin" -maxdepth 1 -type f -exec chmod +x {} + 2>/dev/null || true

    # 2026-09-06: real known password ("root"), not an empty field --
    # moved here from rcS's own runtime sed (which ran this same
    # substitution on every single boot, silently overwriting whatever
    # this line set once the rootfs went read-only). This is now the
    # ONLY place root's password is ever set. Buildroot's real generated
    # shadow locks root entirely ('*', confirmed by inspection -- not a
    # password we don't know, a deliberately unmatchable hash), and
    # image/rootfs intentionally does NOT ship its own
    # etc/shadow to override this: a full replacement file would also
    # overwrite every other real account Buildroot creates (dbus, etc.)
    # since rsync -a replaces same-path files wholesale, not merges them.
    # sed patches just root's own line instead -- every other account is
    # untouched. sshd itself still isn't started unconditionally (gated
    # by the "SSH Access" toggle in custom_ui's Settings screen) -- the
    # real access control is that toggle staying off by default, not
    # this password.
    sed -i 's#^root:[^:]*:#root:$6$Wa96I06HIlwYtwoq$oZXcAx5.AfKc9n0OkQc7lbkPE.QajfksFmZ6fdv2/lGXtYgucwAiSz2HovE9CO1CLFxU4TPOlkzKv9UwZvo6K0:#' "$MNT2/etc/shadow"
    success "root's shadow password set to a known value (root) -- see comment above"
fi
# Diagnostic tools (tools/*/) -- genuine, generic, confirmed reusable by
# the pipeline audit: copy every compiled binary/script/data file from
# each tools/*/ directory into /usr/bin.
TOOLS_DIR="$SCRIPT_DIR/tools"
if [[ -d "$TOOLS_DIR" ]]; then
    if $DRY_RUN; then
        echo -e "${DIM}  [dry-run] copy tools/*/<binaries/scripts/data> -> $MNT2/usr/bin/${RESET}"
    else
        mkdir -p "$MNT2/usr/bin"
        tcount=0
        for d in "$TOOLS_DIR"/*/; do
            [[ -d "$d" ]] || continue
            # Host-side only, nothing in them runs on the device.
            case "$(basename "$d")" in
                __pycache__|rtk-hciattach-test|mcu_builder|can-sniffer|stm32f1-firmware-extractor|ui-screenshot) continue ;;
            esac
            for f in "$d"*; do
                [[ -f "$f" ]] || continue
                base="$(basename "$f")"
                case "$base" in
                    *.py|*.c|*.h|*.inc|*.md|*.cmd|*.o|*.orig|*.dyn|Makefile|build_*.sh) continue ;;
                    *-debug) continue ;;
                esac
                cp -f "$f" "$MNT2/usr/bin/$base"
                chmod +x "$MNT2/usr/bin/$base" 2>/dev/null || true
                tcount=$((tcount + 1))
            done
        done
        success "Installed $tcount diagnostic tool file(s) from tools/ into /usr/bin"
    fi
fi
if ! $DRY_RUN; then
    # sshd refuses to start with over-permissive host keys.
    if [[ -f "$MNT2/etc/ssh/ssh_host_rsa_key" ]]; then
        chmod 600 "$MNT2"/etc/ssh/ssh_host_*_key
        chmod 644 "$MNT2"/etc/ssh/ssh_host_*_key.pub "$MNT2/etc/ssh/sshd_config"
    fi
    # The working tree's own mode bits come along with rsync/cp.
    find "$MNT2" -type f -perm /022 -exec chmod go-w {} +
    {
        echo "VERSION=${RELEASE:-dev}"
        echo "FIRMWARE_COMMIT=$FIRMWARE_REV"
        echo "KERNEL_VERSION=$(strings "$KERNEL_DIR/vmlinux" | sed -n 's/^Linux version \([0-9][^ ]*\).*/\1/p' | head -n 1)"
        # Another kernel (KERNEL_DIR) carries its commit in its version.
        [[ "$KERNEL_DIR" != "$ARKMICRO_DIR/kernel/build" ]] ||
            echo "KERNEL_COMMIT=$(git -C "$ARKMICRO_DIR" rev-parse --short=12 HEAD 2>/dev/null || echo unknown)"
    } > "$MNT2/etc/prado-release"
fi
end_step

# ---------------------------------------------------------------------------
# Kernel modules: always the set built together with this zImage (see the
# header comment), checked against its System.map.
# ---------------------------------------------------------------------------
begin_step 7 "Installing matching kernel modules"
if $DRY_RUN; then
    echo -e "${DIM}  [dry-run] $MODULES_DIR -> $MNT2/lib/modules + depmod${RESET}"
else
    KVER="$(ls "$MODULES_DIR")"
    [[ -n "$KVER" && "$KVER" != *$'\n'* ]] || die "Expected exactly one kernel version in $MODULES_DIR, found: $KVER"
    rm -rf "$MNT2/lib/modules"
    mkdir -p "$MNT2/lib/modules/$KVER"
    rsync -a --exclude=/build --exclude=/source "$MODULES_DIR/$KVER/" "$MNT2/lib/modules/$KVER/"
    cp "$KERNEL_DIR/modules.order" "$KERNEL_DIR/modules.builtin" "$MNT2/lib/modules/$KVER/"
    chown -R 0:0 "$MNT2/lib/modules"
    unresolved="$(depmod -b "$MNT2" -e -F "$SYSTEM_MAP" "$KVER" 2>&1 | grep -i 'needs unknown symbol' || true)"
    if [[ -n "$unresolved" ]]; then
        echo "$unresolved" | head -20 >&2
        die "Kernel modules don't match this zImage. Run: make kernel"
    fi
    [[ -f "$MNT2/lib/modules/$KVER/modules.dep" ]] || die "depmod produced no modules.dep"
    success "$(find "$MNT2/lib/modules/$KVER" -name '*.ko' | wc -l) modules for $KVER, every symbol resolved"
fi
end_step

# ---------------------------------------------------------------------------
# Filesystem images + partition table. p3 (userdata) is a valid, empty ext4:
# custom_ui/androidauto-sidecar populate /data themselves on first boot.
#
# The ~1MiB gap before p1, where U-Boot's own environment lives
# (CONFIG_ENV_IS_IN_MMC), is always zero because the image is created from
# scratch -- a stale env can't carry over from an earlier build.
# ---------------------------------------------------------------------------
begin_step 8 "Creating image (${IMAGE_SIZE_MB} MB)"
P2_START=$((P1_SIZE_MB + 1))
P3_START=$((P1_SIZE_MB + P2_SIZE_MB + 1))
# 3.4-era kernel/U-Boot ext4 drivers predate the 64bit/metadata_csum
# features modern e2fsprogs enables by default -- strip them so both can
# mount p2/p3.
EXT4_COMPAT="^64bit,^metadata_csum"
P1_IMG="$STAGING/p1.img"; P2_IMG="$STAGING/p2.img"; P3_IMG="$STAGING/p3.img"
run rm -f "$IMAGE"
run truncate -s "${IMAGE_SIZE_MB}M" "$IMAGE"
run parted -s "$IMAGE" mklabel msdos
run parted -s "$IMAGE" mkpart primary fat32 1MiB "${P1_SIZE_MB}MiB"
run parted -s "$IMAGE" mkpart primary ext4 "${P2_START}MiB" "$((P1_SIZE_MB + P2_SIZE_MB))MiB"
run parted -s "$IMAGE" mkpart primary ext4 "${P3_START}MiB" "100%"
run parted -s "$IMAGE" set 1 boot on
run truncate -s "$((P1_SIZE_MB - 1))M" "$P1_IMG"
run truncate -s "$((P2_SIZE_MB - 1))M" "$P2_IMG"
run truncate -s "$((IMAGE_SIZE_MB - P3_START))M" "$P3_IMG"
# -h/-g: same "hidden sectors" and geometry a loop-device mkfs.fat records.
run mkfs.fat -F32 -n BOOT -h 2048 -g 64/63 "$P1_IMG"
if $DRY_RUN; then
    echo -e "${DIM}  [dry-run] mcopy $MNT1/* -> p1${RESET}"
else
    # UBOOT.BIN goes first: the factory loader looks at the first two entries of the root folder only (the first is
    # the volume name). Anywhere else, it starts the stock firmware.
    MTOOLS_SKIP_CHECK=1 mcopy -i "$P1_IMG" -m "$MNT1/UBOOT.BIN" ::
    find "$MNT1" -mindepth 1 -maxdepth 1 ! -name UBOOT.BIN -print0 | sort -z | MTOOLS_SKIP_CHECK=1 xargs -0 sh -c 'mcopy -i "$0" -m "$@" ::' "$P1_IMG"
fi
run mkfs.ext4 -q -O "$EXT4_COMPAT" -L rootfs -d "$MNT2" -F "$P2_IMG"
run mkfs.ext4 -q -O "$EXT4_COMPAT" -L userdata -F "$P3_IMG"
run e2fsck -fn "$P2_IMG"
run dd if="$P1_IMG" of="$IMAGE" bs=1M seek=1 conv=notrunc,sparse status=none
run dd if="$P2_IMG" of="$IMAGE" bs=1M seek="$P2_START" conv=notrunc,sparse status=none
run dd if="$P3_IMG" of="$IMAGE" bs=1M seek="$P3_START" conv=notrunc,sparse status=none
success "p1 (BOOT), p2 (ROOTFS), p3 (USERDATA) written"
end_step

# ---------------------------------------------------------------------------
# Release packaging
# ---------------------------------------------------------------------------
begin_step 9 "Packaging release"
if [[ -z "$RELEASE" ]]; then
    end_step skip
elif $DRY_RUN; then
    echo -e "${DIM}  [dry-run] xz + manifest + SHA256SUMS -> $DIST_DIR${RESET}"
    end_step
else
    for f in root/.ssh etc/ssh/ssh_host_rsa_key etc/ssh/ssh_host_dsa_key; do
        [[ -e "$MNT2/$f" ]] && die "Refusing to package: personal key material in image: /$f"
    done
    name="prado-custom-ui-$RELEASE"
    {
        cat "$MNT2/etc/prado-release"
        echo "KERNEL=$(strings "$KERNEL_DIR/vmlinux" | grep -m1 '^Linux version [0-9]')"
        echo "UBOOT=$(strings "$UBOOT_BIN" | grep -m1 '^U-Boot 2018')"
        echo
        echo "sha256 of the main components:"
        (cd "$MNT1" && sha256sum zImage ark1668_limcet_p305.dtb UBOOT.BIN)
        (cd "$MNT2" && sha256sum usr/bin/custom_ui usr/bin/androidauto-sidecar usr/bin/carplay-sidecar usr/bin/video-decoder)
    } > "$DIST_DIR/$name.manifest.txt"
    rm -f "$IMAGE.xz"
    xz -T0 -6 -k "$IMAGE"
    (cd "$DIST_DIR" && sha256sum "$name.img.xz" "$name.manifest.txt" > "$name.SHA256SUMS")
    success "$DIST_DIR/$name.img.xz ($(du -h "$IMAGE.xz" | cut -f1))"
    end_step
fi

echo ""
echo -e "${GREEN}${BOLD}====== BUILD COMPLETE ======${RESET}"
echo ""
if ! $DRY_RUN; then
    sz=$(du -sh "$IMAGE" | cut -f1)
    success "$IMAGE  ($sz)"
fi
echo ""
echo -e "${BOLD}  Write the image to an SD card (find it with lsblk):${RESET}"
echo -e "${DIM}    sudo dd if=\"$IMAGE\" of=/dev/sdX bs=4M status=progress && sync${RESET}"
echo ""
echo -e "${BOLD}  Boot sequence:${RESET}"
echo "    Stepldr  → loads UBOOT.BIN from BOOT partition"
echo "    U-Boot   → runs UBOOT and displays loading screens"
echo "    U-Boot   → bootcheck, then kernel + rootfs from USB if there is a stick, else SD"
echo "    U-Boot   → falls back to stock on NAND after 3 unconfirmed boots"
echo "    Kernel   → mounts p2 ext4 as the root filesystem"
echo "    rcS      → mounts p3 ext4 as /data"
echo "    (boothybrid/bootstock/bootmmc remain available as manual U-Boot-prompt"
echo "    commands for onboard-NAND recovery -- see uboot_hybrid.bin/uboot_stock.bin)"
