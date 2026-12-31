# Copyright (c) 1986 Regents of the University of California.
# All rights reserved.  The Berkeley software License Agreement
# specifies the terms and conditions for redistribution.
#
# This makefile is designed to be run as:
#	make
#
# The `make' will compile everything, including a kernel, utilities
# and a root filesystem image.

# Filesystem and swap sizes.
FS_MBYTES       = 100
U_MBYTES        = 100
SWAP_MBYTES     = 2

# Set this to the device name for your SD card.  With this
# enabled you can use "make installfs" to copy the sdcard.img
# to the SD card.

#SDCARD          = /dev/sdb

#
# C library options: passed to libc makefile.
# See src/libc/Makefile for explanation.
#
DEFS		=

FSUTIL		= tools/fsutil/fsutil

-include Makefile.user

TOPSRC       = $(shell pwd)
CONFIG       = $(TOPSRC)/tools/kconfig/kconfig

all: tools
		$(MAKE) kernel
		$(MAKE) -C src
		$(MAKE) -C src install
		$(MAKE) fs

.PHONY: check

# Validate the m68k toolchain and QEMU with the freestanding smoke tests (see docs/porting).
# `make check V=1` also prints each test's console output.
check:
		sh docs/porting/smoke/run.sh $(if $(V),-v)

.PHONY: kernel
kernel: $(CONFIG) tools
		$(MAKE) -C sys/m68k/virt-nommu all

.PHONY: tools

tools:
		$(MAKE) -C tools

fs:             sdcard.img

.PHONY:         sdcard.img
sdcard.img:	$(FSUTIL) rootfs.manifest userfs.manifest
		rm -f $@
		$(FSUTIL) --repartition=fs=$(FS_MBYTES)M:swap=$(SWAP_MBYTES)M:fs=$(U_MBYTES)M $@
		$(FSUTIL) --new --partition=1 --manifest=rootfs.manifest $@ .
# In case you need a separate /u partition,
# uncomment the following line.
#		$(FSUTIL) --new --partition=3 --manifest=userfs.manifest $@ u

# The Amiga 3000 (D78).  No-MMU userland is linked at the board's user
# window, so the A3000 gets its own userland build, in a board tree under
# build/a3000 (tools/boardtree.sh), and its own disk image, disk.img,
# partitioned as sdcard.img with the whole tree on its root (D85), for a
# SCSI disk.  The image is extended to its last partition: fsutil writes
# only up to the root's end, and the PMMU kernel swaps on partition 2
# (D103), A3000_SWAP_MBYTES: room for a few full-size PMMU processes,
# whose window is 8 MB (D107).  The boot images are sys/m68k/a3000-nommu/kernel.img and, with
# the 68030 PMMU, sys/m68k/a3000-030/kernel.img (D102).
A3000_TREE      = build/a3000
A3000_FS_KBYTES = 8192
A3000_SWAP_MBYTES = 32

.PHONY: a3000 a3000-userland a3000-mdroot
a3000: a3000-userland
		rm -f $(A3000_TREE)/disk.img
		$(FSUTIL) --repartition=fs=$(FS_MBYTES)M:swap=$(A3000_SWAP_MBYTES)M:fs=$(U_MBYTES)M $(A3000_TREE)/disk.img
		$(FSUTIL) --new --partition=1 --manifest=rootfs.manifest $(A3000_TREE)/disk.img $(A3000_TREE)
		dd if=/dev/zero of=$(A3000_TREE)/disk.img bs=512 count=0 \
		    seek=$$((2 + ($(FS_MBYTES) + $(A3000_SWAP_MBYTES) + $(U_MBYTES)) * 2048)) 2>/dev/null
		$(MAKE) -C sys/m68k/a3000-nommu
		$(MAKE) -C sys/m68k/a3000-030

a3000-userland: tools
		sh tools/boardtree.sh a3000 $(A3000_TREE)
		$(MAKE) -C $(A3000_TREE)/src
		$(MAKE) -C $(A3000_TREE)/src install

# A smaller root image without the manual pages, games and headers
# (sys/m68k/a3000/rootfs.exclude), for a kernel that carries it as md1
# (options "MD_ROOT" and device md1 in its Config, D78).
a3000-mdroot: a3000-userland
		rm -f $(A3000_TREE)/root.img
		$(FSUTIL) --new --size=$(A3000_FS_KBYTES) --manifest=$(A3000_TREE)/rootfs.manifest $(A3000_TREE)/root.img $(A3000_TREE)

$(FSUTIL):
		cd tools/fsutil; $(MAKE)

$(CONFIG):
		$(MAKE) -C tools/kconfig

clean:
		rm -f *~
		for dir in tools src sys/m68k/virt-nommu sys/m68k/virt-pmmu sys/m68k/a3000-nommu sys/m68k/a3000-030; do $(MAKE) -C $$dir -k clean; done

cleanall:       clean
		rm -rf build
		rm -f bin/* sbin/* libexec/*
		rm -f games/[a-k]* games/[m-z]* share/man/cat*/*
		rm -f games/lib/adventure.dat games/lib/cfscores
		rm -f share/re.help share/emg.keys share/misc/more.help
		rm -f etc/termcap etc/remote etc/phones
		rm -f tools/configsys/.depend
		rm -f var/log/aculog sdcard.img
		rm -rf var/lock share/unixbench

installfs:
ifdef SDCARD
		@[ -f sdcard.img ] || $(MAKE) sdcard.img
		sudo dd bs=32k if=sdcard.img of=$(SDCARD)
else
		@echo "Error: No SDCARD defined."
endif
