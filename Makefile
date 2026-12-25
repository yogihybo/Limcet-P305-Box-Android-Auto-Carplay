# Start here: `make help`
#
# This repository holds the interface, the image contents and the image builder.
# The kernel, U-Boot and base Linux system come from linux-arkmicro, expected
# next to this repository (or set ARKMICRO_DIR). image/linux-arkmicro.rev names
# the commit that belongs with this version.

SHELL := /bin/bash

ARKMICRO_DIR ?= $(abspath $(CURDIR)/../linux-arkmicro)
export ARKMICRO_DIR
ARKMICRO_URL := https://github.com/yogihybo/linux-arkmicro.git
ARKMICRO_REV := $(shell cat image/linux-arkmicro.rev)
JOBS         ?= $(shell nproc)
IMAGE        ?= $(CURDIR)/dist/prado-custom-ui-dev.img

LINUX    := $(ARKMICRO_DIR)/linux
GPU_SRC  := $(ARKMICRO_DIR)/gpu/known-good-pairing-6.2.4.p1.8/nxp-source-6.2.4.p1.8/kernel-module-imx-gpu-viv-src
GPU_WORK := $(CURDIR)/build/galcore
MODULES  := $(ARKMICRO_DIR)/compiled_modules/lib/modules/4.19.192

# The kernel and the root filesystem use different compilers; neither is in git.
TC_DIR        := $(ARKMICRO_DIR)/buildroot-external/toolchain
TC_ROOTFS     := armv7-eabihf--glibc--stable-2020.02-1
TC_KERNEL     := gcc-linaro-7.3.1-2018.05-x86_64_arm-linux-gnueabihf
TC_ROOTFS_URL := https://toolchains.bootlin.com/downloads/releases/toolchains/armv7-eabihf/tarballs/$(TC_ROOTFS).tar.bz2
# Linaro has taken this one down, so it is attached to a linux-arkmicro release.
TC_KERNEL_URL ?= https://github.com/yogihybo/linux-arkmicro/releases/download/toolchain/$(TC_KERNEL).tar.xz
TC_KERNEL_SHA := 7248bf105d0d468887a9b8a7120bb281ac8ad0223d9cb3d00dc7c2d498485d91

.DEFAULT_GOAL := help
.PHONY: help setup doctor base kernel gpu uboot rootfs ui image release verify check clean

help:
	@echo "First time:"
	@echo "  make setup      Fetch linux-arkmicro, submodules, compilers and sources"
	@echo "  make base       Build the kernel, U-Boot and root filesystem (slow)"
	@echo "  make doctor     Check that everything needed is in place"
	@echo
	@echo "Everyday:"
	@echo "  make ui         Compile custom_ui and the Android Auto program"
	@echo "  make image      Compile, then build and check an SD card image"
	@echo "  make check      Check scripts and documentation links (seconds)"
	@echo "  make verify     Check an already built image (IMAGE=path)"
	@echo "  make clean      Delete compiled custom_ui files"
	@echo
	@echo "One part of the base system: make kernel | gpu | uboot | rootfs"
	@echo
	@echo "Release: make release VERSION=1.0.0"

setup:
	git submodule update --init custom_ui/third_party/lvgl custom_ui/third_party/nanopb
	@if [ -d "$(ARKMICRO_DIR)" ]; then echo "linux-arkmicro: found, left as it is"; \
	else git clone $(ARKMICRO_URL) "$(ARKMICRO_DIR)" && git -C "$(ARKMICRO_DIR)" checkout $(ARKMICRO_REV); fi
	@mkdir -p "$(TC_DIR)"
	@set -o pipefail; [ -d "$(TC_DIR)/$(TC_ROOTFS)" ] || curl -fL "$(TC_ROOTFS_URL)" | tar -xj -C "$(TC_DIR)"
	@if [ ! -d "$(TC_DIR)/$(TC_KERNEL)" ]; then \
		mkdir -p build && curl -fL -o build/$(TC_KERNEL).tar.xz "$(TC_KERNEL_URL)" && \
		echo "$(TC_KERNEL_SHA)  build/$(TC_KERNEL).tar.xz" | sha256sum -c - && \
		tar -xJf build/$(TC_KERNEL).tar.xz -C "$(TC_DIR)"; fi
	tools/fetch_sources.sh
	@echo "Next: make doctor"

doctor:
	@ARKMICRO_REV=$(ARKMICRO_REV) TC_ROOTFS=$(TC_ROOTFS) TC_KERNEL=$(TC_KERNEL) tools/doctor.sh

base: kernel uboot rootfs

kernel:
	"$(ARKMICRO_DIR)/build_kernel.sh" -j $(JOBS)
	$(MAKE) gpu

# The GPU driver isn't part of the kernel tree, so it has to be rebuilt with it.
gpu:
	@mkdir -p "$(GPU_WORK)"
	rsync -a --exclude='*.o' --exclude='*.ko' --exclude='.*.cmd' "$(GPU_SRC)/" "$(GPU_WORK)/"
	source "$(ARKMICRO_DIR)/env.source" && $(MAKE) -C "$(LINUX)" M="$(GPU_WORK)" AQROOT="$(GPU_WORK)" \
		CONFIG_MXC_GPU_VIV=m ARCH=arm modules
	install -m 644 "$(GPU_WORK)/galcore.ko" "$(MODULES)/galcore.ko"

uboot:
	"$(ARKMICRO_DIR)/build_uboot.sh" -j $(JOBS)

rootfs:
	cd "$(ARKMICRO_DIR)/buildroot" && { [ -f .config ] || $(MAKE) BR2_EXTERNAL=../buildroot-external ark1668_ft_dyn_defconfig; }
	cd "$(ARKMICRO_DIR)/buildroot" && $(MAKE) BR2_EXTERNAL=../buildroot-external

ui:
	$(MAKE) -j$(JOBS) -C custom_ui ui androidauto-sidecar ladspa-eq

image:
	image/build.sh --image "$(IMAGE)"
	image/verify.sh "$(IMAGE)"

release: check
	@[ -n "$(VERSION)" ] || { echo "Usage: make release VERSION=1.0.0"; exit 1; }
	image/build.sh --release "$(VERSION)"
	image/verify.sh "dist/prado-custom-ui-$(VERSION).img" --release

verify:
	image/verify.sh "$(IMAGE)"

check:
	@git ls-files -z '*.sh' ':!firmware_dumps' ':!firmware_source' | xargs -0 -n1 bash -n && echo "shell scripts: ok"
	@git ls-files -z '*.py' ':!firmware_dumps' ':!firmware_source' | \
		PYTHONPYCACHEPREFIX="$(CURDIR)/build/pycache" xargs -0 python3 -m py_compile && echo "python scripts: ok"
	@python3 tools/check_doc_links.py

clean:
	$(MAKE) -C custom_ui clean
