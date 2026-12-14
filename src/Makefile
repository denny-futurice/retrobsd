#
# Copyright (c) 1980 Regents of the University of California.
# All rights reserved.  The Berkeley software License Agreement
# specifies the terms and conditions for redistribution.
#
TOPSRC		= $(shell cd ..; pwd)
include $(TOPSRC)/target.mk

# Programs that live in subdirectories, and have makefiles of their own.
#
LIBS		= startup-$(MACHINE) libc libm libutil libtermlib libcurses \
                  libvmf libreadline
SUBDIR		= share cmd games man

all:		$(LIBS) $(SUBDIR)

$(LIBS):	FRC | elf32-m68k.lds
	$(MAKE) -C $@

$(SUBDIR):	FRC | $(LIBS)
		$(MAKE) -C $@

FRC:

# The linker script with the board's memory map (D73, D78).  -undef keeps
# cpp from expanding "m68k".
elf32-m68k.lds:	elf32-m68k.ld $(TOPSRC)/include/machine/machparam.h $(wildcard $(TOPSRC)/board.mk)
		$(CPP) -P -undef -nostdinc -I$(TOPSRC)/include $(BOARD_DEFS) $< -o $@

install:        elf32-m68k.lds
		$(INSTALL) libtermlib/termcap/termcap.small $(DESTDIR)/etc/termcap
		$(MAKE) -C libvmf DESTDIR=$(DESTDIR) install
		-for i in $(SUBDIR); do \
			$(MAKE) -C $$i DESTDIR=$(DESTDIR) all && \
			$(MAKE) -C $$i DESTDIR=$(DESTDIR) install; done
#		cp -p elf32-m68k.ld $(DESTDIR)/lib/elf32-m68k.ld

clean:
		rm -f a.out core *.s *.o *.a *~ elf32-m68k.lds
		-for i in $(SUBDIR); do $(MAKE) -C $$i clean; done
		-for i in $(LIBS); do $(MAKE) -C $$i clean; done