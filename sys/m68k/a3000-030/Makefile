PARAM = -DA3000
PARAM += -DM68030
CPU = M68030
PARAM += -DSER_ENABLED
PARAM += -DAMIFB_ENABLED
PARAM += -DITE_ENABLED
PARAM += -DAMIKBD_ENABLED
PARAM += -DAHSC_ENABLED
PARAM += -DSD_ENABLED
PARAM += -DSD1_ENABLED
PARAM += -DSDROOT_ENABLED
PARAM += -DLOG_ENABLED
PARAM += -DCONS_MINOR=0
PARAM += -DCONS_MAJOR=ITE_MAJOR
PARAM += -DPMMU_68030
PARAM += -DITE_FONT=16
PARAM += -DITE_DEPTH=4
PARAM += -DITE_LACE=1
LDSCRIPT = "a3000/kernel.ld"
#
# Makefile for RetroBSD, m68k target (GCC, see docs/porting decision D14)
#
# DEBUG is set to -g by kconfig if debugging is requested (kconfig -g).
#
# Cross toolchain prefix.  Debian has no m68k-elf package, so the m68k-linux-gnu GCC
# is used freestanding.  Override on the command line or in Makefile.user if needed.
CROSS           ?= m68k-linux-gnu-

AS              = $(CROSS)gcc ${DEBUG}
# The compiler's -mcpu follows the "cpu" line of Config, which kconfig writes
# as CPU (D69).  GCC has no -mcpu for the 68EC030; it is a 68030 without MMU.
# The 68LC040 and 68EC040 have no FPU and are not supported (D12).
MCPU_M68030     = 68030
MCPU_M68EC030   = 68030
MCPU_M68040     = 68040
ifneq ($(words $(CPU)),1)
$(error exactly one cpu line is needed in Config, have: $(CPU))
endif
ifeq ($(MCPU_$(CPU)),)
$(error unsupported cpu "$(CPU)" in Config)
endif

CC              = $(CROSS)gcc -mcpu=$(MCPU_$(CPU)) -m68881 -std=gnu99 -ffreestanding \
                  -fno-pic -fno-pie -fno-stack-protector \
                  ${DEBUG} -nostdinc -fno-builtin -Werror -Wall
CPP             = $(CROSS)cpp
LD              = $(CROSS)ld -m m68kelf
LDFLAGS         = -nostdlib -T kernel.lds
SIZE            = $(CROSS)size
OBJCOPY         = $(CROSS)objcopy
OBJDUMP         = $(CROSS)objdump
NM              = $(CROSS)nm

# sources are located via $S relative to the compilation directory
S               = ../..

DEPFLAGS	= -MT $@ -MP -MD -MF .deps/$*.dep
DEFS            = -I. ${PARAM} -DKERNEL $(DEPFLAGS)
CFLAGS          = -O ${DEFS}

# compile rules: rules are named COMPILE_${SUFFIX}
# SUFFIX is the file suffix, capitalized (e.g. C for a .c file).

COMPILE_C       = ${CC} -c ${CFLAGS} $<
COMPILE_S       = ${CC} -c ${DEFS} $<

# The screen console's libvterm (D86) includes the standard C headers,
# which sys/m68k/vterm/shim provides for the kernel.  Its own sources
# give false -Wmaybe-uninitialized warnings at -O.
VTERM_OBJS      = vterm.o parser.o state.o pen.o encoding.o keyboard.o unicode.o
${VTERM_OBJS} vterm_kern.o ite.o itekbd.o kmap_us.o: CFLAGS += -I$S/m68k/vterm/shim -I$S/m68k/vterm/include
${VTERM_OBJS}: CFLAGS += -Wno-maybe-uninitialized

OBJS = exec_aout.o exec_conf.o exec_script.o exec_subr.o init_main.o \
	init_sysent.o kern_clock.o kern_descrip.o kern_exec.o \
	kern_exit.o kern_fork.o kern_mman.o kern_proc.o kern_prot.o \
	kern_prot2.o kern_resource.o kern_sig.o kern_sig2.o kern_subr.o \
	kern_synch.o kern_sysctl.o kern_time.o subr_log.o subr_prf.o \
	subr_rmap.o sys_generic.o sys_inode.o sys_pipe.o sys_process.o \
	syscalls.o tty.o tty_subr.o tty_tty.o ufs_alloc.o ufs_bio.o \
	ufs_bmap.o ufs_dsort.o ufs_fio.o ufs_inode.o ufs_mount.o \
	ufs_namei.o ufs_subr.o ufs_syscalls.o ufs_syscalls2.o \
	vfs_vnops.o vm_sched.o vm_swap.o vm_swp.o amiblit.o amifb.o \
	amikbd.o chipmem.o clock_subr.o cons.o ite.o itekbd.o kmap_us.o \
	planar.o font8x8.o spleen8x16.o devsw.o disklabel.o machdep.o \
	mem.o signal.o swap.o sysctl.o locore.o trap.o vm_nommu.o \
	vterm_kern.o encoding.o keyboard.o parser.o pen.o state.o \
	unicode.o vterm.o copy030.o mmu030.o pmap.o pte030.o vm_page.o \
	scsi_subr.o sd.o wd33c93.o board.o clock.o rtc.o ser.o ahsc.o 

CFILES = $S/kernel/exec_aout.c $S/kernel/exec_conf.c \
	$S/kernel/exec_script.c $S/kernel/exec_subr.c \
	$S/kernel/init_main.c $S/kernel/init_sysent.c \
	$S/kernel/kern_clock.c $S/kernel/kern_descrip.c \
	$S/kernel/kern_exec.c $S/kernel/kern_exit.c \
	$S/kernel/kern_fork.c $S/kernel/kern_mman.c \
	$S/kernel/kern_proc.c $S/kernel/kern_prot.c \
	$S/kernel/kern_prot2.c $S/kernel/kern_resource.c \
	$S/kernel/kern_sig.c $S/kernel/kern_sig2.c $S/kernel/kern_subr.c \
	$S/kernel/kern_synch.c $S/kernel/kern_sysctl.c \
	$S/kernel/kern_time.c $S/kernel/subr_log.c $S/kernel/subr_prf.c \
	$S/kernel/subr_rmap.c $S/kernel/sys_generic.c \
	$S/kernel/sys_inode.c $S/kernel/sys_pipe.c \
	$S/kernel/sys_process.c $S/kernel/syscalls.c $S/kernel/tty.c \
	$S/kernel/tty_subr.c $S/kernel/tty_tty.c $S/kernel/ufs_alloc.c \
	$S/kernel/ufs_bio.c $S/kernel/ufs_bmap.c $S/kernel/ufs_dsort.c \
	$S/kernel/ufs_fio.c $S/kernel/ufs_inode.c $S/kernel/ufs_mount.c \
	$S/kernel/ufs_namei.c $S/kernel/ufs_subr.c \
	$S/kernel/ufs_syscalls.c $S/kernel/ufs_syscalls2.c \
	$S/kernel/vfs_vnops.c $S/kernel/vm_sched.c $S/kernel/vm_swap.c \
	$S/kernel/vm_swp.c $S/m68k/amiga/amiblit.c $S/m68k/amiga/amifb.c \
	$S/m68k/amiga/amikbd.c $S/m68k/amiga/chipmem.c \
	$S/m68k/clock_subr.c $S/m68k/cons.c $S/m68k/cons/ite.c \
	$S/m68k/cons/itekbd.c $S/m68k/cons/kmap_us.c \
	$S/m68k/cons/planar.c $S/m68k/cons/fonts/font8x8.c \
	$S/m68k/cons/fonts/spleen8x16.c $S/m68k/devsw.c \
	$S/m68k/disklabel.c $S/m68k/machdep.c $S/m68k/mem.c \
	$S/m68k/signal.c $S/m68k/swap.c $S/m68k/sysctl.c $S/m68k/trap.c \
	$S/m68k/vm_nommu.c $S/m68k/vterm/vterm_kern.c \
	$S/m68k/vterm/src/encoding.c $S/m68k/vterm/src/keyboard.c \
	$S/m68k/vterm/src/parser.c $S/m68k/vterm/src/pen.c \
	$S/m68k/vterm/src/state.c $S/m68k/vterm/src/unicode.c \
	$S/m68k/vterm/src/vterm.c $S/m68k/pmap.c $S/m68k/pte030.c \
	$S/m68k/vm_page.c $S/m68k/scsi/scsi_subr.c $S/m68k/scsi/sd.c \
	$S/m68k/scsi/wd33c93.c $S/m68k/a3000/board.c \
	$S/m68k/a3000/clock.c $S/m68k/a3000/rtc.c $S/m68k/a3000/ser.c \
	$S/m68k/a3000/ahsc.c swapunix.c 

# load lines for config "xxx" will be emitted as:
# xxx: ${SYSTEM_OBJ} swapxxx.o ${SYSTEM_DEP}
#	${SYSTEM_LD_HEAD}
#	${SYSTEM_LD} swapxxx.o
#	${SYSTEM_LD_TAIL}
SYSTEM_OBJ      = startup.o ${OBJS} ioconf.o
SYSTEM_DEP      = Makefile ioconf.c | machine sys .deps
SYSTEM_LD_HEAD  = sh ../newvers.sh > vers.c; ${CC} $(CFLAGS) -c vers.c; rm -f $@
SYSTEM_LD       = -@echo ${LD} ${LDFLAGS} '$${SYSTEM_OBJ}' vers.o -o $@; \
                  ${LD} ${LDFLAGS} ${SYSTEM_OBJ} vers.o -o $@
SYSTEM_LD_TAIL  = ${SIZE} $@; \
                  $(OBJCOPY) -O binary $@ $(basename $@).bin; \
                  $(OBJDUMP) -d -S $@ > $(basename $@).dis; \
                  $(NM) -n $@ > $(basename $@).nm

# The A3000 kernel is started by NetBSD's loadbsd from AmigaOS (D75).  It
# loads ELF segments at their p_vaddr plus the fast RAM it picked, so the
# boot image is unix.elf moved down to vaddr 0, without symbols.
ifneq ($(filter -DA3000,$(PARAM)),)
SYSTEM_LD_TAIL  += ; $(OBJCOPY) --strip-all \
                  --change-addresses=-0x$$($(NM) $@ | awk '$$3 == "vectors" { print $$1 }') \
                  $@ kernel.img
endif

# Option MD_ROOT (D78): the kernel carries a root filesystem image for
# md1, from MDROOT (by default the one "make a3000-mdroot" builds at the top).
ifneq ($(filter -DMD_ROOT,$(PARAM)),)
all:

MDROOT          ?= ../../../build/a3000/root.img
SYSTEM_OBJ      += mdroot.o

# mdroot.path records MDROOT, so that another image path relinks too.
$(shell echo '$(MDROOT)' | cmp -s - mdroot.path 2>/dev/null || echo '$(MDROOT)' >mdroot.path)

mdroot.o: $(MDROOT) mdroot.path
	$(OBJCOPY) -I binary -O elf32-m68k -B m68k \
	    --rename-section .data=.mdroot,alloc,load,data,contents $(MDROOT) $@

$(MDROOT):
	@echo "$@: no root image for MD_ROOT; run \"make a3000-mdroot\" at the top, or set MDROOT" >&2
	@false
endif

unix: unix.elf

unix.elf: ${SYSTEM_OBJ} swapunix.o ${SYSTEM_DEP}
	${SYSTEM_LD_HEAD}
	${SYSTEM_LD} swapunix.o
	${SYSTEM_LD_TAIL}

swapunix.o: swapunix.c ${SYSTEM_DEP}
	${COMPILE_C}

all: unix

clean:
	rm -rf *.elf *.o *.nm *.dis *.bin kernel.lds kernel.img mdroot.path

clean-all: clean
	rm -f *.h ioconf.c swap*.c vers.c machine sys .deps

.PHONY: reconfig

reconfig: ioconf.c

ioconf.c: Config ../../../tools/kconfig/kconfig | sys machine
	../../../tools/kconfig/kconfig Config
	$(MAKE) clean

# Written by the same kconfig run as ioconf.c above.  Keep it a plain
# dependency: two rules invoking kconfig would race under make -j.
swapunix.c: ioconf.c
	@:

machine:
	ln -s .. $@

sys:
	ln -s ../../include $@

.deps:
	mkdir .deps

# The linker script goes through cpp with the build's options, for the
# memory map in machparam.h (D73).  -undef keeps cpp from expanding "m68k".
# SYSTEM_DEP orders it after ioconf.c, whose kconfig run ends in make clean.
kernel.lds: ../$(subst ",,${LDSCRIPT}) ${SYSTEM_DEP}
	${CPP} -P -undef -nostdinc -I. ${PARAM} -MT $@ -MD -MF .deps/kernel.lds.dep $< -o $@

unix.elf: kernel.lds

startup.o: ../startup.S ${SYSTEM_DEP}
	${COMPILE_S}

ioconf.o: ioconf.c  ${SYSTEM_DEP}
	${COMPILE_C}

exec_aout.o: $S/kernel/exec_aout.c ${SYSTEM_DEP}
	${COMPILE_C}

exec_conf.o: $S/kernel/exec_conf.c ${SYSTEM_DEP}
	${COMPILE_C}

exec_script.o: $S/kernel/exec_script.c ${SYSTEM_DEP}
	${COMPILE_C}

exec_subr.o: $S/kernel/exec_subr.c ${SYSTEM_DEP}
	${COMPILE_C}

init_main.o: $S/kernel/init_main.c ${SYSTEM_DEP}
	${COMPILE_C}

init_sysent.o: $S/kernel/init_sysent.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_clock.o: $S/kernel/kern_clock.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_descrip.o: $S/kernel/kern_descrip.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_exec.o: $S/kernel/kern_exec.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_exit.o: $S/kernel/kern_exit.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_fork.o: $S/kernel/kern_fork.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_mman.o: $S/kernel/kern_mman.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_proc.o: $S/kernel/kern_proc.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_prot.o: $S/kernel/kern_prot.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_prot2.o: $S/kernel/kern_prot2.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_resource.o: $S/kernel/kern_resource.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_sig.o: $S/kernel/kern_sig.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_sig2.o: $S/kernel/kern_sig2.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_subr.o: $S/kernel/kern_subr.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_synch.o: $S/kernel/kern_synch.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_sysctl.o: $S/kernel/kern_sysctl.c ${SYSTEM_DEP}
	${COMPILE_C}

kern_time.o: $S/kernel/kern_time.c ${SYSTEM_DEP}
	${COMPILE_C}

subr_log.o: $S/kernel/subr_log.c ${SYSTEM_DEP}
	${COMPILE_C}

subr_prf.o: $S/kernel/subr_prf.c ${SYSTEM_DEP}
	${COMPILE_C}

subr_rmap.o: $S/kernel/subr_rmap.c ${SYSTEM_DEP}
	${COMPILE_C}

sys_generic.o: $S/kernel/sys_generic.c ${SYSTEM_DEP}
	${COMPILE_C}

sys_inode.o: $S/kernel/sys_inode.c ${SYSTEM_DEP}
	${COMPILE_C}

sys_pipe.o: $S/kernel/sys_pipe.c ${SYSTEM_DEP}
	${COMPILE_C}

sys_process.o: $S/kernel/sys_process.c ${SYSTEM_DEP}
	${COMPILE_C}

syscalls.o: $S/kernel/syscalls.c ${SYSTEM_DEP}
	${COMPILE_C}

tty.o: $S/kernel/tty.c ${SYSTEM_DEP}
	${COMPILE_C}

tty_subr.o: $S/kernel/tty_subr.c ${SYSTEM_DEP}
	${COMPILE_C}

tty_tty.o: $S/kernel/tty_tty.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_alloc.o: $S/kernel/ufs_alloc.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_bio.o: $S/kernel/ufs_bio.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_bmap.o: $S/kernel/ufs_bmap.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_dsort.o: $S/kernel/ufs_dsort.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_fio.o: $S/kernel/ufs_fio.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_inode.o: $S/kernel/ufs_inode.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_mount.o: $S/kernel/ufs_mount.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_namei.o: $S/kernel/ufs_namei.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_subr.o: $S/kernel/ufs_subr.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_syscalls.o: $S/kernel/ufs_syscalls.c ${SYSTEM_DEP}
	${COMPILE_C}

ufs_syscalls2.o: $S/kernel/ufs_syscalls2.c ${SYSTEM_DEP}
	${COMPILE_C}

vfs_vnops.o: $S/kernel/vfs_vnops.c ${SYSTEM_DEP}
	${COMPILE_C}

vm_sched.o: $S/kernel/vm_sched.c ${SYSTEM_DEP}
	${COMPILE_C}

vm_swap.o: $S/kernel/vm_swap.c ${SYSTEM_DEP}
	${COMPILE_C}

vm_swp.o: $S/kernel/vm_swp.c ${SYSTEM_DEP}
	${COMPILE_C}

amiblit.o: $S/m68k/amiga/amiblit.c ${SYSTEM_DEP}
	${COMPILE_C}

amifb.o: $S/m68k/amiga/amifb.c ${SYSTEM_DEP}
	${COMPILE_C}

amikbd.o: $S/m68k/amiga/amikbd.c ${SYSTEM_DEP}
	${COMPILE_C}

chipmem.o: $S/m68k/amiga/chipmem.c ${SYSTEM_DEP}
	${COMPILE_C}

clock_subr.o: $S/m68k/clock_subr.c ${SYSTEM_DEP}
	${COMPILE_C}

cons.o: $S/m68k/cons.c ${SYSTEM_DEP}
	${COMPILE_C}

ite.o: $S/m68k/cons/ite.c ${SYSTEM_DEP}
	${COMPILE_C}

itekbd.o: $S/m68k/cons/itekbd.c ${SYSTEM_DEP}
	${COMPILE_C}

kmap_us.o: $S/m68k/cons/kmap_us.c ${SYSTEM_DEP}
	${COMPILE_C}

planar.o: $S/m68k/cons/planar.c ${SYSTEM_DEP}
	${COMPILE_C}

font8x8.o: $S/m68k/cons/fonts/font8x8.c ${SYSTEM_DEP}
	${COMPILE_C}

spleen8x16.o: $S/m68k/cons/fonts/spleen8x16.c ${SYSTEM_DEP}
	${COMPILE_C}

devsw.o: $S/m68k/devsw.c ${SYSTEM_DEP}
	${COMPILE_C}

disklabel.o: $S/m68k/disklabel.c ${SYSTEM_DEP}
	${COMPILE_C}

machdep.o: $S/m68k/machdep.c ${SYSTEM_DEP}
	${COMPILE_C}

mem.o: $S/m68k/mem.c ${SYSTEM_DEP}
	${COMPILE_C}

signal.o: $S/m68k/signal.c ${SYSTEM_DEP}
	${COMPILE_C}

swap.o: $S/m68k/swap.c ${SYSTEM_DEP}
	${COMPILE_C}

sysctl.o: $S/m68k/sysctl.c ${SYSTEM_DEP}
	${COMPILE_C}

locore.o: $S/m68k/locore.S ${SYSTEM_DEP}
	${COMPILE_S}

trap.o: $S/m68k/trap.c ${SYSTEM_DEP}
	${COMPILE_C}

vm_nommu.o: $S/m68k/vm_nommu.c ${SYSTEM_DEP}
	${COMPILE_C}

vterm_kern.o: $S/m68k/vterm/vterm_kern.c ${SYSTEM_DEP}
	${COMPILE_C}

encoding.o: $S/m68k/vterm/src/encoding.c ${SYSTEM_DEP}
	${COMPILE_C}

keyboard.o: $S/m68k/vterm/src/keyboard.c ${SYSTEM_DEP}
	${COMPILE_C}

parser.o: $S/m68k/vterm/src/parser.c ${SYSTEM_DEP}
	${COMPILE_C}

pen.o: $S/m68k/vterm/src/pen.c ${SYSTEM_DEP}
	${COMPILE_C}

state.o: $S/m68k/vterm/src/state.c ${SYSTEM_DEP}
	${COMPILE_C}

unicode.o: $S/m68k/vterm/src/unicode.c ${SYSTEM_DEP}
	${COMPILE_C}

vterm.o: $S/m68k/vterm/src/vterm.c ${SYSTEM_DEP}
	${COMPILE_C}

copy030.o: $S/m68k/copy030.S ${SYSTEM_DEP}
	${COMPILE_S}

mmu030.o: $S/m68k/mmu030.S ${SYSTEM_DEP}
	${COMPILE_S}

pmap.o: $S/m68k/pmap.c ${SYSTEM_DEP}
	${COMPILE_C}

pte030.o: $S/m68k/pte030.c ${SYSTEM_DEP}
	${COMPILE_C}

vm_page.o: $S/m68k/vm_page.c ${SYSTEM_DEP}
	${COMPILE_C}

scsi_subr.o: $S/m68k/scsi/scsi_subr.c ${SYSTEM_DEP}
	${COMPILE_C}

sd.o: $S/m68k/scsi/sd.c ${SYSTEM_DEP}
	${COMPILE_C}

wd33c93.o: $S/m68k/scsi/wd33c93.c ${SYSTEM_DEP}
	${COMPILE_C}

board.o: $S/m68k/a3000/board.c ${SYSTEM_DEP}
	${COMPILE_C}

clock.o: $S/m68k/a3000/clock.c ${SYSTEM_DEP}
	${COMPILE_C}

rtc.o: $S/m68k/a3000/rtc.c ${SYSTEM_DEP}
	${COMPILE_C}

ser.o: $S/m68k/a3000/ser.c ${SYSTEM_DEP}
	${COMPILE_C}

ahsc.o: $S/m68k/a3000/ahsc.c ${SYSTEM_DEP}
	${COMPILE_C}


-include .deps/*.dep
