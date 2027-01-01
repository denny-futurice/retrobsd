# RetroBSD 68030 port

This branch (`retrobsd-68k`) ports RetroBSD to the Motorola 68030, with first
bring-up on QEMU `virt`. The kernel runs without an MMU, as RetroBSD does on
PIC32. PIC32 support is abandoned in this fork (see D11) and its code and
documentation were removed in M6 (D54).

In scope: kernel, RetroBSD libc and userland, cross-built with vanilla GCC.
Out of scope: real hardware boards (until the M7 bring-up platform choice, D49) and the native on-target compilers
and tools (until the M17 native compiler tasks, D55).

## Documents

| Document                               | Contents                                  |
|----------------------------------------|-------------------------------------------|
| [01-assessment.md](01-assessment.md)   | Feasibility assessment and risks          |
| [02-backlog.md](02-backlog.md)         | Milestone task backlog (M0-M18)           |
| [03-decisions.md](03-decisions.md)     | Decision record (D1-D101)                 |
| [04-emulators.md](04-emulators.md)     | M7 emulator evaluation (D61, D63)         |
| [05-memory-model.md](05-memory-model.md) | M8 memory model inventory and study       |
| [06-graphics-console.md](06-graphics-console.md) | M10 screen console requirements |
| [07-virtual-memory.md](07-virtual-memory.md) | M12 virtual memory architecture plan (D101) |
| [smoke/](smoke/)                       | Freestanding toolchain/QEMU smoke test    |
| [../hardware/](../hardware/README.md)  | Hardware manuals, fetched (D57-D59)       |

## Host setup (Debian Testing)

```shell
sudo apt install gcc-m68k-linux-gnu binutils-m68k-linux-gnu qemu-system-misc gdb-multiarch
```

Debian has no `m68k-elf` or `qemu-system-m68k` package: the compiler is the
`m68k-linux-gnu-` one, used freestanding, and `qemu-system-m68k` comes from
`qemu-system-misc`. `gdb-multiarch` is only needed for debugging; the `elf2aout`, `fsutil`, `rootfs`, `swap`, `mdswap` and `lib*` tests
also need a host `gcc` for the tools, and `fsutil`, `font` and `planar` a host C compiler (`cc`, or set `HOSTCC`); `fontgen` uses `awk`. Verified versions are listed in
decision D10. Run `make check` to validate the setup.

The `uae-*` tests also need WinUAE 6.1.1 or later (the `docs/winuae` submodule pins the
version used); without `winuae` they are skipped (D62), and `uae-kbd` and `uae-kbdreset` also without `gdb-multiarch` (D89, D96). `UAE_KBD_MANUAL=1 sh docs/porting/smoke/run.sh
uae-kbd` is a manual keyboard check: WinUAE opens its window, each key typed there is shown
on the terminal as its code, key number and up or down, and Esc ends it (D91). Each test is built as the Kickstart ROM,
so no Kickstart file is needed: it writes its result to the serial port, which WinUAE writes to a
file (`unix.serial_port=<file>`; plain `serial_port` is not accepted on Linux), and ends WinUAE
through uaelib `ExitEmu` (D71). To debug one, run `UAE_DEBUG=1 sh docs/porting/smoke/run.sh
uae-mmu`: the test waits at its first instruction and the harness prints the `gdb-multiarch`
command that attaches to WinUAE's GDB stub (`UAE_GDB_PORT`, default 23456) and starts it.


## Git setup

Submodules are included as references sources for Agents to use as additional documentation.

| Repository     | Contents                                                              |
|----------------|-----------------------------------------------------------------------|
| `docs/qemu/`   | QEMU checked out at the version used for testing                      |
| `docs/BSD2.11` | The upstream pdp11 BSD2.11 `/usr/src/` tree at the latest patch level |
| `docs/NetBSD`  | NetBSD's `netbsd-10` branch, sparse: only `sys/arch/amiga` and `sys/arch/m68k` |
| `docs/4.4BSD`  | 4.4BSD-Lite2 (tag `BSD-4_4_Lite2` of unix-history-repo), sparse: only `usr/src/sys` |
| `docs/winuae`  | WinUAE at commit `91fade1`, the version the `uae-*` tests and WinUAE runs are built from |

Source code in submodules should not be modified, it's only intended as a reference source.

Git does not record a submodule's sparse checkout, so after cloning set up `docs/NetBSD` and
`docs/4.4BSD` by hand to avoid checking out the whole NetBSD and 4.4BSD trees:

```shell
git clone --depth 1 --filter=blob:none --no-checkout --branch netbsd-10 \
    https://github.com/NetBSD/src.git docs/NetBSD
git -C docs/NetBSD sparse-checkout set --cone sys/arch/amiga sys/arch/m68k
git submodule init docs/NetBSD
git submodule absorbgitdirs docs/NetBSD
git submodule update --force --depth 1 docs/NetBSD
```

```shell
git clone --depth 1 --filter=blob:none --no-checkout --branch BSD-4_4_Lite2 \
    https://github.com/dspinellis/unix-history-repo.git docs/4.4BSD
git -C docs/4.4BSD sparse-checkout set --cone usr/src/sys
git submodule init docs/4.4BSD
git submodule absorbgitdirs docs/4.4BSD
git submodule update --force --depth 1 docs/4.4BSD
```


## Editor setup (clangd)

`sys/`, `src/` and `include/` each have a `compile_flags.txt` that makes clangd
parse for m68k with `-nostdinc` against the tree's own headers, as the GCC build
does, so host (Linux/glibc) headers never shadow the BSD ones. `sys/` adds
`-DKERNEL`. The top-level `.clangd` pre-includes `<sys/param.h>` for header
files opened on their own. `tools/` are host programs and use clangd's defaults.
Restart clangd after changing these files. Known differences: clangd's m68k
target has an 8-byte `long double` and 8-byte `double` alignment (GCC: 12 and 2,
D17), so hover sizes and offsets of such structs differ from the real build.
Optional drivers (`LOG_ENABLED`, ...) and board defines from a `Config` are not
set, so their code shows as inactive.

## Smoke test

```shell
sh docs/porting/smoke/run.sh
```

Each test is a single freestanding source file in `smoke/` that checks one thing and prints an
expected string to the Goldfish TTY on `qemu-system-m68k -M virt -cpu m68030`, built with the flags
the port will use.
The tests from `startup` on link with the kernel's `sys/m68k/startup.S`, `sys/m68k/locore.S`
and `sys/m68k/virt/kernel.ld` (through cpp to `kernel.lds`, D73) instead of `crt.S` and `l.ld`; `run.sh` pre-fills a test's
`smoke_bss` array through QEMU's loader device so a missing BSS clear is caught.
The machdep tests (`bootinfo` to `ptefree`) also link the kernel's `sys/m68k/machdep.c` and the
virt board's `sys/m68k/virt/board.c` (D72), with `ktest.c` standing in for the rest of the kernel, and are built with the `virt` board's
`FPU_NO_FSAVE` (D28); they stop QEMU through `boot(RB_HALT)`, and
`run.sh` checks that `halt` makes QEMU exit by itself with status 0.
The trap tests (`ktrap` to `sderror`) add the kernel's `sys/m68k/trap.c`, `sys/m68k/virt/clock.c`,
`sys/kernel/kern_clock.c` and `ttest.c`, which stubs the scheduler and signal calls
(`psignal()` calls the test's `got_signal()`), enters user mode with `rte`, and pushes
hand-built exception frames for what QEMU does not raise (D25). The system call tests define
their own small `sysent` table in place of `ttest.c`'s one-entry default, and run their user
code with the stack at `USER_DATA_END`, where `copyin` accepts the arguments. The exec, pipe,
ptrace and signal tests also link the one kernel file they check and stub its other callees.
`uentry` and `icode` return from `main()`, so `startup.S` runs their user code at
`USER_DATA_START` as it runs process 1; `startup` and `cacr` halt QEMU themselves, since `main()` must not
return into user mode. The tty tests link `sys/m68k/gftty.c` with `ttystub.h` in place of `tty.c`,
and `run.sh` feeds them 300 bytes of console input on QEMU's stdin. The sysctl tests link
`sys/kernel/kern_sysctl.c` and `sys/m68k/sysctl.c`; `sysctltest.h` defines the kernel symbols
they refer to and runs a list of `__sysctl()` calls from user mode, with the arguments and
buffers in the user region. The `vd` tests link `sys/m68k/vd.c` and `sys/m68k/disklabel.c`;
`vdstub.h` stands in for the buffer cache, with a `biowait()` that sleeps with `stop` until the
disk interrupt calls `biodone()`. `run.sh` builds two disk images, each sector holding its
own number in text: disk A, read-write and copied for each test, has an MBR with two
partitions, and QEMU's `blkdebug` fails reads of one of its sectors; disk B is read-only,
without an MBR. A `virtio-rng-device` sits in a slot between them, so the scan must skip it.
A test with no expected output in `run.sh` fails.
Build steps are logged to `$OUT/<test>-build.log`; a failed step fails the test.
The `kernel` test is not a source file: it builds `sys/m68k/virt-nommu/unix.elf` with the board
`Makefile` (in place and incremental, like a developer build; the build log goes to
`$OUT/kernel-build.log`) and boots it without a disk. Without a root filesystem (D20) the kernel panics, and
`panic()` halts QEMU, so the test expects the panic message and exit status 0.
The `rootfs` test boots the same kernel with a disk image that `tools/fsutil` builds (MBR, 2 MB
root, 1 MB swap); its `/sbin/init` halts QEMU through `reboot(RB_HALT)`. The board kernel swaps
on the memory disk `md0` (D41); the `swap` test relinks it with swap on `vd0b`.

| Test    | Checks                                            | Expected output |
|---------|---------------------------------------------------|-----------------|
| `hello` | toolchain, linker script and QEMU boot            | `hello m68030`  |
| `fpu`   | hardware 68881/68882 floating point (D12)         | `fpu ok`        |
| `startup` | kernel `startup.S`: BSS clear, stack, VBR       | `startup ok`    |
| `cacr`    | `startup.S` clears both caches and turns them on with write allocate (D99) | `cacr ok`     |
| `bootinfo` | `startup()` takes `physmem` from QEMU bootinfo | `bootinfo ok`   |
| `kstring`  | `ffs`, string and memory routines              | `kstring ok`    |
| `useraddr` | `baduaddr`/`badkaddr`, range checks without wraparound, `copyin`/`copyout`/`copyinstr` | `useraddr ok` |
| `udelay`   | `udelay()` timing against the Goldfish RTC     | `udelay ok`     |
| `halt`     | `boot(RB_HALT)` stops QEMU via `virt-ctrl`     | `halted`, exit status 0 |
| `splraise` | named `spl` calls only raise the level, `splx` and `spl0` set it, and the virt level map (D100) | `splraise ok` |
| `swtch`    | `setjmp`/`longjmp` switch to the process in `u0` and back: `u`/`u0` and `p_addr` exchanged | `swtch ok` |
| `fpswtch`  | FPU registers and FPCR follow each process across the switch; `savefpu()` (D28) | `fpswtch ok` |
| `mdio`    | the memory disk (`md.c`, D41) covers the RAM from `USER_DATA_END` to the bootinfo memory size, copies any byte count both ways at the right place and at once, and gives EOF, truncation and `EINVAL` at its end | `mdio ok` |
| `swapcount` | `swap()` (`vm_swp.c`, D108) against a fake swap device that moves fewer bytes than asked, in whole blocks: the rest goes in further requests at the right address and block, both ways; a driver that moves everything gets one request | `swapcount ok` |
| `pagepool` | the PMMU model's page pool (`vm_page.c`, D103): whole pages only, lowest first in the order added, freed pages first, 0 when empty | `pagepool ok` |
| `ptebuild` | `pte030.c` builds level B and C tables matching hand-computed descriptors, tables come cleared 16 to a pool page, and `ENOMEM` maps nothing; built for the PMMU model, run without it | `ptebuild ok` |
| `ptefree` | `pte030.c` frees: `pte_remove()` unmaps one page, gives back its address and keeps the tables, `pte_destroy()` returns the tables under the given root entries (D104) | `ptefree ok` |
| `ktrap`    | kernel-mode exception dumps registers, panics  | `panic: kernel trap` |
| `uill`     | user illegal instruction: `SIGILL`, trap frame | `uill ok`       |
| `upriv`    | user privileged instruction: `SIGILL`          | `upriv ok`      |
| `utrace`   | user trace: `SIGTRAP`, T bit cleared           | `utrace ok`     |
| `udivz`    | user divide by zero: `SIGFPE`, format 2 frame  | `udivz ok`      |
| `buserr`   | hand-built format B bus error: `SIGBUS`, trimmed to format 0 (D26) | `buserr ok` |
| `konfault` | hand-built kernel bus error in user data space (FC 1) resumes at `u_onfault`, trimmed to format 0, `u_onfault` cleared (D105) | `konfault ok` |
| `ksfault`  | hand-built kernel bus error in supervisor data space panics even with `u_onfault` set (D105) | `panic: kernel trap` |
| `ufpe`     | hand-built FPU exception: `SIGFPE`, FPSR in `u_code` | `ufpe ok` |
| `fpbiu`    | `fpfault_clear()` on hand-built 68881/2 state frames | `fpbiu ok` |
| `tick`     | RTC 1 alarm ticks at `HZ` through the PIC and `hardclock()` (D27) | `tick ok` |
| `callout`  | `timeout()` callback fires on the tick it was due | `callout ok` |
| `calloutipl` | callouts run at `splsoftclock`, IPL 1 (D100) | `calloutipl ok` |
| `todr`     | `inittodr()`: time from RTC 2, or the file system time if the RTC is behind | `todr ok` |
| `sysargs`  | `trap #0` copies the arguments from `usp + 4`; `EFAULT` past the user region (D23) | `sysargs ok` |
| `sysret`   | result in `d0` and carry clear, errno and carry set, `EJUSTRETURN`, other registers kept (D23) | `sysret ok` |
| `sysrestart` | `ERESTART` backs the PC up over `trap #0` and the call runs again (D23) | `sysrestart ok` |
| `nosys`    | out-of-range number: `nosys()` posts `SIGSYS`, `EINVAL` if it is ignored | `nosys ok` |
| `msec`     | `sc_msec()`: milliseconds from the tick count | `msec ok` |
| `execstack` | exec entry stack: `sp` at `argc`, `argv` and `envp` vectors above it (D30) | `execstack ok` |
| `execclear` | exec zeroes the registers and SR, resets the FPU, clears the bss (D30) | `execclear ok` |
| `pipe2`    | `pipe()` from user mode returns the descriptors in `d0` and `d1` | `pipe2 ok` |
| `ptrace`   | `procxmt()`: register-only `PT_WRITE_U`, user SR bits, `PT_STEP` sets the trace bit | `ptrace ok` |
| `sigframe` | `sendsig`: handler arguments, trampoline return, saved registers, format 0 entry without tracing (D31) | `sigframe ok` |
| `sigreturn` | user-mode round trip: registers, PC, mask and user SR bits from the `sigcontext` | `sigreturn ok` |
| `sigfpu`   | FPU saved in the `sigcontext`, reset for the handler, restored by `sigreturn` | `sigfpu ok` |
| `sigfault` | bad contexts refused (`EFAULT`/`EINVAL`), signal frame running into the data gives `SIGILL` | `sigfault ok` |
| `uentry`   | `main()` returning enters user mode at `USER_DATA_START`: SR 0, `usp` at `USER_DATA_END`, registers cleared, kernel stack reset (D32) | `uentry ok` |
| `icode`    | process 1 code: `execv("/sbin/init", {"init", "-s", 0})`, then `exit` with the error | `icode ok` |
| `ttyrx`    | console input by receive interrupt reaches `ttyinput()` in order, at `spltty`, more than the device's 128-byte buffer (D33, D100) | `ttyrx ok` |
| `ttyrxopen` | the receive interrupt stays off until the first open | `ttyrxopen ok` |
| `intrnest` | a clock tick nests in the tty interrupt handler (D100) | `intrnest ok` |
| `consdev` | `sysctl` `CPU_CONSDEV` from user mode: the console device | `consdev ok` |
| `errmsg`  | `sysctl` `CPU_ERRMSG` from user mode: messages, range, short buffer | `errmsg ok` |
| `nlist`   | `sysctl` `CPU_NLIST` from user mode as an ordinary user (D35) | `nlist ok` |
| `vdprobe` | both virtio disks found in command-line order, past another virtio device, with size and read-only flag (D36) | `vdprobe ok` |
| `vdread`  | reads finish by interrupt, multi-block, queued, a device error gives `EIO`, EOF at the end of the disk | `vdread ok` |
| `vdwrite` | writes reach the disk through the raw disk and a partition; sector 0 and a read-only disk refuse them | `vdwrite ok` |
| `vdpart`  | MBR partitions (`disklabel.c`): entries, offsets, EOF and truncation at the end, missing partitions, a disk without an MBR | `vdpart ok` |
| `vdbytes` | transfers of part of a sector, as swap does: a partial last sector read without touching memory past the count, written zero padded (D38) | `vdbytes ok` |
| `scsiprobe` | the SCSI layer (`sys/m68k/scsi`, D82, D83) on the fake adapter in `scsistub.h`: the probe skips the adapter's ID, empty targets, unconnected units and LUNs past 0; disks numbered in target order, a tape and a 2048-byte block disk left out, a unit attention on READ CAPACITY retried | `scsiprobe ok` |
| `sdpart`  | `sd` MBR partitions: entries, offsets, EOF, truncation and `EINVAL` at the end, missing partitions, a disk without an MBR | `sdpart ok` |
| `sdrw`    | `sd` reads and writes through the adapter's start, go and interrupt, queued on the disk and on the adapter; sector 0 refuses writes | `sdrw ok` |
| `sdbytes` | `sd` transfers of part of a sector: whole sectors first, the partial one through the bounce sector, zero padded on write, nothing copied past the count on read | `sdbytes ok` |
| `sderror` | `sd` errors: REQUEST SENSE after CHECK CONDITION, a medium error fails at once, recovered errors and unit attentions retried twice, no target fails without sense | `sderror ok` |
| `elf2aout` | host only, no QEMU: `tools/elf2aout` turns an m68k ELF (`aoutprog.S`) into an a.out whose big-endian header matches the section headers and whose image matches `objcopy -O binary`; an object file and little-endian, non-m68k and shared-object ELF files are refused (D39) | `PASS elf2aout` |
| `fsutil`   | host only, no QEMU: `tools/fsutil` writes a big-endian filesystem (D37) that `--check` passes cleanly and `bsdread.c`, an independent reader, reads back past block 65535 and through `..` | `PASS fsutil` |
| `fontgen`  | host only, no QEMU: `bdf2font.awk` turns the BDF files in `sys/m68k/cons/fonts` into exactly the committed `font8x8.c` and `spleen8x16.c` (D86, D87) | `PASS fontgen` |
| `font`     | host only, no QEMU: both `ite` fonts are 8 pixels wide and have a non-blank glyph for every printable Latin-1 code and the DEC Special Graphics slots 1-31 that `ite.c` maps (blank allowed only for the spaces and the soft hyphen) | `font ok` |
| `planar`   | host only, no QEMU: `planar.c`, the CPU bitplane renderer, against a model with one byte per pixel, through random `putc` (colours, bold, underline), row and column copies and erases and cursor flips; Amiga separate and interleaved planes and the Atari word-interleaved layout, with and without line padding (never written), 16 and 15 columns, depths 1, 2 and 4, both fonts; plus the exact byte addresses of a glyph in each layout | `planar ok` |
| `kernel`   | the whole kernel builds and boots to the M2 finish line, without a disk | `panic: No root filesystem found!`, exit status 0 |
| `rootfs`   | the kernel mounts an `fsutil` image as root on `vd0a`, swaps process 1 out and in on `vd0b`, and runs its `/sbin/init` (`rootinit.S`, converted by `elf2aout`), which copies `/etc/motd` (past the direct blocks) to the console and halts; the image then passes `fsutil --check` | `rootfs ok: end of /etc/motd`, exit status 0 |
| `swap`     | as `rootfs`, with `/sbin/init` from `swapinit.c`: a parent and a child take turns over two pipes, so each is swapped out and in at every turn while it sleeps, and both check patterns in their data, bss and stack; the kernel is relinked to swap on `vd0b`, and afterwards all six patterns are on that partition and the image passes `fsutil --check` (D40) | `swap ok`, exit status 0 |
| `mdswap`   | as `swap`, on the board kernel, which swaps on `md0` (D41); none of the patterns reach `vd0b` | `swap ok`, exit status 0 |
| `libcrt0`  | a C `/sbin/init` linked with `src/crt0.o` and `src/libc.a` (D42), as are the next four: `argc`, `argv`, the environment and `__progname` as process 1 and after an `execve`, and `main`'s result as the exit status | `libcrt0 ok`, exit status 0 |
| `libstring` | the NetBSD string routines: every alignment and length up to 70, overlapping moves both ways, pointer results in `a0` as well as `d0` | `libstring ok`, exit status 0 |
| `libsys`   | the system call stubs: `errno` and -1 (also as a pointer), numbers above 127, `pipe`, `sbrk`/`_brk`, `ptrace`'s cleared `errno`; the image then passes `fsutil --check` | `libsys ok`, exit status 0 |
| `libsetjmp` | `setjmp`/`_setjmp` and their `longjmp`s restore `d2`-`d7`, `a2`-`a6` and `fp2`-`fp7`, turn 0 into 1, and restore the signal mask or not; `sigsetjmp` both ways | `libsetjmp ok`, exit status 0 |
| `libendian` | byte order (D37): `<machine/endian.h>` says big-endian, as does a long's layout in memory; `htonl`/`ntohl` return their argument, `htons`/`ntohs` its low 16 bits | `libendian ok`, exit status 0 |
| `libwait`  | `<sys/wait.h>` (D37): a child's exit code, `SIGTERM`, `SIGQUIT` with a core dump and a stop, through the `W*` macros and the `union wait` fields, and fields set by hand at the bits the kernel uses | `libwait ok`, exit status 0 |
| `libint64` | the compiler-rt 64-bit helpers (D43): signed and unsigned division and modulo, shifts by a variable count, and 64-bit integer to and from `float`/`double` with ties to even and sticky bits | `libint64 ok`, exit status 0 |
| `libfp` | floating point in libc and libm (D44): `printf` `%e`/`%f`/`%g`, `scanf` `%f`/`%lf`, `atof`/`strtod`, `ecvt`/`gcvt`, `modf`, `frexp`/`ldexp`, `isnan`/`isinf`, `HUGE_VAL` as Inf, and 20 libm results to 1e-14, `fmod` included | `libfp ok`, exit status 0 |
| `libmem` | the per-process limit is the 256 KB user window (D46): a 160 KB program runs, `sbrk` stops at the stack with `ENOMEM`, a full window survives `fork` and swapping, an a.out too big for the window gets `ENOMEM` | `libmem ok`, exit status 0 |
| `userland` | the top-level `make` (D45): tools, kernel, userland and `sdcard.img`; no manifest file is missing and `fsutil --check` is clean | `PASS userland` |
| `userland-e2e` | `sdcard.img` boots to multi-user (D47); root logs in on the console, the commands in `userland-e2e.cmds` print every line of `userland-e2e.expect`, and `halt` stops QEMU cleanly | `PASS userland-e2e` |
| `basic` | as `userland-e2e`, with `basic.cmds` and `basic.expect` (D48): as root, BASIC `INP` reads its own first text word through `/dev/mem`; `OUT` is refused at securelevel 1 and works after `kill -TERM 1` to single-user; a bad address and a non-root user get errors | `PASS basic` |
| `libsignal` | `sigaction` and the trampoline (D31): handler arguments and mask, every register back after a handler that clobbers them, `oact`, `SIG_IGN`, invalid signals | `libsignal ok`, exit status 0 |

`sh docs/porting/smoke/run.sh [test]` (or `make check`) runs all tests, or just the named one. Set `CROSS=` to use a
different toolchain prefix. `run.sh -v [test]` (or `make check V=1`) also prints each test's
console output, with QEMU's exit status, before its result.

## Running a kernel image on QEMU

Build the kernel in its board directory and boot it:

```shell
make -C sys/m68k/virt-nommu -j$(nproc)
qemu-system-m68k -M virt -cpu m68030 -m 16M -kernel sys/m68k/virt-nommu/unix.elf -nographic
```

To attach a disk, add `-drive file=disk.img,if=none,format=raw,id=d0 -device
virtio-blk-device,drive=d0`. Disks are `vd0`, `vd1` in command-line order (D36); root is the
first MBR partition of `vd0` (`vd0a`). Swap is the memory disk `md0`, the RAM above the user
window (D41), so its size follows `-m`; `swap on vd0b` in the board `Config` swaps to the second
partition instead.

QEMU loads the ELF and passes its bootinfo records (memory size, CPU) after `_end`. The
console is the Goldfish TTY on stdio. Without a disk holding a big-endian filesystem written by
the m68k `fsutil` (M4, D37), the kernel ends with `panic: No root filesystem found!` and `panic()` halts QEMU through `virt-ctrl`
(exit status 0). With one, it runs `/sbin/init` from it; the image of the `rootfs` test,
`$OUT/rootfs/disk.img`, boots to its test `init`. `fsutil --repartition` writes an image only up to
the end of the root, so extend it to cover the swap partition before booting. Otherwise exit QEMU with `Ctrl-A X`. The same command works for the smoke test
images in `$OUT` (default `/tmp/retrobsd-m68k-smoke`).

### QEMU limitations

QEMU's 68030 model (checked on QEMU 11.1.2) does not emulate bus errors
(unassigned memory reads return data, writes are dropped), address errors
(an odd jump target raises an illegal instruction), FPU exceptions
(enabled exceptions only set `FPSR` bits), `fsave`/`frestore` (illegal
instructions), `rte` format errors or the 68030 PMMU (`pmove` raises a
line F trap). Code for these is written against the Motorola manuals and
tested with hand-built frames; real validation is M11, on the platform chosen in M7 (D25, D49).

## Running the A3000 kernel on WinUAE

The A3000 kernel is started from AmigaOS by NetBSD's `loadbsd` (D75). The A3000 builds also
write `kernel.img`, the kernel moved to address 0 as loadbsd wants it. No-MMU userland is linked
at the board's user window, so the A3000 has its own userland build (D78): `make a3000` copies
the sources to a board tree in `build/a3000` (`tools/boardtree.sh`), builds and installs the
userland there with `-DA3000`, makes a disk image `build/a3000/disk.img` partitioned as
`sdcard.img` (root, swap and `/u`) with the whole tree on its root, and builds the
`a3000-nommu` kernel. Attach `disk.img` as a SCSI disk (it is not an Amiga drive: AmigaOS keeps
its own boot disk); at boot the `sdroot` service takes the root from partition 1 of the first
SCSI disk whose MBR gives it as a 2.11BSD file system (D85), and swap is the fast RAM above the
user window (`md0`) with `a3000-nommu`, the disk's partition 2 (`sd0b`) with `a3000-030`, whose
fast RAM above the window is the page pool (D103); the image is extended to its last partition. `/etc/fstab` names `/dev/sd0a`: behind an AmigaOS drive on a lower SCSI ID
the disk is `sd1`, so make it `/dev/sd1a` there. A kernel can still carry its root instead
(option `MD_ROOT` and device `md1`, D78): `make a3000-mdroot` makes the 8 MB image
`build/a3000/root.img` for it (without `/share/man`, `/games`, `/include` and
`/share/examples`, see `sys/m68k/a3000/rootfs.exclude`; `MDROOT=` names another image). Put
`kernel.img` on a copy of the template boot disk, whose `S:Startup-Sequence` runs
`C:LoadBSD sys:kernel.img`:

```shell
make -j$(nproc) a3000
tools/mkbootdisk.sh -l -v sys/m68k/a3000-nommu/kernel.img /tmp/a3000.hdf
```

`-l` gives loadbsd flags: with `-v` the kernel copies its console output, the screen, to the
serial port (D92).

`mkbootdisk.sh` needs `xdftool` (amitools) and copies `docs/disks/loadbsd_template.hdf`; the
template itself is never changed. Boot the copy as an A3000 with the A3000 Kickstart 3.1 and 16
MB of motherboard fast RAM: `docs/porting/smoke/uae/a3000-boot.uae` is such a configuration,
with `@ROM@` (the Kickstart), `@HDF@` (the boot disk), `@SCSI@` (the root disk, a copy of
`build/a3000/disk.img`) and `@PORT@` (a TCP port for the serial line) to fill in; the top-level README's Amiga 3000
section has the whole recipe. The fast RAM must be `a3000mem_size=16`, at
`0x07000000` where the kernel is linked; `mbresmem_size` puts it at `0x08000000`, and the kernel
then stops at its first instruction. The console is the screen and keyboard (D92), with
TERM `amigaterm-color`; Paula serial, at 9600 baud, has a second getty (`dmesg` there prints the
kernel messages). That configuration makes the serial port a TCP socket, `unix.serial_port=TCP://127.0.0.1:port/wait`, and WinUAE
waits for a connection (`socat -,raw,echo=0,escape=0x1d tcp:127.0.0.1:port`; not `telnet`,
which echoes locally on a plain socket; or `unix.serial_port=` a file for output only).
The kernel boots to multi-user and a `login:` prompt on both (root has no password). The `boot-a3000`
smoke test does all this and is skipped without `winuae`, `xdftool`, `python3`, the ROM in
`docs/roms` or the template. It checks the memory size and the E clock loadbsd passes, Fat Gary's
bus error (D76) and the CIA clock line (D77), then `uae/serial.py` logs in, runs
`boot-a3000.cmds` (a `sleep 5` timed against host time checks the tick) and halts. The
commands check `dmesg`, and `@keys` lines type a root login and a command on the screen as
Amiga key codes through WinUAE's GDB stub (D92). A copy of
`disk.img` is the SCSI disk at ID 1 and the root, `/dev/sd0a` (D85): the commands write a file
on it through the WD33C93 driver (D84), and the test then checks the image with
`fsutil --check` and compares that file on the host. `fault-a3000` boots the same way with
`faulttest` (`smoke/faulttest.c`) added to the disk and runs its fault checks at the root shell
(D98): user bus and address errors, FPU state across preemption and signals, stack growth, four
forked images and a `vfork`, and the break shrunk, regrown and refused. Its FPU exception
check is left out, because WinUAE starts the FPU exception handler at its second word
([winuae-fpu-exception-bug.md](winuae-fpu-exception-bug.md)); `uae-fpuentry` reports that bug
as SKIP and passes once WinUAE is fixed.

`uae-cache` runs with WinUAE's data cache emulation and checks the two ways a 68030 cache goes
stale without an MMU (D99): a user read after a supervisor write, which write allocate keeps
fresh, and code written after it was cached, until the instruction cache is cleared.
`uae-ttci` checks that TT1 with CI, which the A3000 kernel sets over the low 16 MB, keeps both
caches out of its range. WinUAE ignores that bit
([winuae-ttci-bug.md](winuae-ttci-bug.md)), so it reports SKIP until WinUAE is fixed.
`boot-a3000` and `fault-a3000` run with WinUAE's data cache on.

The PMMU tests (M12, [07-virtual-memory.md](07-virtual-memory.md)) run on the A3000 configuration
and link the kernel's `mmu030.S`. `uae-mmu` turns translation on with separate supervisor and
user roots and checks which `pflush` forms drop a stale ATC entry; `uae-mmutt` checks that TT0
and TT1 limited to the supervisor function codes let user accesses through to the user root
(D101); `uae-mmufault` decodes invalid, write-protected and bus error faults from data accesses,
`moves`, `tas` and instruction fetches with `busfault()` (`frame.h`) and `mmu_faultkind()`.
`boot-a3000-pmmu` runs `boot-a3000` on the `a3000-030` kernel, which turns translation on at
start-up (D102), and checks the TC and TT values it prints, the page pool size, swap on
`sd0b` (D103) and the 8 MB user window with 32 MB of swap (D107); each process there has its own u page and user root (D104). `uae-moves` links
`copy030.S` and checks the user access routines through `moves`: copies across a page boundary,
partial copies ending in `EFAULT` on an invalid or write-protected page, `copyinstr` and
`fubyte`/`subyte`/`suword`, recovering through its own bus error handler (D105).
`fault-a3000-pmmu` runs `faulttest` on the `a3000-030` kernel with `fault-a3000-pmmu.cmds`: an
unmapped address posts `SIGSEGV` (resumed, and killing by default), the stack grows from page
faults and an overflow into the data kills, and several forked images are in core at once (D106); `bigbrk` forks with 6 MB of heap (D107). `swapfork` and `swapexec` fill more than
the page pool from fork, `brk` and an exec of `swapbig.c` (linked to the 8 MB window), and
`vmstat -s` must count swap-ins and swap-outs (D109). `resident` runs three CPU-bound
children in core, none off the CPU for 1.5 s (the 100 ms round robin, D110).

## Debugging the kernel with GDB

Build with debug info. `DEBUG` on the command line does the same as regenerating the board
Makefile with `kconfig -g`, without changing the committed Makefile; `make clean` first, since
objects built without `-g` are not rebuilt otherwise (and again afterwards to drop `-g`):

```shell
make -C sys/m68k/virt-nommu clean
make -C sys/m68k/virt-nommu -j$(nproc) DEBUG=-g
```

Start QEMU stopped at the first instruction (`-S`) with a GDB server on port 1234 (`-s`), and
attach `gdb-multiarch` from a second terminal. GDB takes the architecture from the ELF:

```shell
qemu-system-m68k -M virt -cpu m68030 -m 16M -kernel sys/m68k/virt-nommu/unix.elf -nographic -s -S
gdb-multiarch -ex "target remote :1234" sys/m68k/virt-nommu/unix.elf
```

```
(gdb) break main
(gdb) break panic
(gdb) continue                  # stops in main, then continue again to stop in panic
(gdb) bt                        # panic called from main () at init_main.c:159
(gdb) info registers pc ps sp   # GDB names the status register "ps", not "sr"
(gdb) x/2i $pc
(gdb) x/4xw 0                   # vector table: initial SSP, reset PC, bus and address error
(gdb) kill                      # also ends QEMU
```

`break trap` catches every exception and interrupt; `p *tf` shows the trap frame
(`sys/m68k/frame.h`), with the vector offset in `tf_vector` (vector number times 4).
