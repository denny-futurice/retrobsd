#!/bin/sh
# Freestanding m68k smoke tests on QEMU virt (68030). Each test is one source file
# that checks a single thing and prints an expected string to the Goldfish TTY.
#
#   sh run.sh            run all tests
#   sh run.sh fpu        run one test
#   sh run.sh -v [test]  also print each test's console output to stdout
#
# Tests: hello    toolchain, linker script and QEMU boot
#        fpu      hardware floating point (D12)
#        startup  kernel startup.S: BSS clear, stack, VBR
#        cacr     startup.S: both caches cleared and off, whatever the
#                 bootloader left (D34)
#        bootinfo machdep.c startup(): physmem from the QEMU bootinfo
#        kstring  machdep.c ffs, string and memory routines
#        useraddr machdep.c address and range checks, copyin/copyout/copyinstr
#        udelay   machdep.c udelay() against the Goldfish RTC
#        halt     machdep.c boot(RB_HALT) stops QEMU (exit status 0)
#        splraise machparam.h: named spl levels only raise (D100)
#        swtch    locore.S setjmp/longjmp: switch to the process in u0 and
#                 back, u areas and p_addr exchanged
#        fpswtch  locore.S: FPU registers follow each process across the
#                 switch; savefpu() for fork() (D28)
#        ktrap    trap.c: a kernel-mode exception dumps registers and panics
#        uill     trap.c: user illegal instruction gives SIGILL, frame checked
#        upriv    trap.c: user privileged instruction gives SIGILL
#        utrace   trap.c: user trace gives SIGTRAP, T cleared
#        udivz    trap.c: user divide by zero gives SIGFPE
#        buserr   trap.c, locore.S: user bus error (hand-built format B
#                 frame) gives SIGBUS, frame trimmed to format 0 (D26)
#        konfault trap.c: a kernel bus error in user data space resumes at
#                 u_onfault, frame trimmed to format 0 (hand-built, D105)
#        ksfault  trap.c: a kernel bus error in supervisor data space
#                 panics even with u_onfault set (hand-built, D105)
#        ufpe     trap.c: user FPU exception (hand-built frame) gives SIGFPE
#        fpbiu    trap.c fpfault_clear() on hand-built 68881/2 state frames
#        tick     clock.c, trap.c: the RTC 1 alarm ticks at HZ (D27)
#        callout  kern_clock.c timeout() fires on the tick it was due
#        calloutipl kern_clock.c: callouts run at splsoftclock, level 1 (D100)
#        todr     clock.c inittodr(): time of day from RTC 2, or the
#                 file system time if the RTC is behind it
#        settodr  clock.c resettodr(): the time written to RTC 2 reads back
#        clocksubr clock_subr.c: seconds to calendar fields and back (D80)
#        sysargs  trap.c: trap #0 copies the arguments from usp + 4, EFAULT
#                 past the user region (D23)
#        sysret   trap.c: result in d0, errno and carry on error,
#                 EJUSTRETURN, other registers kept (D23)
#        sysrestart trap.c: ERESTART runs trap #0 again (D23)
#        nosys    trap.c: an out-of-range number posts SIGSYS, EINVAL if
#                 SIGSYS is ignored
#        msec     clock.c sc_msec(): milliseconds from the tick count
#        execstack exec_subr.c: exec entry stack, sp at argc (D30)
#        execclear exec_subr.c: exec clears the registers, SR and FPU (D30)
#        pipe2    sys_pipe.c: pipe() from user mode returns d0 and d1
#        ptrace   sys_process.c: procxmt() register access and PT_STEP
#        sigframe signal.c sendsig(): the signal frame and handler entry (D31)
#        sigreturn signal.c: user-mode signal round trip through sigreturn
#        sigfpu   signal.c: FPU saved, reset for the handler, restored
#        sigfault signal.c: bad sigcontexts refused, stack overflow SIGILL
#        uentry   startup.S: main() returns into user mode at USER_DATA_START
#                 with a clean SR, stack and registers
#        icode    startup.S icode: execv /sbin/init -s, exit(errno) on failure
#        ttyrx    gftty.c: console input by receive interrupt, past the
#                 device's 128-byte buffer
#        ttyrxopen gftty.c: the receive interrupt is off until open
#        intrnest trap.c: a clock tick nests in the tty interrupt (D100)
#        consdev  sysctl.c, kern_sysctl.c: CPU_CONSDEV from user mode
#        errmsg   sysctl.c, kern_sysctl.c: CPU_ERRMSG from user mode
#        nlist    sysctl.c, kern_sysctl.c: CPU_NLIST from user mode, as an
#                 ordinary user (D35)
#        vdprobe  vd.c: both virtio disks found in command-line order, past
#                 another virtio device, with size and read-only flag (D36)
#        vdread   vd.c: reads finish by interrupt, queued, EOF at the end
#        vdwrite  vd.c: writes reach the disk; sector 0 and a read-only
#                 disk refuse them
#        vdpart   vd.c, disklabel.c: MBR partitions, offsets and bounds
#        vdbytes  vd.c: transfers of part of a sector, as swap does (D38)
#        scsiprobe scsi_subr.c, sd.c: the target probe and disk attach on
#                 a fake host adapter (scsistub.h, D82)
#        sdpart   sd.c, disklabel.c: MBR partitions, offsets and bounds
#        sdroot   sd.c: the sdroot service takes the first disk with a
#                 2.11BSD partition 1 as the root (D85)
#        sdrw     sd.c: reads and writes through the adapter, queued on
#                 the disk and the adapter; sector 0 refuses writes
#        sdbytes  sd.c: transfers of part of a sector, as swap does
#        sderror  sd.c: REQUEST SENSE after CHECK CONDITION, retries of
#                 recovered errors and unit attentions only
#        itevterm ite.c over libvterm (D86) on a fake display: drawing,
#                 scrolling, colours, DEC graphics, Latin-1 and C1 input,
#                 replies as typed input, three screen sizes, and the
#                 mode ioctls (D93): list, switch, winsize, SIGWINCH,
#                 EINVAL without a change
#        itekbd   itekbd.c and the US keymap through ite.c (D89): shift,
#                 caps, ctrl, Alt Latin-1 only with PASS8, dead keys,
#                 cursor keys in both modes, keypad, function keys, Meta
#                 as ESC, cngetc() input kept from the tty, through a
#                 ring that wraps (D94)
#        itekbdmap keymaps through iteioctl() (D95): the Finnish map
#                 loaded from the user region, its letters, ISO keys,
#                 AltGr symbols and dead keys, ITEIOCGKMAP, a bad map
#                 refused (the US map stays), EFAULT outside the user region
#        itekbdrep itekbd.c's key repeat, timeout() stubbed: delay, rate,
#                 stopped by release or another key, not by modifiers
#        mdio     md.c: the memory disk spans the RAM above the user window,
#                 copies any byte count both ways at once, and keeps its
#                 bounds (D41)
#        swapcount vm_swp.c swap(): a driver moving fewer bytes than asked,
#                 in whole blocks, gets the rest in further requests at
#                 the right address and block, both ways (D108)
#        pagepool vm_page.c, the PMMU model's page pool (D103): whole pages
#                 only, lowest first in the order added, freed pages first
#        ptebuild pte030.c: the tables pte_enter() builds match descriptors
#                 computed by hand; the table allocator and its ENOMEM
#                 (built for the PMMU model, run without the PMMU)
#        ptefree  pte030.c: pte_remove() unmaps one page and keeps the
#                 tables, pte_destroy() frees the tables under a root (D104)
#        elf2aout host test, no QEMU: tools/elf2aout turns an m68k ELF
#                 (aoutprog.S) into an a.out with a big-endian header and
#                 the image objcopy gives; other ELF files are refused
#        fsutil   host test, no QEMU: tools/fsutil writes a big-endian file
#                 system (D37) that --check passes and the independent reader
#                 bsdread.c reads back, past block 65535 and through ".."
#        fontgen  host test, no QEMU: the committed font C files in
#                 sys/m68k/cons/fonts are what bdf2font.awk makes of the BDF
#                 files (D86)
#        font     host test, no QEMU: font.c, both ite fonts have a glyph
#                 for every Latin-1 printable and DEC graphics character
#        planar   host test, no QEMU: planar.c, the CPU bitplane renderer
#                 matches a pixel model through random operations in the
#                 Amiga (separate, interleaved) and Atari layouts, at depths
#                 1, 2 and 4, with both fonts, never writing line padding
#        kernel   the whole kernel boots to the M2 root filesystem panic
#                 when it has no disk
#        kernel-pmmu  build only: the virt-pmmu configuration (D68) builds,
#                 with the PMMU model's pmap.c (vm_bootstrap) linked in
#        kernel-a3000  build only: the a3000-nommu configuration (D73)
#                 builds, linked in the A3000 fast RAM at 0x07000000 with
#                 the Paula serial console and loadbsd's version word
#        kernel-a3000-pmmu  build only: the a3000-030 configuration builds,
#                 with the PMMU model's pmap.c; boot-a3000-pmmu boots it
#        rootfs   the kernel mounts an fsutil image as root on vd0a, runs
#                 its /sbin/init (rootinit.S through elf2aout), which
#                 copies /etc/motd, past the direct blocks, to the console
#                 and halts; the image still passes fsutil --check after
#        swap     the same with swapinit.c: a parent and a child, swapped
#                 out and in at every turn while they sleep on pipes, keep
#                 their data, bss and stack (D38, D40); the kernel is
#                 relinked to swap on vd0b, and the patterns are on that
#                 partition afterwards
#        mdswap   the same with the board kernel, which swaps on md0 (D41);
#                 none of the patterns reach vd0b
#        libcrt0  crt0 (D30): argc, argv, environment and __progname, as
#                 init and after an exec, and main's result passed to exit
#        libstring the NetBSD string routines (D42): results for every
#                 alignment, overlaps, and pointers in a0 as well as d0
#        libsys   the system call stubs (D23): cerror, errno, move.l numbers,
#                 pipe, _brk, ptrace
#        libsetjmp setjmp/longjmp (D42): callee-saved registers, FPU
#                 included, return values and the signal mask
#        libsignal sigaction and the trampoline (D31): handler arguments and
#                 mask, every register back after the handler
#        libendian byte order (D37): <machine/endian.h>, htonl, htons,
#                 ntohl and ntohs
#        libwait  <sys/wait.h> (D37): exit code, signal, core dump and stop
#                 through the W* macros and union wait
#        libint64 the 64-bit integer helpers (D43): division, shifts and
#                 conversions to and from float and double
#        libfp    floating point in libc and libm (D44): printf, scanf, atof,
#                 strtod, ecvt, frexp, ldexp, HUGE_VAL and the libm functions
#        libmem   the per-process limit is the user window (D46): a 160 KB
#                 program runs, sbrk stops at the stack with ENOMEM, a full
#                 window survives fork, an a.out too big for it gets ENOMEM
#        libexecargs exec copies argv and envp with copyin (M8): EFAULT for
#                 a pointer outside the user region
#        userland the top-level make: tools, kernel, userland and sdcard.img
#                 (D45); every manifest file exists, fsutil --check is clean
#        userland-e2e
#                 sdcard.img boots to multi-user, root logs in and the core
#                 commands in userland-e2e.cmds give userland-e2e.expect
#                 (D47); clean halt
#        basic    as userland-e2e, with basic.cmds and basic.expect: BASIC
#                 INP and OUT reach memory through /dev/mem as root only (D48)
#
# WinUAE tests (D62), the 68030 behaviour QEMU does not emulate (D25), in
# uae/ on an A1200 or A3000 with a 68030, its PMMU and a 68881, each test
# the machine's ROM (D71); skipped without winuae:
#        uae-addrerr  an odd instruction fetch: address error, rerun bits
#        uae-buserr   A3000: an access to nothing with Fat Gary's bus timeout
#                     in bus error mode: bus error, read and write faults
#        uae-mmu      A3000: mmu030.S turns translation on with separate
#                     supervisor and user roots; the ATC keeps a stale entry
#                     until pflush by address, function code, user or all
#        uae-mmutt    A3000: TT0 and TT1 for supervisor function codes only
#                     (D101): user reads miss them, D99's TT1 matches them
#        uae-mmufault A3000: PMMU faults decoded by busfault() (frame.h) and
#                     mmu_faultkind() (mmu030.h): invalid, write protected,
#                     bus error; data, moves, tas and instruction fetches
#        uae-moves    A3000: copy030.S's user access routines through moves:
#                     copies across pages, EFAULT on an invalid or
#                     write-protected user page through u_onfault (D105)
#        uae-fpe      an enabled FPU exception: pre-instruction frame at the
#                     next FPU instruction
#        uae-fpuentry the handler of that exception runs from its first
#                     instruction; SKIP with WinUAE's known bug, which starts
#                     it at its second word (D98)
#        uae-fsave    FSAVE null and 68881 idle frames, FRESTORE
#        uae-cache    with WinUAE's data cache: a user read after a supervisor
#                     write is stale without write allocate and fresh with it,
#                     the instruction cache is stale until cleared (D99)
#        uae-ttci     TT1 with CI keeps both caches out of its range; SKIP with
#                     WinUAE's known bug, which ignores that CI bit (D99)
#        uae-fmterr   RTE of an unknown frame format: format error
#        uae-serial   the harness alone: ROM start, serial result, ExitEmu
#        uae-blit     the console's blitter primitives (amiblit.c) against
#                     the CPU renderer planar.c: random character, row
#                     copy and erase operations on two bitmaps must leave
#                     them equal, at depths 1 and 4, both fonts,
#                     interleaved and separate planes (D88)
#        uae-kbd      the keyboard protocol (amikbd.c) on WinUAE's keyboard,
#                     polled, keys typed through its GDB stub: decoding,
#                     the handshake, Caps Lock; needs gdb-multiarch (D89).
#                     UAE_KBD_MANUAL=1 opens WinUAE's window instead and
#                     shows each code typed there, until Esc
#        uae-kbdreset the keyboard's reset warning (amikbd.c) on WinUAE with
#                     resetwarning on, Ctrl-Amiga-Amiga typed through its
#                     GDB stub: the second 0x78 holds KDAT low, WinUAE
#                     waits while it is held and resets on its release;
#                     needs gdb-multiarch (D96)
#        boot-a3000   "make a3000" (D78): the a3000-nommu kernel, on a
#                     copy of the loadbsd template disk (tools/mkbootdisk.sh), boots from AmigaOS
#                     through loadbsd under WinUAE to multi-user, with its
#                     fast RAM size from loadbsd (D75), badaddr() finding
#                     nothing at 0xd00000 through Fat Gary's bus error (D76)
#                     and the CIA clock (D77).  uae/serial.py logs in on
#                     Paula serial, runs boot-a3000.cmds (a sleep timed
#                     against host time, stty speeds and an output burst
#                     through the transmit interrupt, D79) and halts.
#                     A copy of the A3000 disk.img is SCSI ID 1 on the
#                     built-in WD33C93, as a raw hardfile (D81); the ahsc
#                     driver (D84) finds it as sd0, the sdroot service
#                     makes sd0a the root (D85), the commands write a file
#                     on it through DMA, and on the host the image passes
#                     fsutil --check and holds that file intact.  The
#                     screen is the console; loadbsd -v copies it to
#                     serial, the commands check dmesg, and @keys types a
#                     root login on the screen through WinUAE's GDB stub,
#                     whose TERM is read back over serial (D92).  itemode
#                     lists and switches the screen mode through
#                     /dev/ttye0, and the screen's shell survives that
#                     close (D93).  loadkmap saves the kernel's map as
#                     us.kmap and loads fi, under which keys typed by US
#                     position give the Finnish characters (D95).
#                     Needs the A3000 Kickstart 3.1 and the template in
#                     docs/roms and docs/disks, xdftool and python3.
#        boot-a3000-pmmu  boot-a3000 with the a3000-030 kernel, which turns
#                     translation on (D102): TT0 over its fast RAM, TT1 over
#                     the low 16 MB, both supervisor only, the u page at
#                     0xfefff000 through SRP and each process's pages
#                     through its own CRP root (D106); the kernel prints the
#                     TC, TT0 and TT1 values
#        fault-a3000  as boot-a3000, with faulttest.c added to the disk:
#                     fault-a3000.cmds runs its checks at the root shell,
#                     user bus and address errors resumed by a SIGBUS
#                     handler or killing the process, FPU state kept across
#                     preemption and signals, and the kernel's lines for
#                     the faults in dmesg (D98).  faulttest's fpe check is
#                     left out: WinUAE starts the FPU exception handler at
#                     its second word (uae-fpuentry); it waits for the
#                     A3000 (M18); also the stack grown, four forked
#                     images and a vfork kept apart, and the break shrunk,
#                     regrown and refused.  Same requirements as boot-a3000.
#        fault-a3000-pmmu  fault-a3000 on the a3000-030 kernel
#                     (fault-a3000-pmmu.cmds): unmapped addresses post
#                     SIGSEGV, and the stack grows from page faults (D106);
#                     images larger than the page pool swap through their
#                     page lists, from fork, brk and exec (swapbig.c, D109).
#
# The tests from startup on link sys/m68k/startup.S and locore.S.  The
# machdep tests add sys/m68k/machdep.c, the virt board's board.c and
# ktest.c, which stubs the rest of the kernel; the trap tests also add
# trap.c, the board's clock.c, kern_clock.c and
# ttest.c; the exec, pipe, ptrace, signal and tty tests also link the one
# kernel file they test, and the tty tests get QEMU input on stdin.  The
# vd tests get two disk images (see vdstub.h); the SCSI tests link
# sys/m68k/scsi with a fake host adapter instead (see scsistub.h).  The kernel test builds sys/m68k/virt-nommu/unix.elf with the board Makefile (in place, like a
# developer build; the products are gitignored) and boots it; kernel-pmmu,
# kernel-a3000 and kernel-a3000-pmmu build sys/m68k/virt-pmmu,
# sys/m68k/a3000-nommu and sys/m68k/a3000-030 the same way.
set -e

verbose=
if [ "$1" = -v ]; then
    verbose=yes
    shift
fi

CROSS=${CROSS:-m68k-linux-gnu-}
here=$(cd "$(dirname "$0")" && pwd)
top=$(cd "$here/../../.." && pwd)
out=${OUT:-${TMPDIR:-/tmp}/retrobsd-m68k-smoke}
mkdir -p "$out"

CFLAGS="-mcpu=68030 -m68881 -ffreestanding -nostdlib -nostdinc -fno-pic -fno-pie \
-fno-stack-protector -std=gnu99 -Os -Wall -Werror"
# Kernel headers and options for the machdep tests, as the virt board Makefile
# sets them up.
mkdir -p "$out/inc"
ln -sfn "$top/sys/include" "$out/inc/sys"
ln -sfn "$top/sys/m68k" "$out/inc/machine"
KCFLAGS="$CFLAGS -fno-builtin -DKERNEL -DVIRT -DM68030 -DMMU_NONE -DFPU_NO_FSAVE -I$out/inc"
# The kernel's linker script, through cpp as the board Makefile does (D73).
${CROSS}cpp -P -undef -nostdinc -I"$out/inc" -DVIRT -DM68030 -DMMU_NONE \
    "$top/sys/m68k/virt/kernel.ld" -o "$out/kernel.lds"
# The userland linker script for virt, as src/Makefile makes it (D78).
${CROSS}cpp -P -undef -nostdinc -I"$top/include" \
    "$top/src/elf32-m68k.ld" -o "$out/elf32-m68k.lds"

expected() {
    case "$1" in
    hello) echo "hello m68030" ;;
    fpu) echo "fpu ok" ;;
    startup|cacr) echo "$1 ok" ;;
    bootinfo|kstring|useraddr|udelay|splraise|swtch|fpswtch|mdio|swapcount|pagepool|ptebuild|ptefree|itevterm|itekbd|itekbdmap|itekbdrep) echo "$1 ok" ;;
    ktrap|ksfault) echo "panic: kernel trap" ;;
    uill|upriv|utrace|udivz|buserr|konfault|ufpe|fpbiu|tick|callout|calloutipl|todr|settodr|clocksubr|\
    sysargs|sysret|sysrestart|nosys|msec|execstack|execclear|pipe2|ptrace|\
    sigframe|sigreturn|sigfpu|sigfault|uentry|icode|ttyrx|ttyrxopen|intrnest|\
    consdev|errmsg|nlist|vdprobe|vdread|vdwrite|vdpart|vdbytes|\
    scsiprobe|sdpart|sdroot|sdrw|sdbytes|sderror) echo "$1 ok" ;;
    halt) echo "halted" ;;
    kernel) echo "panic: No root filesystem found!" ;;
    boot-a3000|boot-a3000-pmmu|fault-a3000|fault-a3000-pmmu) echo "halted" ;;
    rootfs) echo "rootfs ok: end of /etc/motd" ;;
    swap|mdswap) echo "swap ok" ;;
    libcrt0|libstring|libsys|libsetjmp|libsignal|libendian|libwait|libint64|libfp|libmem|libexecargs) echo "$1 ok" ;;
    uae-*) echo "$1 ok" ;;
    esac
}

for tool in ${CROSS}gcc ${CROSS}ld qemu-system-m68k; do
    command -v "$tool" >/dev/null || { echo "missing tool: $tool" >&2; exit 1; }
done
command -v gdb-multiarch >/dev/null || echo "warning: gdb-multiarch not found (debugging only)" >&2
${CROSS}gcc --version | head -1
qemu-system-m68k --version | head -1

# Run an ELF on QEMU; prints its console output and "qemu exit status N".
# Most tests spin forever after printing, so stop QEMU after a short timeout;
# the machdep tests and the kernel halt QEMU themselves.  stdin is /dev/null:
# timeout runs QEMU outside the terminal's foreground group, and QEMU setting
# tty modes on stdin would stop it with SIGTTOU.  A test that needs console
# input gets the file $input instead.
run_qemu() {
    rc=0
    timeout 5 qemu-system-m68k -M virt -cpu m68030 -m 16M -kernel "$@" \
        -nographic -serial stdio -monitor none <"${input:-/dev/null}" \
        2>/dev/null || rc=$?
    echo "qemu exit status $rc"
}

# Check the output of run_qemu against the expected string.  Tests that
# halt must also have stopped QEMU by themselves, with exit status 0.
check_result() {
    name=$1 result=$2 halts=$3
    want=$(expected "$name")
    [ -n "$want" ] || { echo "FAIL $name: no expected output in run.sh" >&2; return 1; }
    if [ -n "$verbose" ]; then
        echo "--- $name output"
        printf '%s\n' "$result" | tr -d '\r' | sed 's/^/  /'
    fi
    if [ -n "$halts" ]; then
        case "$result" in
        *"qemu exit status 0") ;;
        *) echo "FAIL $name: QEMU did not exit by itself: '$result'" >&2; return 1 ;;
        esac
    fi
    case "$result" in
    *"$want"*) echo "PASS $name" ;;
    *) echo "FAIL $name: expected '$want', got '$result'" >&2; return 1 ;;
    esac
}

board=$top/sys/m68k/virt-nommu
build_kernel() {
    klog=$out/kernel-build.log
    [ -z "$2" ] || klog=$out/$1-build.log
    kname=$1 kdir=${2:-$board}
    shift; [ $# = 0 ] || shift
    if ! make -C "$kdir" -j"$(nproc)" CROSS="$CROSS" "$@" unix.elf >"$klog" 2>&1; then
        echo "FAIL $kname: kernel build failed, see $klog" >&2
        tail -20 "$klog" >&2
        return 1
    fi
}

run_kernel() {
    build_kernel kernel || return 1
    check_result kernel "$(run_qemu "$board/unix.elf")" halts
}

# kernel-pmmu: QEMU's 68030 has no PMMU (D25), so the PMMU configuration is
# only built; boot-a3000-pmmu runs the model on WinUAE.  vm_bootstrap shows
# that pmap.c is the model linked in.
run_kernel_pmmu() {
    pmmu=$top/sys/m68k/virt-pmmu
    build_kernel kernel-pmmu "$pmmu" || return 1
    if ${CROSS}nm "$pmmu/unix.elf" | grep -q ' T vm_bootstrap$'; then
        echo "PASS kernel-pmmu"
    else
        echo "FAIL kernel-pmmu: the PMMU model is not linked in" >&2
        return 1
    fi
}

# kernel-a3000: the A3000 kernel builds (M9).  Its entry point is in the
# fast RAM (D73), after the loadbsd version word (D75), and the Paula
# serial driver is the console, and the sdroot service finds the root
# disk (D85).
run_kernel_a3000() {
    a3000=$top/sys/m68k/a3000-nommu
    build_kernel kernel-a3000 "$a3000" || return 1
    start=$(${CROSS}nm "$a3000/unix.elf" | awk '$3 == "_start" { print $1 }')
    if [ "$start" != 07000404 ]; then
        echo "FAIL kernel-a3000: _start at '$start', not 07000404" >&2
        return 1
    fi
    if ! ${CROSS}nm "$a3000/unix.elf" | grep -q ' T serputc$'; then
        echo "FAIL kernel-a3000: the Paula serial driver is not linked in" >&2
        return 1
    fi
    if ! ${CROSS}nm "$a3000/unix.elf" | grep -q ' T sdrootattach$'; then
        echo "FAIL kernel-a3000: the sdroot service is not linked in" >&2
        return 1
    fi
    echo "PASS kernel-a3000"
}

# kernel-a3000-pmmu: the A3000 PMMU configuration builds, with pmap.c as in
# kernel-pmmu.
run_kernel_a3000_pmmu() {
    a3000=$top/sys/m68k/a3000-030
    build_kernel kernel-a3000-pmmu "$a3000" || return 1
    if ${CROSS}nm "$a3000/unix.elf" | grep -q ' T vm_bootstrap$'; then
        echo "PASS kernel-a3000-pmmu"
    else
        echo "FAIL kernel-a3000-pmmu: the PMMU model is not linked in" >&2
        return 1
    fi
}

# fsutil_clean name image: a clean --check prints the five phase headers
# and the summary line only (its exit status is 0 even with errors).
fsutil_clean() {
    timeout 60 "$top/tools/fsutil/fsutil" --check --partition=1 "$2" >"$2.check" 2>&1 || true
    if [ "$(grep -cv -e '^\*\* Phase [1-5] - ' \
            -e '^[0-9]* files [0-9]* blocks [0-9]* free$' "$2.check")" != 0 ] ||
       [ "$(wc -l <"$2.check")" != 6 ]; then
        echo "FAIL $1: fsutil --check found errors:" >&2
        head -20 "$2.check" >&2
        return 1
    fi
}

# Root image tests.  prep_root builds the kernel, the tools and /sbin/init
# from source $2 (assembler or C, through elf2aout) in $d/root, and sets d
# and log; with $3 = libc, init is linked with src/crt0.o and src/libc.a,
# which it builds in place.  make_image makes $d/disk.img: an MBR, a 2 MB root and a 1 MB
# swap partition, extended to its full 1 + 3072 KB (fsutil writes only up
# to the root).  The root holds /dev/console, /sbin/init and the files of
# $d/root named by the manifest lines given.  boot_image boots it, expects
# a halt, and checks the image with fsutil afterwards; $2 is the kernel,
# the board's by default.
prep_root() {
    d=$out/$1 log=$out/$1-build.log
    rm -rf "$d" && mkdir -p "$d/root/sbin"
    build_kernel "$1" || return 1
    if [ "$3" = libc ]; then
        libc="-I$top/include" crt0=$top/src/crt0.o libs="-L$top/src -lm -lc"
    else
        libc= crt0= libs=
    fi
    if ! { make -C "$top/tools/fsutil" &&
           make -C "$top/tools/elf2aout" &&
           { [ -z "$crt0" ] || { make -C "$top/src/startup-m68k" &&
                                 make -C "$top/src/libc" &&
                                 make -C "$top/src/libm"; }; } &&
           ${CROSS}gcc $CFLAGS $libc -c "$here/$2" -o "$d/init.o" &&
           ${CROSS}ld -T "$out/elf32-m68k.lds" $crt0 "$d/init.o" $libs -o "$d/init.elf" &&
           "$top/tools/elf2aout/elf2aout" "$d/init.elf" "$d/root/sbin/init"; } >"$log" 2>&1; then
        echo "FAIL $1: build failed, see $log" >&2
        tail -20 "$log" >&2
        return 1
    fi
}
make_image() {
    name=$1; shift
    printf '%s\n' default 'owner 0' 'group 0' 'dirmode 0775' 'filemode 0664' \
        'dir /dev' 'dir /sbin' 'cdev /dev/console' 'major 0' 'minor 0' \
        "$@" 'file /sbin/init' 'mode 0700' >"$d/manifest"
    fsutil="timeout 60 $top/tools/fsutil/fsutil"
    { $fsutil --repartition=fs=2M:swap=1M "$d/disk.img" &&
      $fsutil --new --partition=1 --manifest="$d/manifest" "$d/disk.img" "$d/root" &&
      dd if=/dev/zero of="$d/disk.img" bs=1024 count=0 seek=3073 2>/dev/null; } >>"$log" 2>&1 ||
        { echo "FAIL $name: creating the image failed, see $log" >&2; return 1; }
}
boot_image() {
    check_result "$1" "$(run_qemu "${2:-$board/unix.elf}" \
        -drive file="$d/disk.img",if=none,format=raw,id=a -device virtio-blk-device,drive=a)" \
        halts || return 1
    fsutil_clean "$1" "$d/disk.img"
}

# rootfs: /sbin/init from rootinit.S, and /etc/motd: 100 filler lines and
# the expected line last, 6.5 KB, so the kernel reads it through an
# indirect block.
run_rootfs() {
    prep_root rootfs rootinit.S || return 1
    mkdir -p "$d/root/etc"
    { awk 'BEGIN { for (i = 1; i <= 100; i++) printf "filler line %03d %48s\n", i, "" }'
      expected rootfs; } >"$d/root/etc/motd"
    make_image rootfs 'dir /etc' 'file /etc/motd' || return 1
    boot_image rootfs
}

# libc tests: a C /sbin/init with crt0 and libc (libtest.h); libsys
# makes and removes a directory, so the image is checked afterwards too.
run_libc() {
    prep_root "$1" "$1.c" libc || return 1
    make_image "$1" || return 1
    boot_image "$1"
}

# The six patterns swapinit.c's first() and step() make, 16 bytes each,
# that are on the swap partition (the second MBR entry) of $d/disk.img.
swap_patterns() {
    set -- $(od -An -v -tu1 -j 470 -N 8 "$d/disk.img")
    dd if="$d/disk.img" of="$d/swap.part" bs=512 skip=$(($1 + 256 * $2 + 65536 * $3)) \
        count=$(($5 + 256 * $6 + 65536 * $7)) 2>/dev/null
    hex=$(od -An -v -tx1 "$d/swap.part" | tr -d ' \n')
    for p in 0 1; do
        for a in 0 1 2; do
            v=$((0x10 + 0x40 * p + 0x10 * a)) s=$((3 + 2 * (3 * p + a))) pat=
            for i in $(seq 16); do pat=$pat$(printf %02x $((v & 255))); v=$((v + s)); done
            case "$hex" in *"$pat"*) echo "$p/$a" ;; esac
        done
    done
}

# swap: /sbin/init from swapinit.c, a parent and a child that are swapped
# out and in at every turn, on a kernel relinked from the board's objects
# with swap on vd0b.  Afterwards all six patterns must be on vd0b.
run_swap() {
    prep_root swap swapinit.c || return 1
    printf '%s\n' '#include "sys/param.h"' '#include "sys/conf.h"' \
        'dev_t rootdev = makedev(0, 1);' 'dev_t dumpdev = makedev(0, 2);' \
        'dev_t swapdev = makedev(0, 2);' >"$d/swapvd.c"
    objs=$(printf 'objs:\n\t@echo $(SYSTEM_OBJ) vers.o\n' |
        make -s --no-print-directory -C "$board" -f Makefile -f - objs)
    if ! { ${CROSS}gcc $KCFLAGS -I"$board" -c "$d/swapvd.c" -o "$d/swapvd.o" &&
           (cd "$board" && ${CROSS}ld -m m68kelf -nostdlib -T kernel.lds \
               $objs "$d/swapvd.o" -o "$d/unix.elf"); } >>"$log" 2>&1; then
        echo "FAIL swap: relinking the kernel failed, see $log" >&2
        return 1
    fi
    make_image swap || return 1
    boot_image swap "$d/unix.elf" || return 1
    found=$(swap_patterns | wc -l)
    [ "$found" = 6 ] ||
        { echo "FAIL swap: $found of 6 patterns on the swap partition" >&2; return 1; }
}

# mdswap: the same on the board kernel, which swaps on md0 (D41); vd0b
# must stay free of the patterns.
run_mdswap() {
    prep_root mdswap swapinit.c || return 1
    make_image mdswap || return 1
    boot_image mdswap || return 1
    found=$(swap_patterns | wc -l)
    [ "$found" = 0 ] ||
        { echo "FAIL mdswap: $found of 6 patterns on vd0b" >&2; return 1; }
}

# The vd test disks (vdstub.h): every sector holds 64 lines "%07d\n" of
# its number.  Disk A (2048 sectors) has an MBR in sector 0 with two
# partitions, 64+512 and 576+256 sectors; disk B (1024 sectors) has none.
# blkdebug fails reads of disk A's sector 2000 with EIO.
pattern() {
    awk -v from="$1" -v to="$2" 'BEGIN {
        for (n = from; n < to; n++) for (i = 0; i < 64; i++) printf "%07d\n", n }'
}
# A 16-byte MBR entry: type, start, size (start and size < 65536).
mbr_entry() {
    printf '\0\0\0\0\'"$(printf %o "$1")"'\0\0\0'
    for v in "$2" "$3"; do
        printf '\'"$(printf %o $((v % 256)))"'\'"$(printf %o $((v / 256)))"'\0\0'
    done
}
make_disks() {
    [ -f "$out/diskb.img" ] && return
    { head -c 446 /dev/zero; mbr_entry 183 64 512; mbr_entry 184 576 256
      head -c 32 /dev/zero; printf '\125\252'; pattern 1 2048; } >"$out/diska.img"
    pattern 0 1024 >"$out/diskb.img"
    printf '[inject-error]\nevent = "read_aio"\nerrno = "5"\nsector = "2000"\n' \
        >"$out/diska.dbg"
}

# elf2aout: convert aoutprog.S, linked as a program, and check the header
# against the section headers (text runs up to the data, gap included)
# and the image against objcopy's.  An object file and, with header bytes
# patched, a little-endian, a non-m68k and a shared-object ELF are refused.
run_elf2aout() {
    log=$out/elf2aout.log d=$out/elf2aout
    rm -rf "$d" && mkdir -p "$d"
    e2a=$top/tools/elf2aout/elf2aout
    if ! { make -C "$top/tools/elf2aout" &&
           ${CROSS}gcc $CFLAGS -c "$here/aoutprog.S" -o "$d/prog.o" &&
           ${CROSS}ld -T "$out/elf32-m68k.lds" "$d/prog.o" -o "$d/prog.elf" &&
           ${CROSS}objcopy -O binary "$d/prog.elf" "$d/prog.bin"; } >"$log" 2>&1; then
        echo "FAIL elf2aout: build failed, see $log" >&2
        tail -20 "$log" >&2
        return 1
    fi
    "$e2a" "$d/prog.elf" "$d/prog" >>"$log" 2>&1 ||
        { echo "FAIL elf2aout: conversion failed, see $log" >&2; return 1; }
    # Address and end of a section, from objdump -h.
    sect() { ${CROSS}objdump -h "$d/prog.elf" |
        awk -v s="$1" '$2 == s { printf "0x%s 0x%s\n", $4, $3 }'; }
    set -- $(sect .text); text=$1
    set -- $(sect .data); data=$1 edata=$(($1 + $2))
    set -- $(sect .bss); end=$(($1 + $2))
    entry=0x$(${CROSS}nm "$d/prog.elf" | awk '$3 == "_start" { print $1 }')
    want=$(printf '%08x' 0407 $((data - text)) $((edata - data)) \
        $((end - edata)) 0 0 0 $entry)
    got=$(od -An -tx1 -N32 "$d/prog" | tr -d ' \n')
    [ "$got" = "$want" ] ||
        { echo "FAIL elf2aout: header $got, expected $want" >&2; return 1; }
    tail -c +33 "$d/prog" | cmp -s "$d/prog.bin" - ||
        { echo "FAIL elf2aout: image differs from objcopy -O binary" >&2; return 1; }
    patch() { cp "$d/prog.elf" "$d/$1.elf"; printf "$3" |
        dd of="$d/$1.elf" bs=1 seek=$2 conv=notrunc 2>/dev/null; }
    patch little 5 '\001'
    patch mips 18 '\000\010'
    patch shared 16 '\000\003'
    for f in prog.o little.elf mips.elf shared.elf; do
        if "$e2a" "$d/$f" "$d/bad" >>"$log" 2>&1; then
            echo "FAIL elf2aout: $f was converted" >&2; return 1
        fi
    done
    rm -rf "$d"
    echo "PASS elf2aout"
}

# fsutil: a 100 MB root partition holding a directory of 60 files, a
# 3 MB file and a 66 MB file whose blocks go past 65535.  --add names the
# file in the image by the path it is given, so it runs in $d.
run_fsutil() {
    log=$out/fsutil.log d=$out/fsutil
    rm -rf "$d" && mkdir -p "$d/src/etc/sub"
    if ! make -C "$top/tools/fsutil" >"$log" 2>&1 ||
       ! ${HOSTCC:-cc} -O -Wall -Werror -o "$d/bsdread" "$here/bsdread.c" >>"$log" 2>&1; then
        echo "FAIL fsutil: build failed, see $log" >&2
        tail -20 "$log" >&2
        return 1
    fi
    # A byte-order bug can make fsutil loop, so every step has a time limit.
    fsutil="timeout 60 $top/tools/fsutil/fsutil"
    echo hello >"$d/src/etc/motd"
    for i in $(seq 1 60); do echo $i >"$d/src/etc/sub/file$i"; done
    head -c 3000000 /dev/urandom >"$d/src/big"
    head -c 66000000 /dev/urandom >"$d/huge"
    { $fsutil --repartition=fs=100M:swap=2M "$d/disk.img" &&
      $fsutil --new --partition=1 "$d/disk.img" "$d/src" &&
      (cd "$d" && $fsutil --add --partition=1 disk.img huge); } >>"$log" 2>&1 ||
        { echo "FAIL fsutil: creating the image failed, see $log" >&2; return 1; }
    fsutil_clean fsutil "$d/disk.img" || return 1
    r="timeout 60 $d/bsdread"
    $r "$d/disk.img" /huge >"$d/huge.out" 2>"$d/huge.err" &&
        cmp -s "$d/huge" "$d/huge.out" ||
        { echo "FAIL fsutil: /huge read back differs" >&2; return 1; }
    max=$(awk '/^maxblk/ { print $2 }' "$d/huge.err")
    [ "${max:-0}" -gt 65535 ] ||
        { echo "FAIL fsutil: /huge ends at block $max, not past 65535" >&2; return 1; }
    $r "$d/disk.img" /big 2>/dev/null | cmp -s "$d/src/big" - ||
        { echo "FAIL fsutil: /big read back differs" >&2; return 1; }
    got=$($r "$d/disk.img" /../lost+found/../etc/sub/file60 2>/dev/null) || true
    [ "$got" = 60 ] ||
        { echo "FAIL fsutil: /../lost+found/../etc/sub/file60 gave '$got'" >&2; return 1; }
    rm -rf "$d"
    echo "PASS fsutil"
}

# fontgen: regenerate the font C files into $out with the commands of
# sys/m68k/cons/fonts/Makefile and compare them with the committed ones.
run_fontgen() {
    d=$out/fontgen fonts=$top/sys/m68k/cons/fonts
    rm -rf "$d" && mkdir -p "$d"
    for f in "spleen8x16 spleen-8x16 decgraphics8x16" "font8x8 font8x8 decgraphics8x8"; do
        set -- $f
        (cd "$fonts" && awk -v name=$1 -f bdf2font.awk $2.bdf $3.bdf) >"$d/$1.c" 2>"$d/$1.err" ||
            { echo "FAIL fontgen: bdf2font.awk failed on $2.bdf:" >&2; cat "$d/$1.err" >&2; return 1; }
        cmp -s "$d/$1.c" "$fonts/$1.c" ||
            { echo "FAIL fontgen: $1.c is not what bdf2font.awk makes, run make in $fonts" >&2; return 1; }
    done
    rm -rf "$d"
    echo "PASS fontgen"
}

# run_hostc name sources...: build the host test $here/name.c with the
# given sources and run it; it prints "name ok" on success.
run_hostc() {
    name=$1 log=$out/$1.log
    shift
    if ! ${HOSTCC:-cc} -O2 -Wall -Werror -o "$out/$name" "$here/$name.c" "$@" >"$log" 2>&1; then
        echo "FAIL $name: build failed, see $log" >&2
        tail -20 "$log" >&2
        return 1
    fi
    if ! timeout 60 "$out/$name" >>"$log" 2>&1 || ! grep -q "^$name ok" "$log"; then
        echo "FAIL $name: see $log" >&2
        tail -5 "$log" >&2
        return 1
    fi
    echo "PASS $name"
}

# Run one build step, logging to $log.  run_test is called in an || list,
# where set -e does not apply, so failures are recorded in $buildfail.
build() {
    "$@" >>"$log" 2>&1 || buildfail=yes
}

# userland: the top-level make builds the tools, kernel and userland,
# installs them into the tree and makes sdcard.img (D45).  fsutil only
# warns about a missing manifest file, so any warning fails the test; a
# copy of the image must then pass fsutil --check.
run_userland() {
    log=$out/userland.log
    if ! make -C "$top" -j"$(nproc 2>/dev/null || echo 2)" >"$log" 2>&1; then
        echo "FAIL userland: make failed, see $log" >&2
        grep -E ': error:|Error [0-9]' "$log" | head -20 >&2
        return 1
    fi
    # fsutil's perror() alone on a line, not other tools' messages (groff)
    nofile='^[^ :]+: No such file or directory$'
    if grep -Eq "$nofile" "$log"; then
        echo "FAIL userland: rootfs.manifest names files that were not installed:" >&2
        grep -E "$nofile" "$log" | head -20 >&2
        return 1
    fi
    cp "$top/sdcard.img" "$out/userland.img"
    fsutil_clean userland "$out/userland.img" || return 1
    echo "PASS userland"
}

# run_console name: boot the real sdcard.img (D47) through init, rc, getty and
# login, log in as root, type the commands in name.cmds one per line and check
# that every line of name.expect appears in the console output, then halt and
# check the filesystem.  Used by $t (D47) and basic (D48).  Each command ends with "echo @@N@", and the
# next one is typed only after that marker has come back.
run_console() {
    t=$1
    d=$out/$t log=$out/$t.log
    rm -rf "$d" && mkdir -p "$d"
    if ! make -C "$top" -j"$(nproc 2>/dev/null || echo 2)" >"$log" 2>&1; then
        echo "FAIL $t: make failed, see $log" >&2
        return 1
    fi
    cp "$top/sdcard.img" "$d/disk.img" && truncate -s 220M "$d/disk.img"
    mkfifo "$d/in"
    timeout 300 qemu-system-m68k -M virt -cpu m68030 -m 16M -kernel "$board/unix.elf" \
        -nographic -serial stdio -monitor none \
        -drive file="$d/disk.img",if=none,format=raw,id=a -device virtio-blk-device,drive=a \
        <"$d/in" >"$d/console" 2>/dev/null &
    qpid=$!
    exec 3>"$d/in"
    # wait_for pattern seconds: poll the console output for a line.
    wait_for() {
        i=0
        while [ $i -lt $(($2 * 5)) ]; do
            tr -d '\r' <"$d/console" | grep -q -- "$1" && return 0
            kill -0 $qpid 2>/dev/null || return 1
            sleep 0.2; i=$((i + 1))
        done
        return 1
    }
    ok=1 n=0
    if wait_for 'login: $' 120; then
        printf 'root\r' >&3
        wait_for '^Password:' 10 && printf '\r' >&3
        wait_for '^Welcome to RetroBSD' 10 || ok=
    else
        ok=
    fi
    if [ -n "$ok" ]; then
        while IFS= read -r cmd; do
            case "$cmd" in
            ''|'#'*) continue ;;
            '@send '*) printf '%s\r' "${cmd#@send }" >&3; continue ;;
            '@wait '*) wait_for "${cmd#@wait }" 60 && continue
                echo "FAIL $t: no line matching: ${cmd#@wait }" >&2; ok=; break ;;
            esac
            n=$((n + 1))
            printf '%s; echo @@%s@\r' "$cmd" $n >&3
            wait_for "^@@$n@" 30 || { echo "FAIL $t: no prompt after: $cmd" >&2; ok=; break; }
        done <"$here/$t.cmds"
    fi
    [ -n "$ok" ] && printf 'sync; halt\r' >&3
    exec 3>&-
    wait $qpid; rc=$?
    tr -d '\r' <"$d/console" >"$d/console.txt"
    [ -n "$verbose" ] && { echo "--- $t output"; sed 's/^/  /' "$d/console.txt"; }
    [ -n "$ok" ] || { echo "FAIL $t: see $d/console.txt" >&2; tail -5 "$d/console.txt" >&2; return 1; }
    [ $rc = 0 ] || { echo "FAIL $t: QEMU exit status $rc, see $d/console.txt" >&2; return 1; }
    sed -e "s/@PASSWD_LINES@/$(wc -l <"$top/etc/passwd" | tr -d ' ')/" \
        -e "s/@BASIC_WORD0@/$(od -An -tu4 -j32 -N4 --endian=big "$top/bin/basic" | tr -d ' ')/" \
        "$here/$t.expect" |
    while IFS= read -r want; do
        case "$want" in ''|'#'*) continue ;; esac
        grep -qFx -- "$want" "$d/console.txt" || echo "FAIL $t: no line '$want'"
    done >"$d/missing"
    [ -s "$d/missing" ] && { cat "$d/missing" >&2; echo "see $d/console.txt" >&2; return 1; }
    fsutil_clean $t "$d/disk.img" || return 1
    echo "PASS $t"
}

# WinUAE tests (D62, D71): each test is built as a 512 KB Kickstart ROM and
# runs in its own headless WinUAE (SDL's dummy drivers, no display).  It
# sends its result to the serial port, which WinUAE writes to a file, and
# ends WinUAE with uaelib ExitEmu.  UAE_DEBUG=1 builds the test to wait at
# its first instruction and runs WinUAE with its GDB stub on UAE_GDB_PORT
# (default 23456) and no time limit; attach with the printed GDB command.
uae_port=${UAE_GDB_PORT:-23456}
run_uae() {
    name=$1 src=${1#uae-}
    command -v winuae >/dev/null || { echo "SKIP $name: winuae not found"; return 0; }
    # uae-kbd and uae-kbdreset type through WinUAE's GDB stub (D89, D96).
    manual= typed=
    case $src in kbd|kbdreset) typed=1 ;; esac
    [ "$src" = kbd ] && [ -n "$UAE_KBD_MANUAL" ] && manual=1
    [ -n "$typed" ] && [ -z "$UAE_DEBUG$manual" ] && ! command -v gdb-multiarch >/dev/null &&
        { echo "SKIP $name: gdb-multiarch not found"; return 0; }
    cfg=a1200 rtarea=0xf00000
    # The A3000's SCSI DMA moves the UAE boot ROM (WinUAE check_boot_rom).
    [ "$src" = buserr ] && cfg=a3000 rtarea=0xef0000
    # uae-cache and uae-ttci: the A3000's fast RAM (D99).
    case $src in cache|ttci) cfg=a3000 rtarea=0xef0000 ;; esac
    ucflags="-DRTAREA=$rtarea"
    kflags=
    # The PMMU tests (M12) run the kernel's mmu030.S with its headers, on
    # the A3000, whose Fat Gary gives uae-mmufault a bus timeout.
    case $src in mmu|mmutt|mmufault|moves)
        cfg=a3000 rtarea=0xef0000 kflags="-DKERNEL -I$out/inc"
        ucflags="$ucflags $kflags" ;;
    esac
    # uae-moves reads u_onfault in the A3000's struct user (sys/param.h).
    [ "$src" = moves ] && ucflags="$ucflags -DA3000"
    [ -n "$UAE_DEBUG" ] && ucflags="$ucflags -DUAE_DEBUG"
    [ -n "$manual" ] && ucflags="$ucflags -DKBD_MANUAL"
    # Kernel sources a test runs, from sys/m68k (uae-blit: D88, uae-kbd: D89,
    # uae-kbdreset: D96).
    ksrc=
    [ "$src" = blit ] && ksrc="amiga/amiblit.c cons/planar.c cons/fonts/font8x8.c
        cons/fonts/spleen8x16.c"
    [ -n "$typed" ] && ksrc=amiga/amikbd.c
    case $src in mmu|mmutt|mmufault) ksrc=mmu030.S ;; moves) ksrc="mmu030.S copy030.S" ;; esac
    log=$out/$name-build.log buildfail= objs=
    rm -f "$log" "$out/$name.elf" "$out/$name.rom"
    for f in crt.S uae.c $src.c; do
        build ${CROSS}gcc $CFLAGS $ucflags -c "$here/uae/$f" -o "$out/$name-${f%.*}.o"
        objs="$objs $out/$name-${f%.*}.o"
    done
    for f in $ksrc; do
        o=$out/$name-k-$(basename "${f%.*}").o
        build ${CROSS}gcc $CFLAGS $kflags -c "$top/sys/m68k/$f" -o "$o"
        objs="$objs $o"
    done
    [ -z "$buildfail" ] && build ${CROSS}ld -T "$here/uae/uae.ld" $objs -o "$out/$name.elf"
    [ -z "$buildfail" ] && build ${CROSS}objcopy -O binary --pad-to 0x1000000 \
        "$out/$name.elf" "$out/$name.rom"
    if [ -n "$buildfail" ]; then
        echo "FAIL $name: build failed, see $log" >&2
        tail -20 "$log" >&2
        return 1
    fi
    serial=$out/$name-serial.txt
    rm -f "$serial"
    sed -e "s|@ROM@|$out/$name.rom|" -e "s|@SERIAL@|$serial|" \
        "$here/uae/$cfg.uae" >"$out/$name.uae"
    [ "$src" = kbdreset ] && echo resetwarning=true >>"$out/$name.uae"
    # WinUAE emulates the 68030 data cache only with the indirect UAE
    # board when its boot ROM is in (main.cpp fixup_cpu), as for ExitEmu.
    case $src in cache|ttci) printf '%s\n' cpu_data_cache=true \
        uaeboard=full+indirect a3000mem_size=16 >>"$out/$name.uae" ;; esac
    limit="timeout -s INT -k 5 30"
    if [ -n "$UAE_DEBUG" ]; then
        printf 'debugging_features=gdbserver\ngdb_port=%s\n' $uae_port >>"$out/$name.uae"
        limit=
        echo "$name waits at go: gdb-multiarch -ex 'set architecture m68k:68030'" \
            "-ex 'file $out/$name.elf' -ex 'target remote 127.0.0.1:$uae_port'" \
            "-ex 'set \$pc = go + 2'"
    fi
    keys=
    if [ "$src" = kbd ] && [ -z "$UAE_DEBUG$manual" ]; then
        printf 'debugging_features=gdbserver\ngdb_port=%s\n' $uae_port >>"$out/$name.uae"
        # Steps "frames kind port code value" in hex; kind 0 is the
        # keyboard, value 1 down and 0 up; Caps Lock too sends both,
        # where the keyboard sends one code a press.  The stub plays them
        # only while GDB stays connected: GDB continues until WinUAE ends.
        keys="32 0 0 20 1;5 0 0 20 0;5 0 0 60 1;5 0 0 35 1;5 0 0 35 0;5 0 0 60 0"
        keys="$keys;5 0 0 62 1;5 0 0 62 0;5 0 0 46 1;5 0 0 46 0"
    fi
    if [ "$src" = kbdreset ] && [ -z "$UAE_DEBUG" ]; then
        printf 'debugging_features=gdbserver\ngdb_port=%s\n' $uae_port >>"$out/$name.uae"
        # Ctrl, Left Amiga, Right Amiga held for 40 frames: the reset
        # warning starts with the third, and ends while the test holds KDAT.
        keys="32 0 0 63 1;5 0 0 66 1;5 0 0 67 1;28 0 0 67 0;1 0 0 66 0;1 0 0 63 0"
    fi
    if [ -n "$manual" ]; then
        # A window to type in; the codes show here as they come.
        : >"$serial"
        (cd "$out" && exec winuae -f "$name.uae" >"$name-uae.log" 2>&1 </dev/null) &
        uaepid=$!
        tail -f "$serial" --pid=$uaepid
        wait $uaepid
        grep -q "uae-kbd manual done" "$serial" && { echo "DONE $name"; return 0; }
        echo "FAIL $name: WinUAE ended before Esc, see $out/$name-uae.log" >&2
        return 1
    fi
    (cd "$out" && exec env -u DISPLAY -u WAYLAND_DISPLAY QT_QPA_PLATFORM=offscreen \
        SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        $limit winuae -f "$name.uae" >"$name-uae.log" 2>&1 </dev/null) &
    uaepid=$!
    if [ -n "$keys" ]; then
        for i in 1 2 3 4 5 6 7 8 9 10; do
            sleep 1
            timeout 25 gdb-multiarch -batch -ex 'set architecture m68k:68030' \
                -ex 'set endian big' -ex "target remote 127.0.0.1:$uae_port" \
                -ex "monitor input sequence $keys" -ex continue \
                >"$out/$name-gdb.log" 2>&1 </dev/null
            grep -q "could not connect\|Connection refused" "$out/$name-gdb.log" || break
        done
    fi
    # With the indirect UAE board, uaelib needs the board configured, which
    # a ROM test does not do, so ExitEmu cannot work: stop WinUAE once the
    # result line is out.
    case $src in cache|ttci)
        while kill -0 $uaepid 2>/dev/null; do
            [ -s "$serial" ] && [ "$(wc -l <"$serial")" -ge 1 ] &&
                { sleep 1; kill -INT $uaepid; break; }
            sleep 1
        done ;;
    esac
    wait $uaepid
    result=$(head -1 "$serial" 2>/dev/null)
    # A known WinUAE bug (uae-fpuentry D98, uae-ttci D99) is not a failure
    # of ours.
    case $result in
    "$name known bug: "*) echo "SKIP $name: ${result#"$name "}"; return 0 ;;
    esac
    check_result "$name" "${result:-nothing on the serial port, see $out/$name-uae.log}"
}

# The A3000 tests boot-a3000 and fault-a3000 boot the A3000 kernel from
# AmigaOS through loadbsd (D75) to multi-user from the SCSI disk (D78,
# D85).  WinUAE's serial port is a TCP socket, on which uae/serial.py logs
# in and runs $name.cmds.  WinUAE does not stop by itself: stop it once
# serial.py is done.  UAE_SERIAL_PORT (default 23457) is the TCP port.
#
# a3000_prepare: skip without WinUAE and the local files (sets skipped),
# make a3000, the boot disk and $out/$name-scsi.img, a copy of the board's
# disk.img, which the test may add files to.
a3000_prepare() {
    skipped=yes
    rom="$top/docs/roms/Kickstart 3.1 (40.055) (A3000) (Commodore) (1993).rom"
    template=$top/docs/disks/loadbsd_template.hdf
    command -v winuae >/dev/null || { echo "SKIP $name: winuae not found"; return 0; }
    command -v xdftool >/dev/null || { echo "SKIP $name: xdftool not found"; return 0; }
    command -v python3 >/dev/null || { echo "SKIP $name: python3 not found"; return 0; }
    [ -f "$rom" ] || { echo "SKIP $name: no A3000 Kickstart in docs/roms"; return 0; }
    [ -f "$template" ] || { echo "SKIP $name: no docs/disks/loadbsd_template.hdf"; return 0; }
    skipped=
    a3000=$top/sys/m68k/${kconf:-a3000-nommu}
    log=$out/$name-build.log
    if ! make -C "$top" -j"$(nproc)" CROSS="$CROSS" a3000 >"$log" 2>&1; then
        echo "FAIL $name: make a3000 failed, see $log" >&2
        tail -20 "$log" >&2
        return 1
    fi
    hdf=$out/$name.hdf serial=$out/$name-serial.txt port=${UAE_SERIAL_PORT:-23457}
    rm -f "$serial"
    # loadbsd -v copies the console, the screen, to the serial port (D92).
    if ! "$top/tools/mkbootdisk.sh" -l -v "$a3000/kernel.img" "$hdf" >"$out/$name-disk.log" 2>&1; then
        echo "FAIL $name: no boot disk, see $out/$name-disk.log" >&2
        return 1
    fi
    cp "$top/build/a3000/disk.img" "$out/$name-scsi.img"
}

# a3000_run: boot and run $name.cmds; the console in $out/$name-console.txt.
a3000_run() {
    sed -e "s|@ROM@|$rom|" -e "s|@HDF@|$hdf|" -e "s|@SCSI@|$out/$name-scsi.img|" \
        -e "s|@PORT@|$port|" "$here/uae/a3000-boot.uae" >"$out/$name.uae"
    # serial.py types at the screen's login through the GDB stub (@keys, D92).
    printf 'debugging_features=gdbserver\ngdb_port=%s\n' $uae_port >>"$out/$name.uae"
    # WinUAE's RP5C01 reads the host's local time: make that UTC (D80).
    (cd "$out" && exec env -u DISPLAY -u WAYLAND_DISPLAY QT_QPA_PLATFORM=offscreen \
        SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy TZ=UTC \
        timeout -s INT -k 5 300 winuae -f "$name.uae" >"$name-uae.log" 2>&1 </dev/null) &
    uae=$!
    python3 "$here/uae/serial.py" $port "$serial" "$here/${script:-$name}.cmds" $uae_port \
        2>"$out/$name-driver.txt"
    driver=$?
    kill -INT $uae 2>/dev/null || true
    wait $uae 2>/dev/null || true
    tr -d '\r' <"$serial" >"$out/$name-console.txt" 2>/dev/null
    if [ $driver != 0 ]; then
        echo "FAIL $name: $(cat "$out/$name-driver.txt"), see $out/$name-console.txt" >&2
        tail -5 "$out/$name-console.txt" >&2
        return 1
    fi
    grep -q "Adding SCSI HD 'scsi_a3000' unit 1" "$out/$name-uae.log" || {
        echo "FAIL $name: WinUAE added no SCSI disk, see $out/$name-uae.log" >&2
        return 1
    }
}

# a3000_expect: every line of $name.expect is a whole line of the console.
a3000_expect() {
    grep -v '^#' "$here/${script:-$name}.expect" | while IFS= read -r want; do
        [ -z "$want" ] || grep -qFx -- "$want" "$out/$name-console.txt" ||
            echo "FAIL $name: no line '$want'"
    done >"$out/$name-missing"
    [ -s "$out/$name-missing" ] && { cat "$out/$name-missing" >&2; return 1; }
    return 0
}

# boot-a3000: the board's hardware and the userland on it.
# boot-a3000-pmmu: the same on the PMMU kernel, a3000-030, which runs
# with translation on (D102).
run_boot_a3000() {
    name=$1 kconf= script=
    [ $name = boot-a3000-pmmu ] && kconf=a3000-030 script=boot-a3000
    a3000_prepare || return 1
    [ -n "$skipped" ] && return 0
    a3000_run || return 1
    result=$(tr '\n' ' ' <"$out/$name-console.txt")
    # The PMMU kernel: translation on (D102), the fast RAM outside the
    # kernel region in the page pool (D106), swap on sd0b (D103) and the
    # 8 MB window with its 32 MB of swap (D107).
    if [ -n "$kconf" ]; then
        for want in "pmmu: TC 82c08660, TT0 07008143, TT1 00008543, 4096-byte pages, u at fefff000" \
                "pmmu: page pool 15872 kbytes" "swap dev  = (2,2)" \
                "swap size = 32768 kbytes" "user mem  = 8192 kbytes"; do
            grep -qFx "$want" "$out/$name-console.txt" && continue
            echo "FAIL $name: no line '$want'" >&2
            return 1
        done
    fi
    case "$result" in
    *"Amiga 3000, 16384 kbytes of RAM at 07000000"*) ;;
    *) echo "FAIL $name: no A3000 cpu line with 16 MB from loadbsd" >&2; return 1 ;;
    esac
    case "$result" in
    *"gary: bus error on timeout"*) ;;
    *) echo "FAIL $name: badaddr() got no bus error from Fat Gary" >&2; return 1 ;;
    esac
    case "$result" in
    *"clock: CIA-B timer A, 200 Hz from 709379 Hz E clock"*) ;;
    *) echo "FAIL $name: no CIA clock line with loadbsd's PAL E clock" >&2; return 1 ;;
    esac
    case "$result" in
    *"WARNING: RTC behind"*) echo "FAIL $name: inittodr() did not take the RP5C01 time" >&2; return 1 ;;
    esac
    # The time read from the RP5C01 at boot, against host time: the rtc
    # line comes a few seconds into the commands.
    rtc=$(sed -n 's/^rtc //p' "$out/$name-console.txt")
    skew=$(( $(date +%s) - $(date -u -d "${rtc:-1970-01-01}" +%s 2>/dev/null || echo 0) ))
    if [ $skew -lt -5 ] || [ $skew -gt 180 ]; then
        echo "FAIL $name: RTC time '$rtc' is ${skew}s from host time" >&2
        return 1
    fi
    a3000_expect || return 1
    # SCSI (D84): sd0 was probed through the WD33C93 and is the root (D85),
    # and the file written on it by boot-a3000.cmds is on the image, intact,
    # in a clean file system after the halt.
    grep -q '^sd0 at ahsc0 target 1 unit 0: .* 237569 kbytes$' "$out/$name-console.txt" || {
        echo "FAIL $name: no sd0 on ahsc0 target 1 with the 232 MB disk.img" >&2
        return 1
    }
    grep -q '^root dev  = (2,1)$' "$out/$name-console.txt" || {
        echo "FAIL $name: the root is not sd0a, (2,1)" >&2
        return 1
    }
    fsutil_clean "$name" "$out/$name-scsi.img" || return 1
    rm -rf "$out/$name-sd" && mkdir "$out/$name-sd"
    (cd "$out/$name-sd" && timeout 60 "$top/tools/fsutil/fsutil" --extract --partition=1 \
        "$out/$name-scsi.img") >/dev/null 2>&1
    awk 'BEGIN { for (i = 1; i <= 2000; i++) print "row", i }' >"$out/$name-sdtest"
    cmp -s "$out/$name-sdtest" "$out/$name-sd/tmp/sdtest" || {
        echo "FAIL $name: /tmp/sdtest on sd0a differs from what boot-a3000.cmds wrote" >&2
        return 1
    }
    check_result "$name" "$result"
}

# fault-a3000: the kernel's fault handling on the 68030 and 68881 (D98),
# faulttest.c and swapbig.c added to the root of the copy of disk.img.
# fault-a3000-pmmu: the same on the PMMU kernel, with its own command list
# (D106), which also runs the swap checks (D109).
run_fault_a3000() {
    name=$1 kconf= script=
    [ $name = fault-a3000-pmmu ] && kconf=a3000-030
    a3000_prepare || return 1
    [ -n "$skipped" ] && return 0
    tree=$top/build/a3000/src
    rm -rf "$out/$name-files" && mkdir "$out/$name-files"
    log=$out/$name-build.log buildfail=
    # swapbig's 7.5 MB bss needs the PMMU kernel's 8 MB window.
    build ${CROSS}cpp -P -undef -nostdinc -I"$top/include" -DA3000 -DPMMU_68030 \
        "$top/src/elf32-m68k.ld" -o "$out/$name-pmmu.lds"
    for prog in faulttest swapbig; do
        lds=$tree/elf32-m68k.lds
        [ $prog = swapbig ] && lds=$out/$name-pmmu.lds
        [ -z "$buildfail" ] && build ${CROSS}gcc $CFLAGS -I"$top/include" -DA3000 \
            -c "$here/$prog.c" -o "$out/$name-$prog.o"
        [ -z "$buildfail" ] && build ${CROSS}ld --nmagic -T "$lds" \
            "$tree/crt0.o" "$out/$name-$prog.o" -L"$tree" -lc -o "$out/$name-$prog.elf"
        [ -z "$buildfail" ] && build "$top/tools/elf2aout/elf2aout" \
            "$out/$name-$prog.elf" "$out/$name-files/$prog"
        [ -z "$buildfail" ] && (cd "$out/$name-files" && "$top/tools/fsutil/fsutil" \
            --add --partition=1 "$out/$name-scsi.img" $prog >>"$log" 2>&1) || buildfail=yes
    done
    if [ -n "$buildfail" ]; then
        echo "FAIL $name: build failed, see $log" >&2
        tail -20 "$log" >&2
        return 1
    fi
    a3000_run || return 1
    grep '^FAIL' "$out/$name-console.txt" >&2 && return 1
    a3000_expect || return 1
    check_result "$name" "$(tr '\n' ' ' <"$out/$name-console.txt")"
}

run_test() {
    name=$1
    case $name in uae-*) run_uae $name; return ;; esac
    [ "$name" = kernel ] && { run_kernel; return; }
    [ "$name" = kernel-pmmu ] && { run_kernel_pmmu; return; }
    [ "$name" = kernel-a3000 ] && { run_kernel_a3000; return; }
    [ "$name" = kernel-a3000-pmmu ] && { run_kernel_a3000_pmmu; return; }
    case $name in boot-a3000|boot-a3000-pmmu) run_boot_a3000 $name; return ;; esac
    case $name in fault-a3000|fault-a3000-pmmu) run_fault_a3000 $name; return ;; esac
    [ "$name" = elf2aout ] && { run_elf2aout; return; }
    [ "$name" = fsutil ] && { run_fsutil; return; }
    [ "$name" = fontgen ] && { run_fontgen; return; }
    cons=$top/sys/m68k/cons
    [ "$name" = font ] && { run_hostc font "$cons/fonts/font8x8.c" "$cons/fonts/spleen8x16.c"; return; }
    [ "$name" = planar ] && { run_hostc planar "$cons/planar.c" \
        "$cons/fonts/font8x8.c" "$cons/fonts/spleen8x16.c"; return; }
    [ "$name" = rootfs ] && { run_rootfs; return; }
    [ "$name" = swap ] && { run_swap; return; }
    [ "$name" = mdswap ] && { run_mdswap; return; }
    [ "$name" = userland ] && { run_userland; return; }
    case $name in userland-e2e|basic) run_console $name; return ;; esac
    case $name in libcrt0|libstring|libsys|libsetjmp|libsignal|libendian|libwait|libint64|libfp|libmem|libexecargs) run_libc $name; return ;; esac
    log=$out/$name-build.log buildfail=
    rm -f "$log" "$out/$name.elf"
    # Tests from startup on use the kernel's own startup code and memory map.
    machdep="bootinfo kstring useraddr udelay splraise halt swtch fpswtch mdio swapcount pagepool ptebuild ptefree itevterm itekbd itekbdmap itekbdrep"
    traps="ktrap uill upriv utrace udivz buserr konfault ksfault ufpe fpbiu tick callout calloutipl todr settodr clocksubr \
        sysargs sysret sysrestart nosys msec execstack execclear pipe2 ptrace \
        sigframe sigreturn sigfpu sigfault uentry icode ttyrx ttyrxopen intrnest \
        consdev errmsg nlist vdprobe vdread vdwrite vdpart vdbytes \
        scsiprobe sdpart sdroot sdrw sdbytes sderror"
    class=plain
    case " startup cacr $machdep $traps " in *" $name "*) class=startup ;; esac
    case " $machdep " in *" $name "*) class=machdep ;; esac
    case " $traps " in *" $name "*) class=trap ;; esac
    cflags=$CFLAGS
    objs="$out/$name-crt.o $out/$name.o"
    if [ $class = plain ]; then
        crt=$here/crt.S; ld=$here/l.ld
    else
        crt=$top/sys/m68k/startup.S; ld=$out/kernel.lds
        build ${CROSS}gcc $KCFLAGS -c "$top/sys/m68k/locore.S" -o "$out/locore.o"
        objs="$objs $out/locore.o"
    fi
    if [ $class = machdep ] || [ $class = trap ]; then
        cflags="$KCFLAGS"
        case $name in ttyrx|ttyrxopen|intrnest)
            cflags="$cflags -DGFTTY_ENABLED -DCONS_MAJOR=UART_MAJOR -DCONS_MINOR=0" ;;
        consdev|errmsg|nlist)
            cflags="$cflags -DCONS_MAJOR=UART_MAJOR -DCONS_MINOR=0" ;;
        vd*)
            cflags="$cflags -DVD_ENABLED" ;;
        sdroot)
            cflags="$cflags -DSD_ENABLED -DSDROOT_ENABLED" ;;
        scsi*|sd*)
            cflags="$cflags -DSD_ENABLED" ;;
        ite*)
            cflags="$cflags -DITE_ENABLED -I$top/sys/m68k/vterm/shim -I$top/sys/m68k/vterm/include \
                -Wno-maybe-uninitialized" ;;
        esac
        build ${CROSS}gcc $cflags -c "$top/sys/m68k/machdep.c" -o "$out/machdep.o"
        build ${CROSS}gcc $cflags -c "$top/sys/m68k/virt/board.c" -o "$out/board.o"
        build ${CROSS}gcc $cflags -c "$here/ktest.c" -o "$out/ktest.o"
        objs="$objs $out/machdep.o $out/board.o $out/ktest.o"
    fi
    if [ $class = trap ]; then
        build ${CROSS}gcc $cflags -c "$top/sys/m68k/trap.c" -o "$out/trap.o"
        build ${CROSS}gcc $cflags -c "$top/sys/m68k/virt/clock.c" -o "$out/clock.o"
        build ${CROSS}gcc $cflags -c "$top/sys/kernel/kern_clock.c" -o "$out/kern_clock.o"
        build ${CROSS}gcc $cflags -c "$top/sys/m68k/vm_nommu.c" -o "$out/vm_nommu.o"
        build ${CROSS}gcc $cflags -c "$here/ttest.c" -o "$out/ttest.o"
        objs="$objs $out/trap.o $out/clock.o $out/kern_clock.o $out/vm_nommu.o $out/ttest.o"
    fi
    # The kernel files, under sys/, a test checks.
    case $name in
    execstack|execclear) extra=kernel/exec_subr ;;
    pipe2) extra=kernel/sys_pipe ;;
    ptrace) extra=kernel/sys_process ;;
    sigframe|sigreturn|sigfpu|sigfault) extra=m68k/signal ;;
    ttyrx|ttyrxopen|intrnest) extra=m68k/virt/gftty ;;
    consdev|errmsg|nlist) extra="kernel/kern_sysctl m68k/sysctl" ;;
    vd*) extra="m68k/virt/vd m68k/disklabel" ;;
    scsi*|sd*) extra="m68k/scsi/scsi_subr m68k/scsi/sd m68k/disklabel" ;;
    mdio) extra=m68k/md ;;
    swapcount) extra=kernel/vm_swp ;;
    pagepool) extra=m68k/vm_page ;;
    ptebuild|ptefree) extra="m68k/vm_page m68k/pte030" ;;
    clocksubr) extra=m68k/clock_subr ;;
    ite*) extra="m68k/cons/ite m68k/vterm/vterm_kern m68k/vterm/src/vterm m68k/vterm/src/parser
        m68k/vterm/src/state m68k/vterm/src/pen m68k/vterm/src/encoding
        m68k/vterm/src/keyboard m68k/vterm/src/unicode
        m68k/cons/fonts/font8x8 m68k/cons/fonts/spleen8x16" ;;
    *) extra= ;;
    esac
    case $name in itekbd*)
        extra="$extra m68k/cons/itekbd m68k/cons/kmap_us"
        if [ $name = itekbdmap ]; then extra="$extra m68k/cons/kmap_fi"; fi
        build ${CROSS}gcc $cflags -c "$here/kbdstub.c" -o "$out/$name-kbdstub.o"
        objs="$objs $out/$name-kbdstub.o" ;;
    esac
    # The PMMU model's files and their tests are built for that model.
    xflags=$cflags
    case $name in pagepool|ptebuild|ptefree) xflags="$(echo "$cflags" | sed 's/-DMMU_NONE/-DPMMU_68030/')" ;; esac
    for f in $extra; do
        build ${CROSS}gcc $xflags -c "$top/sys/$f.c" -o "$out/$name-${f##*/}.o"
        objs="$objs $out/$name-${f##*/}.o"
    done
    build ${CROSS}gcc $xflags -c "$here/$name.c" -o "$out/$name.o"
    crtflags=$cflags
    [ $class = plain ] || crtflags=$KCFLAGS
    build ${CROSS}gcc $crtflags -c "$crt" -o "$out/$name-crt.o"
    [ -z "$buildfail" ] && build ${CROSS}ld -T "$ld" -static $objs -o "$out/$name.elf"
    if [ -n "$buildfail" ]; then
        echo "FAIL $name: build failed, see $log" >&2
        tail -20 "$log" >&2
        return 1
    fi
    # Pre-fill smoke_bss, if the test has it, so a missing BSS clear shows.
    prefill=
    bss=$(${CROSS}nm "$out/$name.elf" | awk '$3 == "smoke_bss" { print $1 }')
    [ -n "$bss" ] && prefill="-device loader,addr=0x$bss,data=0xdeadbeef,data-len=4"
    input=
    case $name in
    ttyrx|ttyrxopen|intrnest)
        input=$out/tty-input
        awk 'BEGIN { for (i = 0; i < 300; i++) printf "%c", 97 + i % 26 }' >"$input" ;;
    esac
    disks=
    case $name in vd*)
        make_disks
        cp "$out/diska.img" "$out/$name-a.img"
        disks="-drive file=blkdebug:$out/diska.dbg:$out/$name-a.img,if=none,format=raw,id=a
            -device virtio-blk-device,drive=a -device virtio-rng-device
            -drive file=$out/diskb.img,if=none,format=raw,id=b,readonly=on
            -device virtio-blk-device,drive=b" ;;
    esac
    halts=
    [ "$name" = halt ] || [ $class = trap ] && halts=yes
    check_result "$name" "$(run_qemu "$out/$name.elf" $prefill $disks)" $halts
}

status=0
for t in ${1:-hello fpu startup cacr bootinfo kstring useraddr udelay splraise halt swtch fpswtch \
        ktrap uill upriv utrace udivz buserr konfault ksfault ufpe fpbiu tick callout calloutipl todr settodr clocksubr \
        sysargs sysret sysrestart nosys msec execstack execclear pipe2 ptrace \
        sigframe sigreturn sigfpu sigfault uentry icode ttyrx ttyrxopen intrnest \
        consdev errmsg nlist vdprobe vdread vdwrite vdpart vdbytes \
        scsiprobe sdpart sdroot sdrw sdbytes sderror itevterm itekbd itekbdmap itekbdrep mdio swapcount pagepool ptebuild ptefree elf2aout fsutil \
        fontgen font planar kernel kernel-pmmu kernel-a3000 kernel-a3000-pmmu rootfs swap mdswap \
        libcrt0 libstring libsys libsetjmp libsignal libendian libwait libint64 libfp libmem libexecargs userland userland-e2e basic \
        uae-addrerr uae-buserr uae-mmu uae-mmutt uae-mmufault uae-moves uae-fpe uae-fpuentry uae-fsave uae-cache uae-ttci uae-fmterr uae-serial uae-blit uae-kbd uae-kbdreset boot-a3000 boot-a3000-pmmu fault-a3000 fault-a3000-pmmu}; do
    run_test "$t" || status=1
done
exit $status
