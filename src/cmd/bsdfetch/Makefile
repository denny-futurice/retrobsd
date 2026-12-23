TOPSRC		= $(shell cd ../../..; pwd)
include $(TOPSRC)/target.mk

CFLAGS		+= -Werror

SRCS            = bsdfetch.c
OBJS            = bsdfetch.o

all:            bsdfetch

bsdfetch:       ${OBJS}
		${LD} ${LDFLAGS} -o bsdfetch.elf ${OBJS} ${LIBS}
		${OBJDUMP} -S bsdfetch.elf > bsdfetch.dis
		${SIZE} bsdfetch.elf
		${ELF2AOUT} bsdfetch.elf $@ && rm bsdfetch.elf

clean:
		rm -f *.o *.elf bsdfetch *.elf *.dis tags *~

depend:         ${SRCS}
		mkdep ${CFLAGS} ${SRCS}

install:        all
		install bsdfetch ${DESTDIR}/bin/


lint:           ${SRCS}
		lint -hax ${SRCS}

tags:           ${SRCS}
		ctags ${SRCS}
