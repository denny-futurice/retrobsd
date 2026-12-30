# $OpenBSD: Makefile,v 1.35 2019/07/18 05:57:48 lum Exp $

TOPSRC		= $(shell cd ../../..; pwd)
include $(TOPSRC)/target.mk




# LDADD+=	-lcurses -lutil
# DPADD+=	${LIBCURSES} ${LIBUTIL}

# (Common) compile-time options:
#
#	REGEX		-- create regular expression functions.
#	STARTUPFILE	-- look for and handle initialization file.
#	MGLOG		-- debug mg internals to a log file.
#
CFLAGS+=-Werror -I.

# include/regex.h is found before -I., so pre-include the local regex.h: its
# guard then makes <regex.h> a no-op.
CFLAGS+=-include regex.h

# Set to 1 once the kernel has working socketpair(); see region.c.
CFLAGS+=-DHAVE_SOCKETPAIR=0

# snprintf.c (provides snprintf, vsnprintf, asprintf, vasprintf) feature tests.
CFLAGS+=-DHAVE_FLOAT_H=1 -DHAVE_STDARG_H=1 -DHAVE_STDDEF_H=1 -DHAVE_STDLIB_H=1

SRCS=	snprintf.c compat.c autoexec.c basic.c bell.c buffer.c cinfo.c \
	dir.c display.c openbsd_compat.h \
	echo.c extend.c file.c fileio.c funmap.c help.c kbd.c keymap.c \
	line.c macro.c main.c match.c modes.c paragraph.c \
	re_search.c region.c search.c spawn.c tty.c ttyio.c ttykbd.c \
	undo.c util.c version.c window.c word.c yank.c \
	cmode.c cscope.c dired.c grep.c interpreter.c tags.c

OBJS = snprintf.o compat.o autoexec.o basic.o bell.o buffer.o cinfo.o dir.o display.o \
	echo.o extend.o file.o fileio.o funmap.o help.o kbd.o keymap.o \
	line.o macro.o main.o match.o modes.o paragraph.o \
	re_search.o region.o search.o spawn.o tty.o ttyio.o ttykbd.o \
	undo.o util.o version.o window.o word.o yank.o \
	cmode.o cscope.o dired.o grep.o interpreter.o tags.o

LIBS+=-ltermcap

all:	mg

mg:	${OBJS}
	${LD} ${LDFLAGS} -o mg.elf ${OBJS} ${LIBS}
	${OBJDUMP} -S mg.elf > mg.dis
	${SIZE} mg.elf
	${ELF2AOUT} mg.elf $@ && rm mg.elf

clean:
		rm -f *.o *.elf mg *.elf *.dis tags *~

depend:         ${SRCS}
		mkdep ${CFLAGS} ${SRCS}

install:        all
		install mg ${DESTDIR}/bin/


lint:           ${SRCS}
		lint -hax ${SRCS}

tags:           ${SRCS}
		ctags ${SRCS}
