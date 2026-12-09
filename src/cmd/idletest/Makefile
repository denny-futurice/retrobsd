TOPSRC		= $(shell cd ../../..; pwd)
include $(TOPSRC)/target.mk

CFLAGS		+= -Werror

SRCS            = idletest.c
OBJS            = idletest.o

all:            idletest

idletest:       ${OBJS}
		${LD} ${LDFLAGS} -o idletest.elf ${OBJS} ${LIBS}
		${OBJDUMP} -S idletest.elf > idletest.dis
		${SIZE} idletest.elf
		${ELF2AOUT} idletest.elf $@ && rm idletest.elf

clean:
		rm -f *.o *.elf idletest *.elf *.dis tags *~

depend:         ${SRCS}
		mkdep ${CFLAGS} ${SRCS}

install:        all
		install idletest ${DESTDIR}/bin/


lint:           ${SRCS}
		lint -hax ${SRCS}

tags:           ${SRCS}
		ctags ${SRCS}
