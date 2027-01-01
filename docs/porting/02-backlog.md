# Backlog: milestone tasks

Target: RetroBSD on 68030 (no MMU), QEMU `virt`. See
[01-assessment.md](01-assessment.md) and [03-decisions.md](03-decisions.md).

Status legend: `[ ]` open, `[x]` done.

Milestones from M6 on were reorganised (D49-D51, D53, D54): the PIC32
cleanup (M6), bring-up platform (M7), memory model (M8) and networking
(M16) milestones were inserted, and the old M6, "Optional / future", was
split into M9-M17. "M6" in decisions D1-D48 means that old milestone.
The old M17, "Future", was split into M17 (applications) and M18
(hardware) (D64).

## M0: Project setup
- [x] Create `retrobsd-68k` branch
- [x] Add `docs/porting/` (assessment, backlog, decision record)
- [x] Install `gcc-m68k-linux-gnu`, `binutils-m68k-linux-gnu`, `qemu-system-misc`
      (Debian has no `qemu-system-m68k` package; m68k is in `qemu-system-misc`)
- [x] Record toolchain and QEMU versions; verify `-M virt -cpu m68030`
      (see D10 in [03-decisions.md](03-decisions.md))
- [x] Freestanding smoke tests (`docs/porting/smoke/`): `hello` boots and prints
      on the Goldfish TTY, `fpu` checks hardware floating point (D12)
- [x] Add GDB (`gdb-multiarch`) and `make check` to validate the tooling setup
- [x] Source layout (D13): create the `sys/m68k/` and `sys/m68k/virt/` skeleton
      with a README, plus `src/libc/m68k/` and `src/startup-m68k/` directories.
      Add stubs only where a directory would otherwise be empty. Leave all
      reference code (`sys/pic32/`, `src/libc/mips/`, ...) untouched
- [x] Build-file approach (D14): convert `target.mk`, `sys/pic32/Makefile.kconf`
      and `clang-config.mk` in place, as the first step of M1 (the M1 tasks
      below are already worded for this); `clang-config.mk` is kept for now
- [x] Branch policy (D15): `retrobsd-68k` stays the long-lived branch on the fork
      and `master` an untouched upstream snapshot; nothing to implement beyond
      keeping to it (accepted)

## M1: Build system and sizing
These tasks assume the in-place approach proposed in M0 (D14): the existing build files
are converted for m68k, not duplicated, and the PIC32 build stops working.
- [x] Convert `target.mk` in place to GCC: `CROSS = m68k-linux-gnu-`,
      `-mcpu=68030 -m68881` and the freestanding flags from D10; remove the
      Clang/LLVM variables and `include clang-config.mk` (verified: `libc/gen`
      compiles to big-endian m68k ELF; `MACHINE` and the linker script are
      still MIPS, see tasks below)
- [x] Convert `sys/pic32/Makefile.kconf` (the kernel build template) the same
      way, then regenerate the board `Makefile`s via `kconfig` (verified:
      `kconfig` builds with `byacc`; `explorer16` and `olimex` regenerated
      with GCC and no Clang/ihex/pic32prog references)
- [x] Delete `clang-config.mk` once nothing includes it (only the PIC32
      `sys/pic32/attic/*/Makefile` still do)
      Done in M6 (D54), with `sys/pic32/`.
- [x] Set `MACHINE = m68k`, retarget the `include/machine` symlink to
      `../sys/m68k` and remove `include/pic32` (D13) (`target.mk`, `cross.mk`; `src/` now descends into
      `startup-m68k` and `libc/m68k`, which have no Makefiles yet)
- [x] Create the minimal `sys/m68k/` headers needed to compile `sys/kernel/`:
      `machparam.h`, `cpu.h`, `float.h`, `limits.h`, `elf_machdep.h` and
      `debug.h`, plus an m68k `label_t` in `sys/include/types.h` (D16).
      `float.h`/`limits.h` values are checked against GCC's predefined macros.
      `endian.h`, `types.h` and `net_mac.h` are not needed (only included under
      `__OpenBSD__`, `!_SYS_TYPES_H_` or `INET`). Trial compile: 47 of 51
      `sys/kernel/*.c` build; the rest need the trap frame (M3) or K&R fixes.
      GCC's default 2-byte `int`/`long`/pointer alignment is kept (D17).
- [x] Create `sys/m68k/files.kconf` (machine-independent section copied from
      pic32, `m68k/*` section written fresh, listing only existing files),
      `devices.kconf` and `Makefile.kconf`. Done: the `m68k/*` section and
      `devices.kconf` are still empty (no m68k sources or block drivers yet);
      `Makefile.kconf` moved from `sys/pic32/` (D14) without the PIC32
      `devcfg.c`/`*.hex` rules; `newvers.sh` copied. `tools/kconfig` accepts
      `architecture "m68k"`. A board `Config` needs a `config ... root on`
      device from `devices.kconf` before kconfig emits a link target.
- [x] Replace `src/elf32-mips.ld` and the `elf32ltsmip` linker emulation with
      `-m m68kelf` and two ELF32 m68k linker scripts: `src/elf32-m68k.ld`
      (userland) and `sys/m68k/virt/kernel.ld` (kernel)
      Done: `target.mk` and `src/Makefile` use `elf32-m68k.ld` (`elf32-mips.ld`
      kept, D13). Userland: linked at `USER_DATA_START`, text (RX) and
      data+bss (RW) as two `PT_LOAD` segments for `elf2aout`, `_end` for
      `sbrk`. Kernel: `.vectors` at 0, image from `0x400`, `u0`/`u`/`u_end`
      at the top of the region (D16), asserts the image ends below `u0`.
      Verified: the `hello` and `fpu` smoke tests boot on QEMU with
      `kernel.ld`, and the 47 compiling `sys/kernel` objects link to ~70 KiB.
      The a.out conversion is untested: `elf2aout` cannot read big-endian ELF
      yet (M4).
- [x] Compile `sys/kernel/*.c` with GCC (no link); record the error/warning count.
      Result via a kconfig-generated board Makefile (`-Wall -Werror`): 45 of
      48 standard files plus `ioconf.c` compile with no warnings. The other
      3 fail (37 errors) only on the MIPS trap frame: `exec_subr.c`,
      `sys_process.c` (`FRAME_*`, `ST_RP` from `sys/pic32/io.h`) and
      `sys_pipe.c` (`#error` for unknown architecture); these move with the
      trap frame to M3. Optional `subr_log.c` (K&R `-Wimplicit-int`, missing
      `struct devspec`) and `tty_pty.c` were not built (since fixed, see
      the K&R task).
- [x] Fix K&R/`-Werror` issues surfaced by GCC; pin the C dialect
      Done for the target libraries and the kernel. `-std=gnu99` is pinned.
      Survey: each libc subdirectory built with its own Makefile; all other
      target libraries were already clean. Fixed:
      - `src/libc/gen`: `abs.c`, `insque.c`, `remque.c` (no return type),
        `valloc.c` (undeclared `getpagesize`); not in the `gen` Makefile yet.
      - `signal.h` set macros (`sigemptyset`, ...) tripped `-Wunused-value`
        in `abort.c`, `popen.c`, `system.c`, `siginterrupt.c`, `signal.c`
        and `pause.c`: removed in favour of the `sigsetops.c` functions
        (D19), whose `sigismember` was also fixed (it tested the inverted
        mask). Checked on QEMU (68030).
      - `isinf.c`, `isnan.c`, `modf.c` (strict aliasing, swapped words in
        `modf`) and the PIC32-only `double`-to-`float` aliases in `isinff.c`,
        `isnanf.c`, `modff.c`: fixed by cherry-picking upstream `e7a6580`,
        which builds the real double versions. Checked on QEMU (68030).
      - `sys/kernel/subr_log.c` and `tty_pty.c`: removed the unreferenced
        `struct devspec` tables left behind by upstream `5cb608d`, declared
        the K&R `unused` parameters and dropped a dead `msg_bufc` check.
        With `LOG_ENABLED` and `PTY_ENABLED`, 48 of 51 `sys/kernel` files
        compile; the other 3 need the trap frame (M3).
      Userland programs are not covered; see M5.
- [x] Trim `src/cmd/Makefile` for m68k: exclude native compilers and tools
      (`as`, `ld`, `aout`, `ccom`, `lcc`, `lccom`, `smlrc`, `adb`, `nm`, `size`,
      `strip`, `ar`, `ranlib`, ...)
      Done (D8, D18): `adb aout ar as cc cpp lcc lcpp ld nm ranlib smallc
      smlrc`, `size`/`strip` and the PIC32 hardware demos (`adc-demo`,
      `glcdtest`, `portio`, `pwm`, `wiznet`) are kept as commented-out
      `SUBDIR +=` / `STD +=` lines; uncommenting one re-enables that group
      (checked with `make -n` both ways). `ccom`/`lccom` were never built. A
      real build needs `crt0`, libc and `elf2aout` (M4/M5).
      `rootfs.manifest` still names the disabled programs (see M4).

## M2: Hello from the kernel
Goal: the kernel links, boots on QEMU and stops in
`panic("No root filesystem found!")`; that `panic()` output is the proof of
life (no separate banner). There is no disk yet (D20).
- [x] Add the `sys/m68k/virt/` board `Config` with the root stubbed as
      `root on major 0 minor 0`, swap on `major 0 minor 1` (D20); generate
      the board `Makefile` with `kconfig`. Add a minimal m68k `devsw.c`
      whose block major 0 is a "no disk" entry that fails to open
      Done. kconfig crashed on a raw major/minor with an empty
      `devices.kconf` (`devtoname()` NULL dereference); it now names such
      devices `major N minor M`. `devsw.c` keeps the PIC32 major numbers;
      it compiles, and still references the console (`cn*`, step 4), the
      swap devices (`sw*`, `swc*`) and `mmrw`, which are ported from
      `sys/pic32/swap.c` and `mem.c` or stubbed by the `stubs.c` step
- [x] `startup.S`: vector table (every vector to a default handler that
      prints the vector number and halts), supervisor stack, BSS clear,
      jump to `main`
      Done (`sys/m68k/startup.S`). The default handler `badvec` calls
      `badtrap(vector, pc, sr)`, which `machdep.c` provides. If `main`
      returns, startup halts. Covered by the `startup` (BSS clear, stack,
      VBR) and `badvec` (`trap #15` reaches `badtrap` with vector 47, PC
      and SR) smoke tests in `make check`.
      M3 task 1 replaced `badvec`/`badtrap` and their test with the trap
      entry in `sys/m68k/locore.S`.
- [x] Minimal `machdep.c`: `startup`, `kconfig`, `boot`/halt (QEMU
      `virt-ctrl` power off), `spl*` via the status register IPL (D16),
      no-op `clkstart`
      Done (`sys/m68k/machdep.c`, device addresses and bootinfo records in
      `sys/m68k/virt.h`). `spl*` were already inline in `machparam.h`.
      `startup` reads `physmem` from the QEMU bootinfo memory chunk;
      `boot` writes `virt-ctrl` HALT (QEMU exits with status 0) or RESET;
      `idle` uses `stop #0x2000`; `udelay` busy-waits on the Goldfish RTC;
      `badtrap` prints and panics. Also ported unchanged from PIC32: the
      kernel tables, `ffs` (with `bfffo`), the string and memory routines
      and `copyin`/`copyout` (range checks against the fixed user region,
      no fault recovery). Covered by the `bootinfo`, `kstring`, `useraddr`,
      `udelay` and `halt` smoke tests in `make check`, which link
      `machdep.c` with kernel stubs (`smoke/ktest.c`)
- [x] Goldfish TTY console: polled `cnputc` only; the interrupt-driven tty
      side is M3
      Done. `sys/m68k/cons.c` is `sys/pic32/cons.c` unchanged; the driver
      `sys/m68k/gftty.c` (`device gftty0` in `Config`, char major 6 as
      `UART_MAJOR`, console `/dev/tty0`) writes output bytes as soon as
      they are queued and reads input by polling in `gfttygetc`. `startup`
      calls `gfttyinit` to keep the device interrupt off. Checked on QEMU
      with a throwaway harness: probe message, `printf` through `cnputc`,
      `cngetc` input. Not in `make check`: the kernel boot test (step 6)
      covers console output
- [x] `sys/m68k/stubs.c`: every remaining undefined symbol panics with "not
      implemented", so the kernel links (D20). The three trap-frame files
      (`exec_subr.c`, `sys_pipe.c`, `sys_process.c`) get placeholder
      `FRAME_*` definitions or stay out of the M2 link
      Done. The three trap-frame files stay out of the M2 link (commented
      out in `files.kconf`): placeholder `FRAME_*` values would compile
      silently wrong code. `stubs.c` stubs their symbols plus `setjmp`/
      `longjmp`, `sendsig`/`sigreturn`, `nosys`, `sc_msec`, `ucall`/
      `ufetch`/`ustore`, `cpu_sysctl` and `pipeops`; `icode` is an empty
      blob. `mem.c` and `swap.c` are copied unchanged from PIC32 instead of
      stubbed. `unix.elf` links (76 KB text) and on QEMU prints the banner,
      `gftty0` probe and `panic: No root filesystem found!`, then halts
      with exit status 0. Checked by hand; step 6 adds it to `make check`
- [x] Kernel boot test in `make check`: expect the `panic()` message
      Done: the `kernel` smoke test runs `make` in `sys/m68k/virt` and
      boots `unix.elf`, expecting `panic: No root filesystem found!` and
      QEMU exit status 0. Mutation-tested (build error, no halt, earlier
      panic). This found a kconfig bug: the generated `unix.elf` rule put
      the objects after `SYSTEM_DEP`'s order-only `|`, so editing a source
      rebuilt its object but never relinked the kernel. Fixed in
      `tools/kconfig/mkmakefile.c` (objects first)
- [x] Document the QEMU invocation and a GDB recipe
      Done in `docs/porting/README.md` ("Running a kernel image on QEMU",
      "Debugging the kernel with GDB"), checked against `unix.elf`: debug
      build with `make DEBUG=-g` (same as `kconfig -g`, no Makefile
      change), QEMU `-s -S`, `gdb-multiarch` breakpoints on `main` and
      `panic`, registers and the vector table

## M3: Traps, syscalls, scheduling
M3 ends when the machine-dependent kernel code exists, `stubs.c` is gone and
each part is proven by its own smoke test; the kernel boot test still ends at
the D20 root filesystem panic. Running process 1 is M4 (D21). Tasks are in
implementation order; each lists the tasks it depends on. The tasks were
renumbered after D24; D22 and D23 use the old numbers (old 4, 5, 6, 7, 8,
10, 11 are now 5, 6, 7, 8, 4, 11, 10).

- [x] 0. Record the M3 decisions: trap frame layout (D22: `struct
      trapframe` over the hardware frame, NetBSD style), syscall ABI (D23:
      `trap #0`, number in `d0`, arguments on the user stack, results in
      `d0`/`d1`, carry set and `errno` in `d0` on error) and the
      PIC32-only syscalls and `cpu_sysctl` (D24: `ustore`/`ufetch`/`ucall`
      removed, slots 152-154 reserved)
- [x] 1. Exception and trap handling (`exception.c` equivalent: `trap.S`,
      `trap.c`): `sys/m68k/frame.h` with `struct trapframe` (D22), and
      `u.u_frame` in `user.h` becomes `struct trapframe *`, set on traps
      from user mode. Common entry and exit through the trap frame, kernel
      faults print the registers and panic. Includes the FPU exception
      vectors and the line-F trap, posting `SIGFPE`/`SIGILL` (D12). Smoke
      tests: illegal instruction gives a register dump; user-mode faults
      post the right signal; bus error and FPU exception handling run on
      hand-built frames, since QEMU raises neither (D25)
      Done. `sys/m68k/frame.h` and the `PSL_*` bits in `machparam.h`;
      the entry and exit code is `sys/m68k/locore.S` (named so its object
      does not clash with `trap.o`): `trapentry` for every vector but the
      FPU exceptions, `fpfault` (`fsave`, `fpfault_clear()`, `frestore`)
      for vectors 48-54, and `trapret`, which applies `tf_stackadj`.
      `sys/m68k/trap.c` sorts by vector: interrupts are reported as stray
      until task 2, kernel faults dump the registers and panic, user
      faults post the signal and run the PIC32 return path (signals,
      `setpri`, `swtch`, `addupc`). User bus and address errors are
      trimmed to format 0 (D26). `trap #0` gave `SIGILL` until task 5.
      Smoke tests `ktrap`, `uill`, `upriv`, `utrace`, `udivz` on QEMU and
      `buserr`, `ufpe`, `fpbiu` on hand-built frames; `run.sh` now
      reports build failures instead of reusing stale objects
- [x] 2. Goldfish PIC and RTC 1 alarm as the clock tick (D27; IPL 6, alarm re-armed
      each tick, `hardclock`); `spl*` stay two-level (D16). Time of day from
      RTC 2 at boot: a machine-dependent `inittodr(base)` called from
      `init_main.c` in place of `time.tv_sec = fs->fs_time`, falling back to
      the root filesystem time if the RTC reads earlier than it. Smoke tests,
      one each: ticks advance at `HZ`; a `timeout()` callback fires (linking
      the real `kern_clock.c`); `inittodr` reads RTC 2. Depends on 1.
      Done: `sys/m68k/clock.c` (`clkstart`, `clockintr`, `inittodr`), PIC
      dispatch in `intr()` (`trap.c`; unhandled sources are disabled),
      `startup()` masks all PIC sources; smoke tests `tick`, `callout`, `todr`
- [x] 3. Context switch: `setjmp`/`longjmp` with the `u`/`u0` swap, including
      the user FPU state (`fsave`/`fmovem`, `fmovem`/`frestore`) kept in the
      `u` area (D12). First check that QEMU's 68030 supports `fsave`/
      `frestore`. Smoke test: two contexts switch, the `u` area and FP
      registers survive. Depends on 1
      Done: it does not (D28). `setjmp`/`longjmp`/`savefpu` in
      `sys/m68k/locore.S`; `label_t` gains the PC, `struct user` the
      `u_fpstate` save area; `fork()` calls `savefpu()` before `swapout()`;
      the `virt` board sets `FPU_NO_FSAVE`; smoke tests `swtch`, `fpswtch`.
      FPU reset on `exec` is left to task 6, FPU state in the signal
      frame to task 7
- [x] 4. `copyin`/`copyout` exist (M2 `machdep.c`) but only range-check;
      review them against the user region before the syscall path relies
      on the same check for its arguments
      Done: `baduarange`/`badkrange` compare the length with the room left
      in the region (the old `a + n - 1` check let a huge length wrap
      around, and rejected zero-length copies at the region start); used
      by `copyin`/`copyout`, `ioctl`, `physio` and `/dev/mem`. `rwuio`
      now checks each user `iovec`, and `namei` copies user names with
      the new `copyinstr`, which stops at the region end. Smoke test
      `useraddr` extended. There is no hardware protection without an
      MMU: these checks catch bad arguments, not hostile code
- [x] 5. `trap #0` syscall path, `nosys`, `sc_msec`. Smoke test from user
      mode: arguments, results in `d0`/`d1`, carry on error, restart.
      Depends on 1 and 4
      Done: `syscall()` in `sys/m68k/trap.c` per D23 (arguments by
      `copyin` from `usp + 4`, `EFAULT` past the user region; the handler
      runs under `setjmp(&u.u_qsave)`); `trap #1`-`#15` still give
      `SIGILL`. `d1` is left alone: only `pipe()` sets it, through
      `u_frame` (task 6). `nosys()` in `trap.c`, `sc_msec()` in
      `clock.c` from a tick count (5 ms resolution); both stubs removed.
      Smoke tests `sysargs`, `sysret`, `sysrestart`, `nosys`, `msec`
- [x] 6. m68k trap frame users (D22): `exec_subr.c` (`exec_setupstack`,
      `exec_clear`; the m68k ABI passes `argc`/`argv`/`envp` on the
      stack), `sys_process.c` and the pipe return value in `sys_pipe.c` use
      the `struct trapframe` fields. Re-enable the three files in
      `sys/m68k/files.kconf` and drop their stubs from `stubs.c`. Depends
      on 1 and 5
      Done: exec enters user mode with `sp` at `argc` and the `argv`/`envp`
      vectors above it (D30); this also fixes PIC32's `argv` reservation,
      which was four times too large. `exec_clear` zeroes the registers
      and SR and resets the FPU through a zeroed `u_fpstate` and the new
      `restorefpu`. `pipe()` returns the write descriptor in `d1`.
      `procxmt` reads `u` at any even offset (the PC is 2-byte aligned),
      writes only `d0`-`a7`, PC and the user SR bits, and `PT_STEP` sets
      `PSL_T`. Smoke tests `execstack`, `execclear`, `pipe2`, `ptrace`
- [x] 7. Signals: `sendsig`/`sigreturn` with an m68k `sigcontext` that also
      holds the FPU state (D12). Smoke test: signal frame round trip in user
      mode. Depends on 3 and 5
      Done: `sys/m68k/signal.c` per D31. `sigcontext` holds every
      register, a flags word and `struct fpstate` (moved to
      `<machine/fpu.h>`); the frame is built in the kernel and copied out.
      The handler gets a reset FPU and a format 0 frame without tracing;
      `sigreturn` refuses unknown flags, an odd PC and FPU frames
      `frestore` would reject. Stubs removed; `stubs.c` holds only
      `icode`. Smoke tests `sigframe`, `sigreturn`, `sigfpu`, `sigfault`
- [x] 8. Process 1 entry: m68k `icode`, and `startup.S` enters user mode at
      `USER_DATA_START` when `main` returns in process 1, as PIC32's reset
      code does. Smoke test: user code runs and its `exit` syscall is
      handled. Running `init` itself is M4 (D21). Depends on 3 and 5.
      Done (D32): `startup.S` resets the kernel stack, sets `usp` to
      `USER_DATA_END`, clears the registers and `rte`s to user mode at
      IPL 0; `icode` is position-independent code in `startup.S` that
      builds `argv` on the user stack, execs `/sbin/init` and exits with
      the error. `stubs.c` is deleted. Smoke tests `uentry`, `icode`
- [x] 9. Goldfish TTY receive interrupt (PIC 1, source 32) feeding
      `ttyinput`, so `read()` on the console works. Depends on 2.
      Done (D33): `gfttyintr` passes all buffered input to `ttyinput` in
      32-byte batches; the first open enables the interrupt, as PIC32's
      `uartopen` does; `intr()` dispatches it and runs every handler at
      IPL 7, so handlers do not nest. Smoke tests `ttyrx`, `ttyrxopen`,
      `intrnest`; the path through `tty.c` to `read()` is checked when
      `init` runs (M4)
- [x] 10. 68030 caches off (D34): `_start` clears and disables both
      caches through `CACR`, whatever the bootloader left; enabling them
      is an M11 task (done, D99). Smoke test `cacr`: with every cache bit set before
      `_start` runs, the enable bits read 0 after boot and the clear bits
      were written
- [x] 11. Remaining stubs: `sys/m68k/stubs.c` is empty and removed (D20);
      done with task 8 (D32). Already done (D24): `ucall`/`ufetch`/
      `ustore` removed, `cpu_sysctl`
      in `sys/m68k/sysctl.c`; its smoke test (`sysctl` from user mode for
      each id) needs the syscall path of task 5. Depends on 3 and 5-8.
      Done (D35): `__sysctl()` no longer requires root for
      `CTL_MACHDEP`, so `CPU_NLIST` (`knlist` in `ps` and friends) works
      for ordinary users. Smoke tests `consdev`, `errmsg`, `nlist`

## M4: Storage and filesystem (endianness work)
- [x] virtio-mmio block driver `vd` (D36), MBR parser in
      `sys/m68k/disklabel.c`; add it to `devices.kconf` and switch the
      board `Config` root and swap from the D20 stub to it. Smoke tests
      `vdprobe`, `vdread`, `vdwrite`, `vdpart`
- [x] Endianness audit (D37). Findings, each covered by a task below:
      `fsutil` writes the filesystem little-endian; `check.c` and
      `fsutil.c` read indirect blocks as 16-bit block numbers; the MBR is
      read and written with host-order casts; `elf2aout` reads and writes
      in host order; `sys/kernel/exec_elf.c` accepts only little-endian
      MIPS; there is no `machine/endian.h`, and `htonl`/`htons` exist
      only as MIPS assembly; `<sys/wait.h>` decodes the status through
      LSB-first bitfields; `adventure.dat`, `fortunes.dat`, `cards.pck` and
      `retroImage` are committed little-endian struct dumps. Checked and
      unaffected: the kernel (apart from `exec_elf.c`), the `FSMAGIC`
      constants, `dev_t` in device inodes, zoneinfo (`zic` and `ctime.c`
      use explicit big-endian), `bogdict` and the text files, the libc
      and libm IEEE unions (`isinf`, `isnan`, `modf`, `fmod` split a
      64-bit integer with shifts), and `tar`, `compress` and `swab`
- [x] Audit struct layout (2-byte `int` alignment, D17). Offsets taken
      from `m68k-linux-gnu-gcc` match what the host tools write, field by
      field: `struct fs` (all 32-bit, `fs_magic2` at 1020, 1024 bytes),
      `fblk` (count then 200 block numbers), `dinode` (two 16-bit fields,
      then 32-bit, 64 bytes), `direct` (32/16/16 then name) and the a.out
      `exec` header (eight 32-bit words, same in `elf2aout`). `stat` and
      `utmp` have no padding and are only written on the target. Only the
      byte order changes. Found, not used by the build: `elf2aout -s`
      writes 4.4BSD `nlist` records, while libc `nlist()` parses
      RetroBSD's compact records (length, type, little-endian value,
      name) and `include/nlist.h` declares a third layout; executables
      carry no symbols (`a_syms` is 0)
- [x] `fsutil` writes big-endian (D37), converted in place:
      - `superblock.c` `fs_read16/32`, `fs_write16/32` assemble big-endian;
      - open-coded little-endian shifts in `block.c` (indirect free),
        `create.c` (root and `lost+found` directories) and `inode.c`
        (`fs_dirent_pack`/`unpack`) use the helpers;
      - raw host `unsigned` arrays for free-list blocks (`block.c`
        `fs_block_free`, `fs_block_alloc`) and indirect blocks (`inode.c`
        bmap) are converted on read and write;
      - fix the latent bug: `check.c` `scan_indirect_block` and
        `fsutil.c` `print_*indirect_block` read indirect entries as 16-bit
        numbers; make them 32-bit;
      - the MBR (`superblock.c` partition table, `fsutil.c`
        `--repartition`) uses explicit little-endian helpers.
      Host tests: `--new`, `--add`, `--extract` round trip and `--check`;
      the superblock magic reads `<<SF` on disk.
      Done: helpers `fs_get32/16`, `fs_put32/16`, `mbr_get32/put32` in
      `bsdfs.h`; `fs_read_block32`/`fs_write_block32` convert free-list
      and indirect blocks; `fs_dirhdr_read`/`write` replace the raw
      directory header structs. Also fixed `print_triple_indirect_block`,
      which called the single-indirect printer. Smoke test `fsutil`
      (host only): `--check` must print no errors, and the independent
      big-endian reader `smoke/bsdread.c` reads a 66 MB file whose blocks
      pass 65535 and follows `..` of `/` and `lost+found`. Mutation-checked:
      each helper reversed, raw block and header I/O, the 16-bit indirect
      scan and the single-byte `..` inode all fail it
- [x] Kernel mounts an `fsutil` image (smoke test): a small image with an
      MBR, a root partition and a file; the kernel mounts `vd0a` as root
      and reads the file back. This test is the one that proves the
      `fsutil` and kernel formats match. Depends on the `fsutil` task;
      replaces the D20 root panic.
      Done: smoke test `rootfs`. The image holds `/dev/console`, a 6.5 KB
      `/etc/motd` (read through an indirect block) and `/sbin/init` from
      `smoke/rootinit.S`, which copies the file to the console and halts;
      the image passes `fsutil --check` afterwards. The `kernel` test still
      boots without a disk and expects the root panic. Fixed on the way
      (D38): `vd` takes byte counts that are not whole sectors (test
      `vdbytes`), and `swtch()` no longer mistakes process 0 for a user
      process while the boot-time `newproc()` swap-out sleeps
- [x] `elf2aout` for m68k (D37, D39): read big-endian ELF32 with `EM_68K`;
      write the a.out header and symbol table big-endian; set the m68k
      a.out magic. In the kernel, `exec_elf.c` checks `ELFDATA2LSB` and
      `EM_MIPS`: change it to `ELFDATA2MSB`/`EM_68K`, or drop the ELF exec
      path (decide in the task). The `-s` symbol-file mode is not used by
      the build and its format does not match libc `nlist()`: leave it
      unconverted or remove it. Host test: convert a smoke-test ELF and
      check the header fields. Then build `smoke/rootinit.S` through
      `elf2aout` instead of its hand-written a.out header
      Done (D39). `elf2aout` reads every ELF field and writes the header
      through big-endian helpers and refuses anything but a 32-bit
      big-endian `EM_68K` executable; the header stays OMAGIC with
      machine ID 0; `-s` and the symbol translation are removed, and the
      section headers are no longer read. `exec_elf.c` stays in the tree
      but builds only with `options "EXEC_ELF"`. The `elf2aout` smoke
      test converts `aoutprog.S` (entry past the start, a gap before the
      data, odd sizes) and checks the header and the image; 7 mutations
      of `elf2aout.c` are caught. `rootinit.S` now has text, data and bss
      and goes through `elf2aout`
- [x] Run a static `init` as a user process (fixed user region, no MMU),
      moved from M3 (D21): a freestanding test `/sbin/init` (smoke-test
      style, raw `trap #0` syscalls) on the root image, which opens the
      console and writes to it. The real `/sbin/init` follows with the M5
      libc. Depends on the mount task and `elf2aout`.
      Done with the mount task: `smoke/rootinit.S` carried its own OMAGIC
      header at first; it now goes through `elf2aout`
- [x] Configure swap on `vd0b`; test that a process is swapped out and
      back in. Depends on `init`. Swap on `vd0b` is configured and the
      boot-time swap-out and swap-in of process 1's u area work (`rootfs`);
      still to test: a user process with data and stack segments swapped
      out and back in, including while it sleeps (D38)
      Done: smoke test `swap`. `/sbin/init` from `smoke/swapinit.c` (C,
      raw `trap #0` syscalls) forks; parent and child take 8 turns over two
      pipes, so each is swapped out and in while it sleeps, and both check
      patterns in data, bss and stack; the six patterns are then found on
      the swap partition. Fixed on the way (D40): `swap()` waits without a
      context switch, as the `u`/`u0` exchange corrupted u areas in
      flight. 5 mutations (the fix reverted, stack address, no stack
      swap-out, the `vd` tail copy, the data address) are caught
- [x] Swap to RAM (D41): a memory-backed block device `md` for swap, in
      `sys/m68k/` with entries in `files.kconf`/`devices.kconf`; storage
      is physical memory from `USER_DATA_END` to the bootinfo memory size,
      the strategy routine copies and completes at once, and `psize`
      reports the size. The `virt` `Config` swaps on `md0`. Smoke test:
      `swapinit.c` passes with swap on `md0` (a second test next to
      `swap`, which keeps `vd0b` covered through its own board config or
      a kernel built for it), and the banner shows the `md0` swap size.
      Depends on the swap task
      Done: `sys/m68k/md.c` on block major 1 (PIC32's `sramc` slot); the
      `virt` `Config` swaps on `md0` (15616 KB with `-m 16M`). Tests: `mdio`
      (driver: placement, byte counts, bounds), `mdswap` (`swapinit.c` on
      the board kernel; nothing reaches `vd0b`), and `swap` now relinks
      the board objects with swap on `vd0b`. 8 mutations of `md.c` and
      the swap device are caught; `>=` in the bounds test is equivalent

## M5: Libc and userland
- [x] m68k `crt0`, syscall stubs, `setjmp`/`longjmp`, `alloca`, signal trampoline
      Done (D42): `src/startup-m68k/crt0.c`, `src/libc/m68k/{sys,gen}` and
      the NetBSD string routines in `src/libc/m68k/string` (with the
      `sys/m68k/asm.h` shim); `alloca` is `__builtin_alloca`. Smoke tests
      `libcrt0`, `libstring`, `libsys`, `libsetjmp` and `libsignal`; every
      mutant of the stubs, `jmp_buf` saves, mask handling, trampoline and
      `crt0` offsets is caught
- [x] Byte order for userland (D37): `machine/endian.h` (`BYTE_ORDER ==
      BIG_ENDIAN`) in `sys/m68k`; `htonl`/`htons`/`ntohl`/`ntohs` as the
      identity in `src/libc/m68k` (MIPS has `gen/htonl.S`, `gen/htons.S`)
      Done: `sys/m68k/endian.h` (4.4BSD values) and
      `src/libc/m68k/gen/{htonl,htons}.c`; `htons`/`ntohs` keep only the
      low 16 bits of their `unsigned` argument. Nothing in the tree
      includes `<machine/endian.h>` yet; picoc tests the byte order at run
      time. Smoke test `libendian`; swapped bytes, a missing mask and a
      wrong `BYTE_ORDER` are caught
- [x] `<sys/wait.h>` (D37): rewrite `WIFEXITED`, `WEXITSTATUS`,
      `WTERMSIG`, `WIFSTOPPED`, ... with shifts and masks, and give
      `union wait` its big-endian field order; users are `sh`, `csh`,
      `cron`, `popen`, `system`. Test: a child's exit code and signal as
      seen by the parent
      Done: the macros read the status through `_W_INT` (an `int` or a
      `union wait`) with shifts and masks; under `__BYTE_ORDER__ ==
      __ORDER_BIG_ENDIAN__` the `union wait` fields come in reverse order
      after 16 bits of padding, so they sit at the same bits of `w_status`.
      Smoke test `libwait`: exit code, `SIGTERM`, `SIGQUIT` with a core
      dump, and a stop and continue, through the macros and the fields,
      and fields set by hand as `system()` does. All non-equivalent
      mutants are caught (masking `WIFSTOPPED` with 0177 differs only for
      signal 127)
- [x] Select the 64-bit integer runtime helpers from `src/libc/runtime/`
      (`divdi3`, `udivmoddi4`, ...); soft-float code is not used (D12)
      Done (D43): the 16 helpers GCC calls (division and modulo, shifts,
      64-bit integer to and from `float`/`double`); the shifts and
      conversions are added from compiler-rt 12.0.0, the version already
      in the tree. Soft-float objects are no longer built. Smoke test
      `libint64`; removing any helper, the big-endian word order, a
      conversion's sticky bit or its low word is caught
- [x] Audit FP-dependent libc/libm code (`atof`, `ecvt`/`gcvt`, `printf` `%f`,
      `libm`) for MIPS or soft-float assumptions; confirm hardware FP works.
      Word order is already checked (D37): the IEEE unions split a 64-bit
      integer with shifts and are byte-order neutral
      Done (D44): `HUGE_VAL` is +Inf instead of `FLT_MAX`, `fmod`'s word
      order follows `__BYTE_ORDER__`, `scanf` `%f` stores again
      (`HAVE_FLOAT`), `ldexp` no longer overflows at 2^1023, and
      `frexp(Inf)` no longer loops. Smoke test `libfp`; reverting each
      fix is caught
- [x] Build the reduced userland and the full root filesystem image;
      `fsutil --check` passes. Rename the disk nodes in `rootfs.manifest`
      and `etc/fstab` from `sd` to `vd` (D36). Drop the entries for
      programs disabled in `src/cmd/Makefile` from `rootfs.manifest`: the
      native toolchain (D8) `/bin/{adb,aout,ar,as,cc,cpp,lcc,lcpp,ld,nm,
      ranlib,scc,size,strip}`, `/libexec/{smallc,smlrc}`, `/include/smallc`
      and the smallc examples, and the PIC32 hardware programs (D18)
      (`fsutil` only warns on missing files). Leave out `adventure`,
      `fortune`, `monop` (`src/games/Makefile` `SUBDIR`) and `retroforth`
      (`src/cmd/Makefile` `SUBDIR`) with their manifest entries, data
      files and man pages: their data files are little-endian (D37) and
      come back in M14
      Done (D45): `make` builds everything and the image passes
      `fsutil --check`; smoke test `userland`
- [x] Fix `-Werror` failures in `src/cmd` and `src/games` as they are built.
      Already seen: `src/libc/net/rcmd.c` (missing `sys/socket.h`; `net` is
      not built), `games/warp/sig.c` (`gtty`), `games/hunt/driver.c`
      (`#else` tokens), `cmd/mail.c` and `cmd/cron/popen.c`
      (`-Wparentheses`)
      Done (D45): those are not built or now pass; the failures fixed were
      the `linux` macros, noreturn `exit`/`abort`, `abs`/`labs`/`fabs`,
      `scm`, `backgammon` and the big-endian `tip` union
- [x] Per-process memory limit: `MAXMEM` in `sys/include/param.h` is
      96 KB (PIC32 heritage), but the m68k user window is 256 KB
      (`USER_DATA_START`-`USER_DATA_END`). `exec_subr.c` refuses programs
      whose text, data, heap and stack exceed it and `kern_mman.c` caps
      `sbrk`; the banner prints it as "user mem". Derive it from the
      window (`USER_DATA_END - USER_DATA_START`, in `machparam.h`) and
      test that a program over 96 KB runs and that `sbrk` past the window
      fails
      Done (D46): `MAXMEM` is `USER_DATA_SIZE` in `machparam.h`; also fixed
      bss missing from the exec limit, `execve` losing `ENOMEM` to
      `ENOEXEC`, and libc `sbrk` returning the old break instead of -1.
      Smoke test `libmem`; reverting each fix is caught
- [x] Boot to a shell in QEMU; smoke test core commands
      Done (D47): smoke test `userland-e2e` logs in as root on the real
      `sdcard.img` and checks 25 command lines (text tools, `awk`, `bc`,
      `od`, `md5`, files, `diff`, `compress`, `tar`, jobs, `ps`, `df`,
      `cal`), then halts. Fixed `awk` (broken since the switch to flex)
      and set the hostname to `m68k`
- [x] Revisit `basic` PEEK/POKE (low priority): they are no-ops since the
      `ufetch`/`ustore` syscalls were removed (D24). Options: direct memory
      access, `/dev/mem`, or keep them disabled
      Done (D48): `INP`/`OUT` read and write a word through `/dev/mem`,
      which is now mode 0640, so only root can use them; `OUT` works at
      securelevel 0 (single-user) only. Also fixed `/dev/null`, `/dev/zero`
      and `/dev/tty`, whose manifest mode `666` was read as decimal.
      Smoke test `basic`

## M6: PIC32 cleanup

PIC32 is abandoned (D11) and the m68k port no longer needs its code as a
working reference: git history keeps it. Remove as much of the stale
PIC32 and MIPS content as possible before the next milestones, so that
searches, `clangd` and the docs only show the m68k system (D54).

- [x] Inventory the PIC32 and MIPS content, with paths: `sys/pic32/`
      (boards, drivers, `attic/`), `src/libc/mips/`, `src/startup-mips/`,
      `src/elf32-mips.ld`, `clang-config.mk`, the PIC32-only libraries and
      programs (D18: `libgpanel`, `libwiznet`, the hardware programs) with
      their `rootfs.manifest` entries and man pages, `tools/` and
      Makefile references, `#ifdef` branches for PIC32 or MIPS in
      `sys/kernel/`, `sys/include/`, `include/` and `src/`, and the
      PIC32 parts of `README.md`, `CLAUDE.md` and `docs/`. Classify each
      as remove, convert, or keep (with the reason, for example a driver
      or an idea still to be ported)
      Done. Removed: `sys/pic32/`, `clang-config.mk`, `tools/build/`
      (pic32prog flash targets), `src/libc/mips/`, `src/startup-mips/`,
      `src/elf32-mips.ld`, `lib/` (the disabled host build of the MIPS
      binutils), `libgpanel`, `libwiznet`, `libicache`, the hardware
      programs `adc-demo`, `glcdtest`, `portio`, `pwm`, `wiznet`, their
      headers (`sys/include/{glcd,gpanel,gpio,picga,pwm,skel,spi}.h`,
      `include/wiznet/`), the hardware examples in `share/examples/`
      and 78 `rootfs.manifest` lines. Converted: `tools/kconfig` (m68k
      only), the `__mips__` branches in `sys_pipe.c` and `types.h`, the
      `user.h` comment, and `hw.machine`/`hw.model` (`pic32`/`mips` →
      `m68k`/`mc68030`, checked by `userland-e2e` with `uname -m`). Kept:
      the native compiler and binutils sources and their examples
      (`src/cmd/{adb,aout,ar,as,cc,cpp,lcc,lcpp,ld,nm,ranlib,smallc,smlrc,
      ccom,lccom,size,strip}`, `include/smallc`,
      `share/examples/{smallc,asm}`) until M17 (D55); the empty PIC32
      major numbers in `sys/m68k/devsw.c` (renumbering changes `/dev`);
      provenance comments in `sys/m68k`; `src/libtcl` and `src/cmd/tcl`
      (portable, not built); compiler-rt's `src/libc/runtime/int_lib.h`
      (upstream code)
- [x] Remove the PIC32 kernel side (`sys/pic32/` and its kconfig
      remnants); `make` and `make check` pass
- [x] Remove the MIPS userland side (`src/libc/mips/`,
      `src/startup-mips/`, `src/elf32-mips.ld`) and `clang-config.mk`
      (closes the M1 task); `make` and `make check` pass
- [x] Remove the PIC32-only libraries and programs, with their build,
      manifest and man page entries; the root image passes `fsutil
      --check` and `make check` passes
- [x] Remove dead PIC32 and MIPS conditionals in shared code, one area per
      commit; `make check` passes
- [x] Rewrite the docs for the m68k system: `README.md`, the PIC32
      reference section of `CLAUDE.md` (build, kconfig, layout and the
      three build configurations, as they now are on m68k), and the
      working rules that protect PIC32 code (D11, D13)
- [x] Tag the cleaned tree `m68k-qemu-virt-baseline` (a local annotated
      tag; the owner pushes it) once `make check` passes, as the QEMU
      `virt` baseline before the board work
      Done: on `3e27164`, `make check` 68/68.

## M7: Bring-up platform

Choose the emulator for the first board before any board work. It must
validate what QEMU's 68030 cannot (D25): bus and address error frames,
FPU exceptions, `fsave`/`frestore`, `rte` format errors and the PMMU.
WinUAE was assumed (D7, D25), but it may be heavy to drive from the agent
workflow (D49). The choice also picks the first board: the Amiga for the
UAE family, the Atari TT030 for Hatari and ARAnyM.

Candidates (D61: only stock WinUAE is evaluated):
- Hatari, with TT emulation and the PMMU enabled (68030): deferred until
  its CPU core is rebased onto WinUAE 6.1.1, and the TT030 with it
- WinUAE, stock
- WinUAE forks: not evaluated
- FS-UAE: not evaluated
- ARAnyM: not evaluated

Requirements:
- Runs on Linux, and can be scripted for `make check` (headless boot,
  console capture, exit on halt)
- A competent remote debugger usable from the agent workflow, CLI or MCP
  (for example a GDB stub or a debugger console): breakpoints, registers,
  memory, stepping
- MMU emulation accuracy: the 68030 PMMU and the exception behaviour in
  D25, checked with a probe rather than taken from documentation

- [x] Add the CPU documentation under `docs/hardware/`: the Motorola
      68030, 68881/68882 and PMMU references (user's manuals), which the
      evaluation probes below and the M9-M12 code are written against.
      Check each document's licence: commit those that may be
      redistributed, and link to the others with a short summary of what
      is used from them. Index it in `docs/hardware/README.md` and link
      that from `CLAUDE.md`
      Done (D57): MC68030UM, MC68000UM, M68000PRM and MC68881UM may not
      be redistributed, so they are linked with section summaries and
      fetched by `docs/hardware/fetch.sh` into the gitignored
      `docs/hardware/pdf/`.
- [x] Add the hardware references for both candidate boards to
      `docs/hardware/` before the evaluation, on the same licence terms:
      the Amiga Hardware Reference Manual and the Atari TT030
      hardware documentation
      Progress: the Amiga HRM and the Rigid Disk Block documentation are
      copied from the Amiga Developer CD v2.1 by `docs/hardware/fetch.sh`
      (D58), and it downloads the WD33C93A/B SCSI data sheets and the
      public Gayle specification and the Fat Gary and Ramsey
      specifications (D57); a later, non-public Gayle revision is checked
      when placed by hand (D59). The undocumented Amiga parts (SCSI DMA,
      clocks) map to NetBSD sources in `docs/hardware/netbsd-references.md`
      (D60), together with the loader, clock tick, serial and keyboard
      code for M9-M10; Super Buster and accelerator boards are deferred.
      For the Atari TT030 `fetch.sh` downloads the TT030 Hardware
      Reference Manual, Developer's Notes, TOS and AHDI release notes,
      the ST hardware specification, the Pexec, GEMDOS and BIOS
      documents, the Atari Compendium and the MC68901, NCR 5380, Z85C30,
      MC146818, MC6850, ikbd and WD1772 data sheets into
      `docs/hardware/pdf/atari/`; NetBSD's `sys/arch/atari` is mapped in
      `netbsd-references.md`. EmuTOS is GPL and not a reference (D60).
- [x] Evaluate each candidate against the requirements: version, how it
      is installed or built on Debian, its debugger interface, and which
      D25 behaviours it emulates (probe where feasible). For the Amiga
      candidates probe whether Fat Gary's bus timeout in bus error
      mode is emulated (by default the A3000 ends an access to nothing
      with a DSACK timeout, not a bus error) and whether the A3000 SCSI
      controller (SDMAC and WD33C93) is; and whether an A600/A1200 can be
      configured with a full 68030 (PMMU, with an FPU) and Gayle IDE, and
      how it ends an access to nothing. For the Atari candidates probe
      whether an access to nothing gives a bus error (the TT's 16 µs bus
      timer), whether the NCR 5380 with the TT's SCSI DMA, both MFPs and
      the SCC are emulated, and whether TT RAM can be configured; check
      which CPU ARAnyM emulates (a 68040 would rule it out, D25).
      Emulator source may be read to
      check its behaviour (D60). Record the results in a comparison table
      under `docs/porting/`
      Progress: only stock WinUAE is evaluated (D61); results are in
      `docs/porting/04-emulators.md`. WinUAE 6.1.1 runs natively on Linux
      and its GDB stub works with `gdb-multiarch`. Probes show address
      errors, FPU exceptions, `fsave`/`frestore`, illegal instructions and
      PMMU faults with the right frames, and Fat Gary's bus timeout gives
      bus errors on the A3000 chip set; the A1200 chip set gives none.
      It runs with no display through SDL's dummy drivers and the AROS
      ROM, and the probes, with `rte` format errors, run as `make check`
      tests (D62). The A3000 SDMAC and WD33C93 and the A600/A1200 Gayle
      IDE are emulated: a WD33C93 register reads back on the A3000 chip
      set and the Gayle ID reads `$D1` on the A1200.
- [x] Run the CPU probes on WinUAE in `make check`: address error, Fat
      Gary bus error, PMMU fault, FPU exception, `fsave`/`frestore` and
      `rte` format error tests, skipped without `winuae` (D62)
      Done: the `uae-*` tests in `docs/porting/smoke/uae/`.
- [x] Decide the bring-up platform and first board, including the
      machine model; record it as a decision, superseding the WinUAE parts
      of D7 and D25 if the choice differs, and update `CLAUDE.md` and
      `docs/porting/README.md`. On the Amiga only the A3000 has a full
      68030 on the motherboard: the A4000/030 has a 68EC030 (no PMMU), and
      the A500/A600/A1200/A2000 need an accelerator board. Options:
  - the A3000: the chip set for M9-M10 is Fat Gary, Ramsey, SDMAC and
    WD33C93, and the RF5C01/RP5C01 clock, so the disk driver is SCSI;
  - an A600 or A1200 configured with a full 68030 in the emulator (WinUAE
    and its forks allow this without emulating an accelerator board, so no
    board-specific support is needed): the disk is the Gayle IDE port,
    which is simpler than SCSI and defers SCSI support. The cache-inhibit
    regions and the bus timeout then come from the emulator rather than
    Fat Gary (check them in the evaluation), and a real machine would need
    a 68030 accelerator board;
  - the Atari TT030, deferred with Hatari (D61) (68030 with PMMU and a
    68882 on the motherboard): the
    chip set for M9-M10 is two MC68901 MFPs, the SCU, the NCR 5380 with
    Atari's SCSI DMA, the MC146818 clock, the Z85C30 SCC and the 6850
    keyboard ACIA, so the disk driver is SCSI

  Done (D63): WinUAE, the A3000 first; an A1200 with a full 68030 and
  Gayle IDE is a second board later.
- [x] Complete the chosen board's documentation in `docs/hardware/` on
      the same licence terms, beyond the references above (for example
      Super Buster or the chosen accelerator board on the Amiga, or the
      ACSI DMA chip and VME on the Atari). Parts without a manual use the
      NetBSD sources in `docs/hardware/netbsd-references.md` (D60)
      Done (D65): no new manuals are needed for the A3000 in M9-M11. The
      HRM, Fat Gary, Ramsey and WD33C93 manuals and NetBSD's `ahscreg.h`,
      `ahsc.c`, `a34kbbc.c` and `zbus.c` cover the memory map, interrupt
      routing, SCSI, the clock and AutoConfig. Super Buster is needed only
      for a Zorro III card (M16, M18).
- [x] Evaluate the existing agent skills for m68k Atari and Amiga
      development (what each covers, accuracy against the manuals,
      maintenance, licence) and decide which to add, matching the
      platform chosen above; record the decision. Add them to the
      repository where both Claude Code and Copilot CLI load them, flagged
      to the user as transferred content with source and licence (D52),
      and mention them in `CLAUDE.md`
      Done (D65): the existing skills were reviewed and found lacking for
      this port; none are added.
- [x] Retarget M9-M17 to the choice: name the board and emulator in their
      tasks, and drop or retarget the Amiga-specific ones (RDB, custom
      chips) if the board is not the Amiga
      Done (D64): M9-M11 name the A3000 under WinUAE and keep board code
      per-board; the Amiga chipset, A1200 and Atari TT030 tasks moved to
      the new M18.

## M8: Memory models

Today there is one memory model: one user process in core, in the fixed
window `USER_DATA_START`-`USER_DATA_END`, with whole-process swapping and
no MMU (D5, D41, D46). The 68030's goal is full virtual memory with the
PMMU: an address space per process, protection, and later demand paging.
Assess what it takes to build kernels for both models from one codebase,
selected at configuration time, and if feasible prepare the tree for it
before M9. Implementing virtual memory (M12) itself is not part of this
milestone. The assessment can start before M7; anything that runs PMMU
code needs the platform chosen there (QEMU's 68030 has no PMMU, D25).

- [x] Add the upstream 2.11BSD tree, at its last official patch level,
      as a reference submodule under `docs/` (like `docs/qemu`, D29).
      Done: `docs/BSD2.11`, a repository of the owner's holding the
      PDP-11 `/usr/src` tree imported in one commit at patch level 500
      (no per-patch history); noted in `CLAUDE.md` and
      `docs/porting/README.md`
- [x] Inventory what assumes the current model, with file and line: the
      fixed user window (`machparam.h`, `kernel.ld`, `src/elf32-m68k.ld`,
      `elf2aout`), `u`/`u0` at a fixed address, swapping (`vm_swap.c`,
      `vm_sched.c`, `swapin`/`swapout`, `md` swap), `fork`, the exec
      loaders, `brk`/`sbrk` and `MAXMEM`, `growstack`, the user address
      checks (`baduaddr`, `useracc`, `copyin`/`copyout`), `ptrace`,
      `/dev/mem`, and the context switch. Record it under `docs/porting/`
      Done: `docs/porting/05-memory-model.md`. Besides the window, the
      kernel uses user pointers as kernel pointers (`uiomove`, `ioctl`,
      raw I/O, `ptrace`), `proc` addresses mean core or swap by `SLOAD`,
      and `fork` goes through swap.
- [x] Study how the references split machine-independent code from the
      memory model: 2.11BSD (PDP-11 segmentation), 4.4BSD's `pmap`
      interface and NetBSD's `pmap_motorola.c` for the 68030. Find the
      smallest interface between the kernel and a memory model that both
      models can implement. It must not exclude a later 68040 MMU model:
      NetBSD's `pmap_motorola.c` serves both MMUs, so note where they
      differ (table layout and page sizes, MMU registers through `pmove`
      on the 68030 but `movec` on the 68040, different `pflush`/`ptest`
      forms, the 68040 access error frame, cache push and invalidate) and
      keep those differences inside the model. No 68040 work is
      planned
      Done: the "Reference study" in `docs/porting/05-memory-model.md`.
      NetBSD and 4.4BSD keep user and kernel in separate address spaces
      (CRP or URP for the process, SRP for the kernel) and reach user
      memory only with `moves`; the 68030/68040 differences are table
      layout, cache bits, root loading, TLB and cache operations and
      fault frames, all inside `pmap`. An interface sketch is there.
- [x] Evaluate keeping several user processes in memory (assessment
      section 6): process slots without an MMU (relocation at load,
      `fork` shares the parent's slot) or PMMU virtualization (one
      address space per process, with protection), as an intermediate
      model or a step towards full virtual memory
      Done: "Several processes in memory" in
      `docs/porting/05-memory-model.md` (D66). Slots are discarded (cost
      against gain); the PMMU with one table set per process is
      implemented, as the first step of M12; the current model stays as
      the no-MMU build, for QEMU and for physical hardware without a
      usable MMU.
- [x] Decide whether one codebase with a configuration-time memory model
      is feasible: the selection mechanism (a kconfig option and
      `files.kconf` entries, `machparam.h`), the kernel and userland
      impact (whether the same a.out binaries and link address work under
      both models), the cost to the current model (size, speed), how
      both stay tested, and that the interface leaves room for a 68040
      model. For the PMMU model also decide the kernel mapping under
      separate roots (D67): the supervisor tables (a fixed kernel virtual
      address on the fastest RAM, cached per page) against TT0/TT1, and
      the effect on the kernel link address of each build (see
      `05-memory-model.md`, "The kernel's own address space"). Record the
      decision with the implementation tasks below adjusted to it, or
      drop them if it is not feasible.
      Done: feasible, D68. A kconfig option per model (`MMU_NONE`,
      `PMMU_68030`), one configuration directory per board and model;
      the PMMU kernel is linked at 0 and mapped by the supervisor tables
      as NetBSD/amiga does, without TT0/TT1; the same user binaries run
      under both.
- [x] Put the current model behind the chosen interface (D68) with no
      change in behaviour: the user access routines (`copyin`,
      `copyout`, `copyinstr`, `fu*`/`su*`, `uiomove` honouring
      `uio_segflg`) and the address space operations of the
      `05-memory-model.md` sketch, as macros or inline functions over
      today's code. Route the inventory's direct user dereferences
      through them. `make check` passes unchanged; compare the `virt`
      kernel's `size` before and after and account for any growth
      (done: `sys/include/vmmodel.h`, `sys/m68k/vm_nommu.{h,c}`; the
      larger operations are functions, not macros; text +1124 bytes,
      see `05-memory-model.md`)
- [x] Add the configuration-time selection (D68, D69): the `MMU_NONE`
      and `PMMU_68030` options, the model files `optional` on them in
      `files.kconf`; kconfig derives the compiler's `-mcpu` from the
      `cpu` line (replacing the fixed `-mcpu=68030` in `Makefile.kconf`)
      and accepts `cpu` names in `optional`; `vmmodel.h` stops the
      build unless exactly one model is set and it is valid for the CPU;
      `MMU_NONE` in `sys/m68k/virt/Config`, and a build-only
      `sys/m68k/virt-pmmu/` configuration with the PMMU model as a stub
      (done: kconfig writes `CPU`, `Makefile.kconf` maps it to `-mcpu`;
      `vm_nommu.c`/`vm_swap.c` on `mmu_none`, the stub `pmap.c` on
      `pmmu_68030`; `virt` text unchanged)
- [x] Build both configurations in `make check` (the PMMU one
      build-only until M12 runs it on WinUAE) (done: the `kernel-pmmu`
      smoke test builds `sys/m68k/virt-pmmu` and checks the stub `pmap.c`
      is linked in; top-level `make clean` cleans it too)
- [x] Plan the virtual memory implementation (68030 PMMU `pmap`, page
      tables, page faults, protection, then demand paging and swapping
      pages) as tasks in M12, tested on the M7 platform. Include lifting
      `VM_ONECORE` in the PMMU model and a per-model `/dev/mem` (D68,
      amended); BASIC's `INP`/`OUT` test may be disabled for it
      (done: D70 and the M12 tasks)

## M9: Board bring-up

Bring up the Amiga 3000 under WinUAE (D63) next to QEMU `virt`, which
stays the main test target and keeps passing `make check`. Other boards
come later (the A1200 and the Atari TT030, M18), so board code stays in
`sys/m68k/<board>/` behind kconfig and the machine-independent kernel
makes no A3000 assumptions: the loader, memory map, interrupt dispatch,
console, clock and probing are per-board.

- [ ] Add WinUAE to the kernel development flow:
  - [ ] Install or build steps for WinUAE in `docs/porting/README.md`
        (WinUAE is already in `make check` for CPU tests, D62)
  - [x] A scripted headless boot of the kernel in `make check`. Done:
        console capture and exit in `uae-serial` (D71); `boot-a3000`
        boots through AmigaOS and loadbsd instead of the planned ROM
        stub, and the host stops WinUAE once the commands have run
        (D75, D78)
- [x] Evaluate a test ROM workflow for short pieces of code: build a
      custom boot ROM (replacing Kickstart, as AROS does) that contains
      only one test, boot it in WinUAE and read the result from the
      console or the debugger, with no OS or loader in the way. Check
      what WinUAE needs (ROM size, checksum, entry layout) and how a test
      reports pass or fail and exits. If feasible, add it to `make check`
      for single-purpose board tests (CPU state, fault frames, PMMU
      probes, drivers); it may replace the GDB-loaded `uae-*` tests (D62).
      Done: the `uae-*` tests are ROM images and quit through uaelib
      `ExitEmu` (D71)
- [x] Add the A3000 board directory `sys/m68k/a3000/` (board sources,
      linker scripts) and its build configurations (D69), at least
      `sys/m68k/a3000-030/` (`PMMU_68030`; a no-MMU build may follow),
      with their `Config`, and the memory
      map: where the kernel, the vectors (VBR) and the user window go in
      the board's RAM, and the devices' register ranges. Chip RAM is at 0
      (up to 2 MB) and motherboard fast RAM fills down from `0x07FFFFFF`
      (Ramsey); the interrupts are autovectored (Fat Gary), so each
      level's handler finds the source in `INTREQ` (and the CIA `ICR` for
      levels 2 and 6). Keep interrupt dispatch per-board, since other
      boards mix vectored and autovectored interrupts, and do not assume
      RAM at 0 is free for the kernel (the TT keeps ROM there)
      Done: `sys/m68k/a3000/` (D74) with `board.c`, a stub clock, the
      Paula serial console `ser.c` and `kernel.ld`; the kernel and the
      no-MMU user window are in fast RAM from `0x07000000` (D73). The
      builds `a3000-nommu` and `a3000-030` are checked by the
      `kernel-a3000` and `kernel-a3000-pmmu` smoke tests; userland is
      still linked for virt
- [x] Kernel loader: the A3000 boots from ROM into AmigaOS, so the kernel
      is started by a loader program run from there (an AmigaOS
      executable). It reads the kernel from a file, finds the board's
      memory and machine type, takes over the machine (OS interrupts and
      DMA off, see the CPU state task below), copies the kernel into
      place and jumps to it with the boot parameters. First check whether
      NetBSD's `loadbsd` works as is with our kernel (the kernel format it
      loads, and the registers and boot information it passes); if so,
      use it unchanged (D52, flagged as transferred code) rather than
      writing one. Otherwise adapt it, or write a loader with it as the
      reference. `m68k-linux-gnu-gcc` cannot write AmigaOS hunk
      executables, so find how to build one (for example ELF to hunk
      conversion, or another toolchain for the loader only); the hunk
      constants are in the developer CD's `dos/doshunks.h`. Keep the kernel's
      boot-parameter entry per-board, since each loader passes different
      information. Done: loadbsd 3.3 unchanged, from a copy of the template
      disk made by `tools/mkbootdisk.sh`; A3000 builds write `kernel.img`
      (vaddr 0), `startup.S` has the version word, checks the run address
      and saves loadbsd's registers, `physmem` comes from `d0`; checked by
      the `boot-a3000` smoke test on WinUAE (D75). The AutoConfig and
      memory lists loadbsd leaves after `_end` are not read yet
- [x] Put the CPU in a known state in `startup.S`, whatever the boot
      firmware left: interrupts masked, VBR set, caches off (D34) and PMMU
      translation off (`TC`, `TT0`, `TT1`). Also put Fat Gary's bus
      timeout in bus error mode (`0xDE0000` bit 7), so that probing an
      absent device gives a bus error. Keep that probing per-board and
      optional: an A1200 gives no bus error for an access to nothing
      (D61), so boards without one need another way to find devices.
      Check it on WinUAE, through its debugger, after the loader starts
      the kernel. Done: on the A3000 `startup.S` clears `TC` (68030 only),
      `TT0` and `TT1`; `board_startup()` sets Fat Gary's timeout bus error,
      which is bit 7 of `0xDE0001` (`0xDE0000` is the timeout itself);
      `badaddr()` probes with kernel bus error recovery through `nofault`.
      Checked by `boot-a3000`, which needs `badaddr()` to find nothing at
      `0xD00000` and chip RAM at 0 (D76)
- [x] Early polled console, and the clock interrupt from a CIA timer
      through Paula's interrupt registers (`hardclock`, as on `virt`).
      Done: the polled console is `ser.c` (D74); the tick is CIA-B timer
      A at `HZ` through `EXTER` (level 6), with the E clock from
      loadbsd's `d4`, and `udelay()` polls CIA-B timer B (D77). Checked
      by hand against CIA-A's TOD (200 ticks and a 1 s `udelay()` per
      50 TOD counts); `boot-a3000` checks the clock line and times a
      `sleep 5` at the shell against host time (D78)
- [x] Root filesystem on the board: a RAM disk (`md`) holding the root
      image, embedded in the kernel or passed by the loader if it can;
      root moves to the disk with the M10 disk driver.
      Done (D78): `make a3000` builds the A3000 userland in a board tree
      (`tools/boardtree.sh`, `build/a3000`) and an 8 MB root image, which
      the `a3000-nommu` kernel embeds with option `MD_ROOT` as `md1`;
      swap on `md0` follows it. `boot-a3000` boots to multi-user, logs
      in over WinUAE's TCP serial port and runs commands at the shell

## M10: Board hardware support
- [x] Hardware serial ports: an interrupt-driven TTY driver for the
      Paula UART, usable as the console and for logins, with `etc/ttys`
      and `etc/MAKEDEV` entries.
      Done (D79): `ser.c` sends from the transmit interrupt and receives
      from the receive interrupt, sets the speed from the tty (150 to
      115200 baud, 8N1) and keeps a polled console; `etc/MAKEDEV` has
      `tty0`. `boot-a3000` checks `stty` speeds and an output burst
- [x] Battery-backed real-time clock: read the RF5C01/RP5C01 for the
      time of day at boot (`inittodr`, as RTC 2 on `virt`, D27) and write
      it when the time is set (`settimeofday`, `date`), after NetBSD's
      `a34kbbc.c`; keep the clock chip driver per-board.
      Done (D80): `a3000/rtc.c` reads and writes the RP5C01 in UTC
      (`RTC_OFFSET` for local time), `clock_subr.c` converts dates, and
      `settimeofday` calls `resettodr()` on both boards. `boot-a3000`
      checks the boot time against the host, `settodr` and `clocksubr`
      run on QEMU
- [x] Disk driver for the A3000 SCSI controller (SDMAC and WD33C93), so
      root mounts from the disk image WinUAE attaches instead of the M9
      RAM disk (`MD_ROOT` stays an option, D78; root on the disk with
      the Partitions task, D85):
  - [x] Put `sdcard.img` into a UAE hardfile: a copy is SCSI ID 1 in
        `boot-a3000` as a raw hardfile, without a virtual RDB (D81).
        Since D85 the copy is of the A3000's own `build/a3000/disk.img`
  - [x] Check whether 2.11BSD upstream (the M8 reference submodule) has
        SCSI support that RetroBSD removed and should be reintroduced,
        against a SCSI layer from 4.4BSD or NetBSD (D52): it has none;
        the layer comes from 4.4BSD-Lite2's `sys/dev/scsi` (D82)
  - [x] Keep the SCSI layer apart from the controller driver, so other
        controllers can use it: `sys/m68k/scsi/`, 4.4BSD-Lite2's
        `scsi.h`, `scsivar.h` and `scsi_subr.c` adapted, and a 2.11BSD
        disk driver over `disklabel.c` (D82): `sd`, tested on a fake
        adapter by `scsiprobe`, `sdpart`, `sdrw`, `sdbytes` and
        `sderror` (D83)
  - [x] Write the WD33C93 driver to the 33C93A's behaviour, with the
        B-only features off: `scsi/wd33c93.c` and the SDMAC glue
        `a3000/ahsc.c`, with interrupt-driven DMA (D84). `boot-a3000`
        mounts `sd0a`, writes and reads back a file, and checks the image
        on the host; root on `sd0a` came with the Partitions task
  - Bounce buffers for DMA moved to M12: without the PMMU the SDMAC
    reaches all of memory and unaligned buffers are polled (D84)
- [x] Partitions on the A3000 disk (after the disk driver). First take
      the simple route: root on a second, non-Amiga drive (or UAE
      hardfile) with the MBR partitions `sdcard.img` already has, so the
      existing parser in `sys/m68k/disklabel.c` (D36) is enough and
      AmigaOS keeps its own boot drive. The RDB parser for sharing one
      drive with AmigaOS is deferred to M18, before the A1200.
      Done (D85): `make a3000` builds `build/a3000/disk.img`, partitioned
      as `sdcard.img` with the whole tree on its root; the `sdroot`
      service makes partition 1 of the first SCSI disk with a 2.11BSD
      partition 1 the root, so the disk is found behind an AmigaOS one;
      swap stays on `md0` in the no-MMU builds, faster than the disk. The
      kernel no longer carries `md1` (`make a3000-mdroot` still makes an
      image for option `MD_ROOT`). `boot-a3000` boots with root on `sd0a`,
      `sdroot` tests the search on the fake adapter
- [x] Console on screen with keyboard input: a terminal on the board's
      display and keyboard, usable as the console and for logins. A large
      item, started by an architecture plan:
  - [x] Architecture plan, recorded as a decision: the split between a
        machine-independent terminal emulator (which terminal type,
        `termcap` entry, character set) and the board's frame buffer and
        keyboard drivers; the Amiga display (screen mode, bitplanes,
        copper list and font in chip RAM, how text is drawn and
        scrolled); the keyboard (CIA-A serial handshake, keymap and
        layouts, repeat); how this relates to the chipset interface
        analysis (M18, D56); and references (NetBSD `amiga/dev/ite*`,
        `grf*`, `kbd.c`, 4.4BSD hp300 `ite`). Splits the rest into tasks.
        Done: D86, part E of `06-graphics-console.md`
  - [x] As part of the plan, evaluate integrating libvterm
        (<https://git.launchpad.net/ubuntu/+source/libvterm>, an abstract
        VT220/xterm emulator in C, MIT licence) instead of writing our own
        terminal emulator: its fit in the kernel (code size, its heap
        allocations against a fixed kernel heap, C99 and freestanding
        build, the screen callbacks against a bitplane text renderer), or
        running it outside the kernel; the licence as a new source next
        to D52's. Done: state layer in the kernel, 25 KB, static arena
        (D86, E3)
  - [x] libvterm 0.3.3 vendored in `sys/m68k/vterm/` with its shims,
        `vsnprintf` and arena allocator; `ite.c` (tty on major 7, console
        hooks, callbacks, Latin-1/C1 conversion); test `vterm` against a
        fake renderer (D86, E3). Done: option `ite`, test `itevterm`;
        libvterm uses about 1 KB of the 2 KB arena at 80x32 and 160x120
  - [x] Fonts (Spleen 8x16, font8x8, DEC graphics, BDF to `itefont`
        script) and the CPU planar renderer `planar.c`; tests `font` and
        `planar` (E1, E4). Done: `sys/m68k/cons/fonts/` (Spleen 2.3.0,
        `bdf2font.awk`), `planar.c` for the Amiga and Atari layouts,
        renderer types in `itedisp.h` (D87); tests `fontgen`, `font`,
        `planar`. About 8 KB of kernel text with both fonts
  - [x] Amiga display: `chipmem`, `amifb` (copper modes PAL/NTSC and
        interlace, ring scroll, blitter, colours, bell), `custom.h`;
        early console through `itecninit`; test `uae-blit`; checked by
        eye on WinUAE (E5). Done
        (D88): `amiblit.c`, `amifb.c`, `chipmem.c`, `custom.h`, the
        kernel messages on screen in `pal-lace-4`, test `uae-blit`, a
        WinUAE screenshot of the screen and a scroll. The measurement
        moved to M15 (D90)
  - [x] Amiga keyboard `amikbd` and `itekbd` with the US map (modifiers,
        Caps Lock, dead keys, repeat, `PASS8` rule); test `itekbd` (E6).
        Done (D89): `amikbd.c`, `itekbd.c`, `kmap_us.c`, polled console
        input; tests `itekbd`, `itekbdrep`, `uae-kbd`
  - [x] Keyboard reset warning: hold KDAT low on the second 0x78 to sync
        the disks before the keyboard resets the machine (D89). Done
        (D96): `amikbd_release`, `schedsync`/`bootsync` in process 0;
        test `uae-kbdreset`
  - [x] Screen as the A3000 console: Configs, `ttys`, `/dev/ttye0`,
        TERM, option `log`, `dmesg`, `boot-a3000` on the serial login (E8).
        Done (D92): `CONS_MAJOR=ITE_MAJOR`, `service log` from the start
        of `main()`, the serial copy with loadbsd `-v`, `dmesg`,
        `amigaterm-color`, the A3000 `ttys`, `@keys` in `boot-a3000`
  - [x] Mode switch: `ITEIOCSMODE`/`ITEIOCGMODE`, winsize and SIGWINCH,
        `itemode` (E7). Done (D93): `sys/include/iteioctl.h` with
        `ITEIOCGMODES`, `itemode` and `itemode(1)`, `closei()` treating
        `/dev/console` as its device; tests `itevterm`, `boot-a3000`
  - [x] Keymaps: `ITEIOCSKMAP`/`ITEIOCGKMAP`, `loadkmap`, the US and
        Finnish/Swedish layouts (E6). Done (D95): `<sys/kmap.h>`,
        `kmap_fi.c`, `src/share/keymaps`, `loadkmap(1)`; tests
        `itekbdmap`, `boot-a3000`. The other seven layouts were dropped

## M11: Hardware validation
- [x] Fault validation (D25): on WinUAE's A3000, recheck the code
      written against the manuals (the hardware recheck is in M18,
      D97): bus and
      address error entry and frame trimming (format A/B), FPU exception
      entry, and `fsave`/`frestore` in the context switch and signal
      frame. QEMU's 68030 model emulates none of these. There is no PMMU
      code yet beyond turning translation off (M9); the PMMU code is
      validated with M12. Done by the `fault-a3000` test (D98), except
      FPU exception entry: WinUAE starts the handler at its second word
      (`winuae-fpu-exception-bug.md`, tracked by `uae-fpuentry`), so
      `faulttest fpe` waits for M18
- [x] 68030 cache management (D34), on WinUAE's A3000: enable the
      instruction cache with burst fill and clear it after a process
      switch (`longjmp`), at the end of `exec_clear()` and after `ptrace`
      writes; decide on the data cache together with `CIIN` for device
      registers and clears after device input (TTY `READ_BUFFER`, virtio,
      chip DMA, the M10 disk driver). Fat Gary already inhibits caching
      for chip RAM and all I/O ranges (`CIIN`), so only SCSI DMA into
      fast RAM needs clears; an accelerator board may not do this. Keep
      the cache-inhibit set-up per-board, since other boards need it in
      the MMU tables instead. The check on hardware is in M18 (D97).
      Done (D99): both caches on with burst fill and write allocate,
      on every board; the instruction cache cleared in `longjmp`,
      `exec_clear()` and `ptrace`, the data cache after SCSI DMA, virtio
      and the Goldfish TTY; the A3000's TT1 inhibits caching of the low
      16 MB. Tests `cacr`, `uae-cache` and `uae-ttci`; `boot-a3000` and
      `fault-a3000` run with WinUAE's data cache. WinUAE ignores TT CI
      (`winuae-ttci-bug.md`, tracked by `uae-ttci`)
- [x] Interrupt priority levels (D94): `spltty`, `splbio` and `splclock`
      are all IPL 7 (`machparam.h`), inherited from PIC32, so console
      drawing, SCSI completion and the clock mask one another. Give
      them separate levels to suit the Amiga's interrupt levels (and a
      board's own map), with the screen console's drawing below the
      clock and serial input. `itestart` drops to its caller's priority
      between 64-byte chunks (D94), which helps only callers below
      `spltty`; echo from the receive interrupt still draws at IPL 7.
      Check the worst masked time on WinUAE and on hardware (M15)
      Done (D100): `splsoftclock` 1, `splbio` 2 on the A3000 (5 on
      virt), `spltty` 5, `splclock` 6; the named calls only raise;
      handlers below `spltty` run at `spltty` and the clock nests over
      them; callouts run at IPL 1. Sysctls `machdep.kstack_free` and
      `machdep.clock_late_max`: on WinUAE's A3000 the clock is late by
      at most 949 us (4393 us or more before), with 1394 bytes of kernel
      stack free. Tests `splraise`, `calloutipl`, `intrnest`, `ttyrx`;
      `userland-e2e` and `boot-a3000` check the free stack. Hardware
      check in M18

## M12: Virtual memory

The 68030 PMMU model as planned in M8 (D66-D68, D70) and in
`07-virtual-memory.md` (D101), in the `PMMU_68030`
build of the A3000 (M9), tested on WinUAE. Needs the fault handling
validated in M11: page faults arrive as bus error frames. QEMU's 68030 has
no PMMU (D25): code it cannot run is tested there with hand-built frames
where possible. The no-MMU build keeps passing `make check`.

- [x] Build a separate architecture plan before implementation starts
      the architecture plan should go to: `docs/porting/07-virtual-memory.md`
	  As a reference follow the layout of the graphics architecture document.
	  The virtual memory architecture plan should contain:
	  'Agreed requirements'
	  'Impact on the inherited 2.11 kernel architecture'
	  'Build type separation, No-MMU vs MMU builds'
	  'Architecture diagram'
	  'Open questions'
	  'Pieces and where they live'
      Done: `07-virtual-memory.md`, questions resolved in D101 (user window
      at `0x07080000`, 8 MB; TT1 supervisor-only; swap on `sd0b`; fast RAM
      pool; identity `/dev/mem`; `u` at `0xFEFFF000`)
- [x] MMU primitives: `TC`, `CRP`, `SRP`, `TT0`/`TT1` loads, `pflush`
      (all, by function code, by address) and `ptestr` wrappers, and the
      68030 bus error frame decoding (formats A and B: data fault
      address, or the stage B address for instruction faults; `ptestr`
      to tell an invalid or write-protected page from a bus error).
      Tests `uae-mmu`, `uae-mmutt`, `uae-mmufault`
      Done: `sys/m68k/mmu030.{S,h}` (built in the PMMU configurations),
      `busfault()` in `frame.h`, used by `trap.c`'s fault address; the
      three tests pass on WinUAE, which keeps stale ATC entries until
      the matching `pflush` as the manual describes
- [x] Start-up with translation on: the fast RAM block address as a
      board configuration option, the kernel linked at its physical
      address there, TT0 over that 16 MB block (supervisor, cacheable);
      TT1 over the low 16 MB, supervisor only, cache-inhibited
      (`0x00008543`, D101); supervisor tables for the u area only; `TC`
      with `SRE`, 4 KB pages, widths 8/6/6/12, the page size a build-time
      constant (D70); the PMMU kernel still runs one process and boots on
      WinUAE
      Done (D102): `vm_bootstrap()`/`vm_startup()` in `pmap.c` over the
      window model's operations, `UADDR` from the model header,
      `IO_BLOCK_START`; test `boot-a3000-pmmu` boots `a3000-030` to
      multi-user on WinUAE and runs `boot-a3000.cmds`
- [x] Physical page allocator over the board's list of RAM blocks: free
      lists threaded through the free pages, fast RAM only (chip RAM
      joins in M13, D101); page tables and u areas come from it, not from
      the kernel region, through a small table allocator. Tests
      `pagepool`, `ptebuild`
      Done (D103): `vm_page.c`, the tables and their allocator in
      `pte030.c` (boot tables seeded from `.bss`), `board_ramblocks()`;
      `a3000-030` swaps on `sd0b` and its 15616 KB above the window are
      the pool (`boot-a3000-pmmu`). u areas come from the pool with the
      address space task
- [x] Per-process address space: a handle in `proc` replacing the
      `p_addr`/`p_daddr`/`p_saddr` double meaning; create, destroy,
      map and unmap pages with protection; the switch loads `CRP`,
      flushes the user ATC entries and the caches, and maps the
      process's u area page at the fixed `u` address
      Done (D104): a u page and a user root per process, resident while
      the image is swapped out (`p_addr` is the u page); the switch in
      `longjmp`; `pte_remove`/`pte_destroy` (test `ptefree`); `ps` and
      `w` read u through `SUCORE`. `p_daddr`/`p_saddr` move to the
      page-list swapping task
- [x] User access through `moves` with fault recovery: `copyin`,
      `copyout`, `copyinstr`, `fu*`/`su*`; the trap code tells a fault
      during a copy from a kernel fault (D105). Tests `uae-moves`,
      `konfault` and `ksfault`
- [x] The `vm_` operations for real: exec, `brk` and stack growth
      (map and zero pages), fork by copying the image, `vfork` handing it
      over, process 1; `sched` without the one-process rule
      (`VM_ONECORE` stays a no-MMU property)
      Done (D106): out of pages is `ENOMEM` (a stack fault `SIGSEGV`)
      until page-list swapping; `physio` copies through a kernel buffer.
      Test `fault-a3000-pmmu`
- [x] A per-model user window: 8 MB under the PMMU (`MAXMEM`,
      `USER_DATA_END`), and an A3000 disk swap partition that holds at
      least one full-size process (D101)
      Done (D107): userland keeps the 256 KB link limit; the A3000 swap
      partition is 32 MB (`A3000_SWAP_MBYTES`). Test `bigbrk` in
      `fault-a3000-pmmu`
- [x] `vm_swp.c:swap()` submits the whole count and then does
      `count -= count` (inherited); make it count the bytes actually
      moved before any change that splits a transfer, keeping D40's rule
      against switching while the u area is in flight
      Done (D108): test `swapcount`

- [x] Whole-process swapping through each process's page list, when
      memory runs out, to `sd0b`; growth without free pages swaps the
      process out at its new size, as 2.11's `expand()` (D101); this
      replaces the swap-block meaning of `p_daddr`/`p_saddr` (D104)
      Done (D109): exec and fork swap too; `p_daddr`/`p_saddr` keep the
      swap blocks while a process is out. Tests `swapfork`, `swapexec`
      in `fault-a3000-pmmu`
- [x] The scheduler's residency policy (D94): `vm_sched.c` assumes one
      resident user image, so two CPU-bound processes take turns on a
      scale of seconds (the ages counted by `schedcpu`) and each turn
      copies both images and both u areas through `md0`. With several
      images in memory, change the policy rather than only the swap
      calls, and measure the switch cost in M15
      Done (D110): the PMMU policy is D109's `sched()`; a 100 ms
      `roundrobin()` from 4.4BSD-Lite2, as 2.11 switched equal
      priorities only once a second; no-MMU unchanged. Test `resident`
      in `fault-a3000-pmmu`
- [ ] Raw I/O split at page boundaries with physical addresses for DMA
      (the A3000 SDMAC), `/dev/mem` for the PMMU model (identity
      access within the TT blocks, D101; `/dev/kmem` stays kernel
      addresses), core
      dumps read through the user access routines
- [ ] Bounce buffers for DMA (moved from M10): a buffer the controller
      cannot reach goes through a kernel buffer it can, for user pages
      under the PMMU and for DMA that reaches only part of memory: a
      Zorro II controller (A2091/A590, M18) reaches only the first 16 MB,
      and other boards have the same kind of limit. Until then the
      no-MMU A3000 needs none: the SDMAC reaches all fast RAM, kernel
      addresses are physical and unaligned buffers are polled (D84)
- [ ] `ps`, `w` and `pstat` for the new `proc` fields
- [ ] Remove `virt-pmmu` once `a3000-030` builds the real model (D101).
      Test `boot-a3000-pmmu` (exists, D102; grows the checks listed in
      `07-virtual-memory.md`)
- [ ] Measure in M15 before adopting: 4 KB against 8 KB pages
      (7/6/6/13), and the context switch and fork costs against the
      no-MMU build
- [ ] Optional, after M15 measurements: shared read-only text: `NMAGIC`
      a.out with page-aligned text (`src/elf32-m68k.ld`, `elf2aout`,
      `exec_aout.c`) and a text table as 2.11BSD's `vm_text.c`
- [ ] Optional, after M15 measurements: copy-on-write fork, with a byte
      of reference count per page; most useful for the Bourne `sh`,
      which forks every command
- [ ] Optional, decided by M15 measurements: demand paging and page
      swapping, swap blocks kept in the free bits of invalid descriptors

## M13: Memory size and tuning
- [ ] Size the kernel to the board's memory instead of PIC32's 128 KB:
      the kernel tables (processes, buffers, inodes, open files, clists)
      and the user window, under each memory model (M8, M12)
- [ ] State the limits separately (D94): the largest program (the user
      window, which more RAM does not enlarge in the no-MMU build) and
      the number of processes (swap space and `NPROC`). `vm_swap.c`
      panics when it cannot allocate swap for a process; fail the fork
      or exec instead
- [ ] Chip RAM in the PMMU page pool, after fast RAM, mapped
      cache-inhibited in the process's tables; the chip RAM left after
      the console's boot allocation (D101)
- [ ] Fast RAM beyond the TT0 block under the PMMU: each further block
      mapped one to one by early termination descriptors in the SRP
      tables and added to the page pool, tested on WinUAE with Zorro III
      fast RAM (D101)

## M14: Userland completeness
- [ ] Define what "full 2.11BSD" means (D94): a parity table against
      the PL500 sources in `docs/BSD2.11` that marks each user-visible
      facility working, reduced, disabled, missing or excluded, with its
      upstream path and the target program that uses it, recorded as a
      decision. Known gaps to place in it: `getlogin`/`setlogin`
      (syscalls 39 and 43 are `nosys`, and libc's `setlogin` reports
      success), process accounting (`acct`, `accton`, `sa`, `lastcomm`),
      PTYs (`tty_pty.c` builds but no Config enables it; `script`,
      `window`), quotas (148 and 149 are `nosys`), `dump`/`restor`,
      `newfs` and `savecore`, `syslogd` and Unix-domain sockets, the real
      `vfork` (libc maps it to `fork`, D42), `csh`, `ex`/`vi`, `roff` and
      its macros, `at`, `lpr`, Berkeley `Mail`, and the games beyond
      the four below
- [ ] Raw (character) disk devices, before `dump` or `fsck` on a raw
      device need them (D94): `sd` and `vd` shorten `b_bcount` at the end
      of a partition and report no residual, so `physio` would count
      the whole request; report the residual against the original
      count, and do not zero-pad a partial sector write outside swap
- [ ] Data files in target format (D37), then put `adventure`, `fortune`,
      `monop` and `retroforth` back in the build and `rootfs.manifest`:
      `adventure.dat` (`adventure glorkz`), `fortunes.dat` (`strfile`) and
      `cards.pck` (`initdeck`) are raw struct dumps with pointers and
      `long`s, and `retroImage` is raw 32-bit cells; all are committed
      little-endian. Options: generate them on the target, or with host
      generators that write the m68k layout explicitly; swap the
      `retroImage` words at build time
- [ ] Run ELF executables directly (lowest priority; userland stays
      a.out through `elf2aout`). `sys/kernel/exec_elf.c` loads only a
      single read-write-execute `PT_LOAD` segment, so the two segments
      from `src/elf32-m68k.ld` (RX and RW) give ENOEXEC; it rejects a
      segment whose file size is not below its memory size (a program
      without bss); and it checks `ELFDATA2LSB`/`EM_MIPS`. Fix: accept
      `ELFDATA2MSB`/`EM_68K`, load each `PT_LOAD` (text and data/bss
      inside the fixed user region, or the M12 address space), and allow
      `p_filesz == p_memsz`. It builds only with `options "EXEC_ELF"`
      (D39). Cost: ELF headers and section tables make files on the root
      image larger
- [ ] Relocatable a.out (D78, option B): no-MMU programs are linked at
      each board's user window, so each board has its own userland build
      (`make a3000`). Keep relocations in the a.out (`elf2aout` from
      `ld --emit-relocs`), and have exec relocate text and data to the
      board's `USER_DATA_START` at load time, so one userland runs on
      every no-MMU board. `ps` and `w` must then read the window from
      the kernel instead of `machparam.h`. Cost: larger files and a
      slower exec

## M15: Performance

Emulators are not cycle accurate for the 68030 (QEMU, and neither
WinUAE nor Hatari beyond the 68020), so performance is measured on real
hardware.

- [ ] Set up performance testing on real hardware, with the owner's help
      (it needs a human at the machine), on top of M18's hardware
      set-up (D97): pick the machine and its
      configuration (CPU and FPU clock, memory, disk), how a kernel and
      root image get onto it and boot, how a benchmark is run and its
      results come back (serial console capture), and a fixed set of
      benchmarks and timing method so runs compare. Document the steps
      under `docs/porting/`, marking which ones are manual
- [ ] Performance improvements, measured on that setup before adopting
      any change. Candidates:
  - [ ] Alignment experiment: build everything with `-malign-int` (4-byte
        `int`/`long`/`double`) and compare against the GCC default (D17)
  - [ ] Console characters: time a character drawn by the blitter
        (`amiblit.c`) against one drawn by the CPU (`planar.c`) on the
        A3000, and let the faster one draw single characters (D88, D90)
  - [ ] Signal set calls: `sigemptyset`/`sigaddset`/... are now function
        calls into `sigsetops.c` instead of header macros (D19). Measure
        whether the call overhead matters and, if so, inline them without
        reintroducing GCC-specific constructs

## M16: Networking (TCP/IP)

RetroBSD removed 2.11BSD's networking: what is left are the socket
syscall slots (`ifnet`/`errnet` stubs in `sys/kernel/init_sysent.c`),
`include/netinet/in.h`, a few socket users (`uucp`, `smux`) and the
PIC32-only userland WIZnet library `src/libwiznet` (removed in M6). None
of the stack is in this repository's history. Assess first whether
bringing TCP/IP back is feasible and what it costs; the hardware target
is SLIP over the M10 serial ports and one Ethernet board per platform.

- [ ] Inventory what is missing against 2.11BSD (the reference
      submodule from M8): sockets and mbufs (`uipc_*.c`), `net/`, `netinet/`,
      the interface drivers, the socket syscalls and libc stubs, and the
      userland (`ifconfig`, `route`, `netstat`, `ping`, `slattach`,
      `inetd`, `telnet`/`telnetd`, `ftp`/`ftpd`, the resolver). Note what
      depends on the PDP-11: 2.11BSD runs the network in supervisor space
      (a separate address space), and `int` is 16 bits there; find where
      the code relies on that
- [ ] Compare sources for the stack: 2.11BSD as is, 4.4BSD (`net/`,
      `netinet/`), or NetBSD parts (D52), for size, how much the kernel
      interfaces differ, and endianness (the 68030 is big-endian, so
      network byte order costs nothing)
- [ ] Assess the fit: kernel size and mbuf memory within the kernel
      region, interaction with the memory models (M8, M12) and whole-process
      swapping, interrupt levels for network drivers, and what the
      smallest useful configuration is (for example `inet` with UDP and
      TCP, no other protocol families)
- [ ] Pick the hardware: SLIP (`if_sl`) over the M10 serial ports, and one
      Ethernet board per platform: `virtio-net` on QEMU `virt` (next to
      the `virtio-blk` driver `vd`, D36) and one board for the M7
      platform, the A3000 (for example an Am7990 LANCE card such as the
      A2065), with the emulator support each needs
- [ ] Estimate the effort per part (stack, drivers, syscalls and libc,
      userland, tests) and decide whether to go ahead; record the decision
      with implementation tasks, or why not

## M17: Future application features
- [ ] Native C compiler (D55): evaluate porting vbcc or the maintained
      fork of PCC, both with a 68k backend. Compare code quality, the
      68881 FPU, compatibility with the GCC-built libc (calling
      convention, 2-byte `int` alignment, D17), what assembler, linker and
      preprocessor each needs and whether they can produce our a.out
      (vbcc uses `vasm` and `vlink`), whether compiler and tools fit and
      run in the user window, and the licence (vbcc's limits
      redistribution). Record the decision
- [ ] Port the chosen compiler and its preprocessor, built with the
      cross GCC and installed in the root image
- [ ] Native assembler and linker producing a.out executables that the
      kernel runs (with `ar` and `ranlib` for libraries)
- [ ] Install what native builds need on the root image: headers in
      `/include`, `crt0.o`, `libc.a`, `libm.a`, and a `cc` driver
- [ ] Smoke test: compile, link and run a C program on the target,
      including floating point and a call into libc
- [ ] Tooling for packaging larger applications installed under `/opt/`
      (to be designed; today each file is listed in `rootfs.manifest`)

## M18: Future hardware support features

Hardware beyond the first board (D63, D64). The M9-M11 tasks keep board
code per-board, so these add a board rather than change the kernel.

### Physical hardware validation (top priority, D97)

The owner's hardware is not reachable for now, so everything that needs
it waits here; this section comes first when it is. Each check runs
after the matching WinUAE work, and what WinUAE cannot show is named.

- [ ] Set-up on the owner's A3000: CPU, FPU, memory and SCSI drives
      recorded; `kernel.img` through loadbsd from AmigaOS (D75); the
      root disk behind the AmigaOS drive, found as `sd1` (D85); the
      console captured over Paula serial with loadbsd `-v` (D92). Boot
      to multi-user and run the `boot-a3000` commands by hand, the clock
      lines included (D77, D80). M15's set-up builds on this one
- [ ] Faults (D25): bus errors from Fat Gary's timeout and address
      errors with their format A/B frames, FPU exceptions on the real
      68881/68882, and `fsave`/`frestore` in the context switch and
      signal frames, after M11 has checked them on WinUAE: run
      `faulttest` (`smoke/faulttest.c`) with all its checks, including
      `fpe`, which WinUAE cannot run (D98)
- [ ] Caches (D99): SCSI DMA into fast RAM with the data cache, Fat
      Gary's `CIIN` and TT1's CI for chip RAM and I/O (WinUAE ignores TT
      CI and caches chip RAM), burst fill, the screen console's blitter
      and CPU reads of chip RAM, and an accelerator board if one is at
      hand (it may not inhibit caching)
- [ ] SCSI (D84): the WD33C93 and SDMAC on real drives, the 250 ms
      selection timeout and the 5 s step limit, ABORT and the SDMAC
      interrupt clearing (WinUAE emulates neither)
- [ ] Paula serial (D79): real baud rates from `SERPER` at 38400 and
      below (WinUAE's TCP port ignores the speed) and receive overruns
- [ ] Keyboard: the 200 us handshake pulse (WinUAE does not time it,
      D89); the reset warning on the A3000 keyboard, which the HRM says
      not every keyboard sends (D96); the Finnish map on a Finnish
      keyboard, keys 0x00 and 0x0d first (D95)
- [ ] Screen: the copper modes, PAL and NTSC, interlace and the ring
      scroll on a monitor (D88, 06 E10)
- [ ] Interrupt levels (D100): `machdep.clock_late_max` and
      `machdep.kstack_free` after the `boot-a3000` commands, and serial
      receive overruns at 38400 while the screen console scrolls
- [ ] Separate interrupt stack (D100): evaluate the 68030's master and
      interrupt stacks (the M bit) so that nested handlers run on one
      interrupt stack instead of each process's kernel stack in `u`,
      against the free stack `machdep.kstack_free` reports

### Memory map

- [ ] Kernel configures itself for the memory map provided by the
      bootloader: the fast RAM regions (and with the PMMU model the TT0
      block holding the kernel, D70) come from the boot information
      instead of build-time options in the board configuration

### Boot environment

- [ ] AmigaOS MMU set-ups before loadbsd (MMULib and its tools such as
      MuFastZero and MuFastROM, Enforcer, VMM-style virtual memory).
      loadbsd 3.3 (`startit.s`) turns translation off itself: `TC`, `CRP`,
      `SRP`, `TT0`/`TT1` on the 68030; `TC`, `URP`, `SRP`, `ITTx`/`DTTx`
      and a cache push on the 68040/060; and `CACR` 0. It translates the
      exec memory list to physical addresses through `CachePreDMA()`. But
      it uses its kernel buffer and its copied `startit` code at their
      AmigaOS addresses across the switch, so that memory must be mapped
      1:1; the kernel cannot repair a bad copy. Boot on WinUAE with
      MMULib installed and with a virtual memory tool, and document what
      must not run before loadbsd. The 68030 `startup.S` needs nothing
      more (D76 clears `TC`, `TT0`, `TT1` again)
- [ ] `startup.S` MMU-off for 68040/68060 boards: the A3000 path uses
      `pmove` (D76), so add the `movec` forms (`TC`, `URP`, `SRP`,
      `ITT0/1`, `DTT0/1`) and, on the 68060, set `PCR` instead of keeping
      what `68060.library` left
- [ ] Reboot from RetroBSD back into AmigaOS and loadbsd. Seen on WinUAE
      (A3000, D78): after `reboot`, AmigaOS restarts and runs loadbsd
      again, and the kernel boots up to `swap size = ...`. Then
      `/sbin/init` executes `0xFFFE` at `0x07080048` (WinUAE logs
      `B-Trap FFFE at 07080048 -> 070125E8`, the F-line vector to
      `trapentry`). icode is only `0x3c` bytes long, so `icode`'s exec ran
      and the text of `init` in the user window is wrong. A power-on boot
      works. Suspects, most likely first:
      1. The kernel depends on RAM it never initialises. A power-on boot
         starts with the fast RAM zeroed, on WinUAE as on QEMU, but a
         warm reset keeps the previous session's contents. `startup.S`
         clears only `.bss`. loadbsd does not load (and may not clear) the
         gaps between segments. So these keep stale data: the `u0`/`u`
         areas below `KERNEL_DATA_END`, the rest of the kernel region, the
         user window, and the `md0` swap.
      2. AmigaOS starts warm. `board_reset()` does `RESET` and jumps to
         2, but NetBSD's `doboot` (`amiga/amiga/locore.s`) first clears
         the first 4 KB of chip RAM. That invalidates `ExecBase` at 4, so
         exec starts cold and drops reset-resident modules,
         `KickMemPtr`/`KickTagPtr` and the capture vectors. NetBSD also
         turns the MMU and the caches off and jumps to the ROM's reset
         entry, which it finds through the ROM size at `0x00FFFFEC`.
         Also, `RESET` does not reset the CPU, so `VBR` still points to
         the old kernel's vectors when the ROM starts.
      3. Nothing checks that loadbsd's fast RAM start (`a0`, D75) is
         `KERNEL_DATA_START`. A warm start may change the exec memory
         list, and so loadbsd's segment and buffer.
      To do: print `a0` and the a.out header exec reads for `init`; boot
      once with `startup.S` clearing the `u` areas and the user window
      (or zero RAM before the reset) to tell suspect 1 from 2. Fix the
      kernel so it needs no zeroed RAM, and make `board_reset()` follow
      NetBSD's `doboot`. Test a `reboot` round trip in `boot-a3000`.
      Low priority: on emulators, a reboot is a restart of the emulator

### Amiga chipset

- [ ] Amiga chipset interface (analysis, D56): evaluate how to expose the
      custom chips (graphics, copper, blitter, audio) and the CIAs to user
      programs: system calls behind a userland library API, device files
      in `/dev` that are written to (and read), or both. Cover chip RAM
      allocation for DMA (bitplanes, copper lists and samples must be in
      chip RAM), sharing with the kernel's own drivers (console, serial,
      disk, M10), interrupts, permissions (root or a group, as `/dev/mem`
      in D48), and the memory models (M8, M12: mapping registers into a
      process under the PMMU). Record the decision with implementation
      tasks
- [ ] Implement the chosen chipset interface and its library, with a test
      on the Amiga emulator (for example changing a colour register and
      playing a sample)
- [ ] Make `basic` a consumer of the chipset interface: `INP`/`OUT`
      (PEEK/POKE, now `/dev/mem`, D48) or new statements on top of the
      library, so BASIC programs can drive graphics and sound

### Amiga disk partitions

- [ ] Amiga Rigid Disk Block (RDB) partitions, so AmigaOS and the
      RetroBSD root and swap share one drive: a parser next to the MBR
      one in `sys/m68k/disklabel.c` (D36), chosen per board, so other
      partition formats can be added. Needed before the A1200, which
      usually has a single disk; the A3000 uses a second MBR drive (M10).
      Partitioning and image tools for the Amiga are existing ones, not
      `fsutil`

### Amiga 1200 with Gayle IDE (second board, D63)

- [ ] Add the board directory `sys/m68k/a1200/` and its build
      configurations (D69), a no-MMU one (68EC030 accelerators) and a
      `PMMU_68030` one, for an A1200 with a 68030 and a
      68881/68882 in WinUAE (`chipset_compatible=A1200`); a real machine
      needs a 68030 accelerator board. Memory map: chip RAM at 0 (2 MB),
      fast RAM from the accelerator; Gayle's ID at `0xDE1000` reads `$D1`
- [ ] Device probing without bus errors: the A1200 gives none for an
      access to nothing (D61), so find devices from Gayle's ID, the
      AutoConfig chain and the memory list the loader passes
- [ ] Gayle IDE disk driver (`IDE_A600A1200` in WinUAE, registers at
      `0xDA0002 + 4n`, control at `0xDA101A`, interrupt through Gayle at
      level 2), after NetBSD's
      `wdc_amiga.c`, with root from a UAE hardfile; RDB partitions from
      the task above
- [ ] Validate the A1200's cache-inhibit set-up: without Fat Gary,
      decide how chip RAM and I/O are cache-inhibited: through `CIIN`
      (accelerator dependent) in the no-MMU build, through the PMMU
      tables in the PMMU build (D68)

### 68040 (D69)

- [ ] 68040 build configurations: `cpu "M68040"` with `MMU_NONE`, and a
      `PMMU_68040` model (`movec` URP/SRP, three-level tables, `pflush`
      and `ptest` forms, `cinv`/`cpush`, the format 7 access error
      frame), for example `sys/m68k/a3000-040/`
- [ ] Integrate the 68040 floating point support package (FPSP) for the
      68881 instructions the 68040 does not implement, so the same
      userland runs on both CPUs; check NetBSD's `m68k/fpsp` first (D52;
      Motorola's own licence, the notice in `copyright.s` must be kept)

### Atari TT030 (deferred with Hatari, D61)

- [ ] Re-evaluate Hatari for the TT030 once its CPU core is rebased on
      WinUAE 6.1.1 (D61): the D25 behaviours, its debugger interface and
      a headless run, as in `docs/porting/04-emulators.md`; check whether
      an access to nothing gives a bus error (the TT's 16 µs bus timer),
      whether the NCR 5380 with the TT's SCSI DMA, both MFPs and the SCC
      are emulated, and whether TT RAM can be configured. Record the
      result; the tasks below wait for it
- [ ] Add Hatari to the development flow and `make check`, as WinUAE in
      M9; consider a test ROM replacing TOS, as in M9 (EmuTOS is GPL and
      not a reference, D60)
- [ ] Add `sys/m68k/tt030/` (mirrors the M9 memory map task): ST RAM is
      at 0 (the first 8 bytes are the ROM image, so the kernel is
      relocated above them), TT RAM from `0x01000000` and I/O at
      `0xFF8000`; the two MFPs (level 6) and the SCC (level 5) are
      vectored, the other levels autovectored
- [ ] Kernel loader (mirrors M9): a TOS `.PRG`/`.TTP`. Check NetBSD's
      `loadbsd` for the Atari first (D52); it passes the memory sizes,
      boot flags and kernel length in registers (`bsdstart.S`, see
      `netbsd-references.md`)
- [ ] CPU state (mirrors M9): TOS enables transparent translation, so
      `TT0`/`TT1` must be cleared; the TT's bus timer gives bus errors for
      absent devices without set-up
- [ ] Early polled console and the clock from Timer A of the first MFP
      (mirrors M9)
- [ ] Serial ports (mirrors M10): the MFP USART or the SCC
- [ ] Disk driver (mirrors M10): ACSI, the NCR 5380 SCSI or IDE, with a
      Hatari ACSI/SCSI/IDE image. ACSI DMA reaches only ST RAM and SCSI
      DMA into TT RAM is unreliable on some boards (NetBSD's
      `NO_TTRAM_DMA`), so disk buffers bounce through ST RAM; NetBSD has
      no ACSI disk driver
- [ ] Atari AHDI partitions (mirrors M10): a parser for the root sector
      table and the `XGM` extended partition chain next to the MBR and
      RDB ones in `sys/m68k/disklabel.c` (D36), after NetBSD's
      `disksubr.c`
- [ ] Real-time clock (mirrors M10): the MC146818
- [ ] Cache management (mirrors M11): probe whether the hardware inhibits
      caching for I/O (NetBSD marks it uncached in its MMU tables
      instead), and clear the caches after SCSI DMA (TT030 Developer's
      Notes)

## Release requirements

Before any kernel, disk image or container is published again (D94).

- [ ] Decide the project's licence statement: `LICENSE` still has the
      `{organization}` placeholder and three clauses, `README.md` says
      BSD 2-clause and `docker/Dockerfile.runtime` labels the image
      `BSD-3-Clause`
- [ ] Notices with every published artifact (kernel, disk image,
      container): libvterm (MIT), Spleen (BSD 2-clause), the NetBSD and
      4.4BSD-Lite2 files (D52, D82) and the compiler-rt helpers (D43), on
      the disk image and next to the downloads
- [ ] The GPL programs on the image, `viless` (installed as `/bin/vi`),
      `pdc` and `virus`: keep them with their licence text and the
      matching source for each release, or leave them out
- [ ] A release record: each artifact's digest, its commit, the
      third-party code it contains and where the matching source is
- [ ] Check the images already on Docker Hub for material that
      `.dockerignore` did not keep out before D94 (Kickstart ROMs,
      AmigaOS disks, manuals)
