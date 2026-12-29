#
# The screen console's keymaps (D95): each sys/m68k/cons/kmap_xx.c,
# compiled on the host with mkkmap.c, becomes xx.kmap for loadkmap.
#
TOPSRC		= $(shell cd ../../..; pwd)
include $(TOPSRC)/target.mk

HOSTCC		= cc
KMAPSRC		= $(TOPSRC)/sys/m68k/cons
HOSTFLAGS	= -O -Wall -Werror -idirafter $(TOPSRC)/include \
		  -I$(TOPSRC)/sys/m68k/vterm/include
MAPS		= us fi
KMAPS		= $(MAPS:=.kmap)

all:		$(KMAPS)

%.kmap:		mkkmap.c $(KMAPSRC)/kmap_%.c $(KMAPSRC)/kmapdef.h \
		$(TOPSRC)/sys/include/kmap.h
		$(HOSTCC) $(HOSTFLAGS) -DKMAP=kmap_$* -o mkkmap_$* mkkmap.c \
		    $(KMAPSRC)/kmap_$*.c
		./mkkmap_$* >$@ || { rm -f $@; exit 1; }
		rm -f mkkmap_$*

install:	all
		-mkdir -p $(DESTDIR)/share/keymaps
		install -c -m 444 $(KMAPS) $(DESTDIR)/share/keymaps

clean:
		rm -f *~ *.kmap mkkmap_*
