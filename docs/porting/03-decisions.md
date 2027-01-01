# Decision record

Short records of porting decisions. Newest last. Status: Accepted unless noted.

## D1: Use vanilla (upstream) GCC, not LLVM or the Amiga GCC fork
- **Context:** LLVM's M68k backend is not sufficient for typical user-mode code
  at present. The bebbo `amiga-gcc` fork adds AmigaOS-specific behaviour
  (Hunk output, libnix/ixemul specs, register-argument attributes) that this
  port does not need.
- **Decision:** Use stock GCC's m68k backend from Debian.
- **Consequences:** `target.mk` and `Makefile.kconf` need a GCC variant;
  Clang-only flags are dropped.

## D2: Cross-compile with `m68k-linux-gnu-` as a freestanding toolchain
- **Context:** Debian packages `m68k-linux-gnu` only; there is no `m68k-elf`
  package.
- **Decision:** Use `m68k-linux-gnu-gcc` with `-ffreestanding -nostdlib
  -nostdinc -fno-pic -fno-pie -fno-stack-protector`, static linking and our own
  linker scripts and `crt0`. Build `m68k-elf` from source only if this proves
  problematic.
- **Consequences:** Linux-specific defaults must be neutralised with flags.

## D3: Kernel is libc-free; userland uses the RetroBSD libc
- **Decision:** No external libc. 64-bit integer helpers (`__udivdi3` etc.)
  come from `src/libc/runtime/`, not the Linux-built `libgcc`. Floating point
  is hardware, not software (see D12; originally this decision also assigned
  soft-float helpers to `runtime/`).

## D4: Build host is Debian Testing

## D5: CPU is 68030, no MMU use
- **Decision:** Target `-mcpu=68030` but keep RetroBSD's current no-MMU model
  (fixed user region, whole-process swapping, no inter-process protection).
- **Consequences:** Simplest port. PMMU protection is a possible later upgrade.
- **Superseded in part by D66:** the PMMU is used on boards that have
  it; this model stays as the no-MMU build.

## D6: First (and for now only) platform is QEMU `virt`
- **Decision:** `qemu-system-m68k -M virt -cpu m68030`. Fall back to `m68040`
  if the 030 is rejected.
- **Devices:** Goldfish TTY, PIC and timer; virtio-mmio block.

## D7: Amiga hardware is out of scope
- **Context:** Too far downstream of the current backlog.
- **Decision:** No Amiga work. Keep board code behind the kconfig board
  abstraction (`sys/m68k/<board>/`) so another board can be added later.
- **Superseded in part by D25:** the Amiga becomes the first real hardware
  board, as M6 work; it stays out of scope until then.
- **Reopened by D49:** the first board follows from the bring-up platform
  chosen in the new M7.
- **Superseded in part by D63:** the first board is the Amiga 3000 under
  WinUAE.

## D8: Native on-target compilers and tools are out of scope
- **Decision:** `as`, `ld`, `cc`, `adb`, `aout`, PCC/`ccom`, `lcc`, `lccom`,
  `smlrc` and similar are not ported. They are excluded from the m68k build.
  All code is cross-built on the host.
- **Reopened in part by D55:** a native C compiler is planned in M17.

## D9: Keep the 2.11BSD filesystem format; big-endian on disk
- **Status:** Proposed; to be confirmed during the M4 endianness audit.
- **Decision:** Retain the existing block and inode structures, with host tools
  (`fsutil`, `elf2aout`) made endian-correct.
- **Accepted through D37:** the M4 endianness audit kept the format and
  made the host tools write it big-endian.

## D10: Verified toolchain baseline (M0)
- **Versions:** `m68k-linux-gnu-gcc` 16.2.0 (Debian 16.2.0-3), GNU ld/binutils
  2.47, QEMU 11.1.2 (`qemu-system-misc` 1:11.1.2+ds-3; there is no
  `qemu-system-m68k` package).
- **Verified:** `qemu-system-m68k -M virt -cpu m68030 -m 16M -kernel x.elf
  -nographic` boots a freestanding ELF32 big-endian m68k binary, and a write to
  the Goldfish TTY at `0xff008000` reaches the console. `-cpu m68030` is
  accepted on `virt`, so no `m68040` fallback is needed.
- **Flags that work:** `-mcpu=68030 -ffreestanding -nostdlib -nostdinc
  -fno-pic -fno-pie -fno-stack-protector -std=gnu99 -Os -Wall -Werror`; link
  with `m68k-linux-gnu-ld -T script.ld -static`. (Originally recorded with
  `-msoft-float`; superseded by D12.)
- **Note:** the toolchain emits a reference to `__udivdi3` for runtime 64-bit
  division in freestanding code, so 64-bit integer helpers must come from
  `src/libc/runtime/` as planned in D3. The Linux `libgcc` is not used.
  Floating point needs no helper functions (D12).
- **Note:** QEMU `virt` loads an ELF kernel at its entry point with no stack set
  up; `crt0` must set `%sp` itself.

## D11: PIC32 support is abandoned in this fork
- **Context:** This fork exists to run RetroBSD on the 68030. Keeping both
  targets working would force abstraction and refactoring that has no value for
  this goal.
- **Decision:** PIC32 support may be broken or removed. The m68k port is not
  required to coexist with PIC32, and no refactoring is done to support both
  (no `ARCH=` selector, no dual-target build files).
- **Consequences:**
  - `target.mk`, `Makefile.kconf`, `clang-config.mk` and the `libc/mips`
    sources can be converted or replaced in place for m68k.
  - PIC32 code and documentation stay in the tree for now as reference
    material while porting; delete them later, once nothing needs consulting.
- **Superseded in part by D54:** the PIC32 code and docs are removed in the
  new M6, "PIC32 cleanup".
  - No upstream merging or tracking is expected. Any rebase onto
    `RetroBSD/retrobsd` is done manually, per patch, and only where relevant.

## D12: Soft float is rejected; a 68881/68882 FPU is mandatory
- **Context:** The initial plan (D3, D10) reused the compiler-rt-style soft-float
  code in `src/libc/runtime/`. It is clean, but validating it for correctness
  on m68k would be too much effort. All hardware platforms of interest come with
  a 68881 or 68882 FPU.
- **Decision:** Floating point uses the hardware FPU. Code is built with
  hardware float (`-mcpu=68030 -m68881`, which is GCC's default for this
  target); `-msoft-float` is not used. Systems without an FPU are unsupported.
- **Verified (M0):** a freestanding program using `double` arithmetic builds
  with no undefined symbols (no `libgcc` FP helpers) and runs correctly on
  QEMU `virt` with both `-cpu m68030` and `-cpu m68040`.
- **Consequences:**
  - The FP files in `src/libc/runtime/` (`adddf3.c`, `muldf3.c`, `fp_*`, ...)
    are not used on m68k. Leave them in place (PIC32 reference, D11). The 64-bit
    integer helpers there (`divdi3.c`, `udivmoddi4.c`, ...) are still needed.
  - The kernel must save and restore FPU state across context switches and
    signals (`fsave`/`frestore`, `fmovem`), and handle FPU exceptions and the
    line-F trap. This is new machine-dependent work (backlog M3).
  - The kernel itself should not use floating point; check the kernel
    objects for FPU instructions.
  - Userland FP code (libc `atof`, `ecvt`/`gcvt`, `printf` `%f`, `libm`) uses
    the FPU directly. Their MIPS-specific or soft-float assumptions need
    auditing (M5).
  - QEMU's m68k CPUs provide an FPU, so bring-up on `virt` needs no emulation
    of one.

## D13: Source layout
- **Decision:**
  - **Kernel:** machine-dependent code goes in `sys/m68k/`. It is flat, and
    board-specific drivers use name prefixes (`gf_tty.c`, `virtio_blk.c`).
    - `sys/m68k/` holds `files.kconf`, `devices.kconf`, `Makefile.kconf` and
      `Config.generic`, because kconfig reads them from `../` relative to a
      board directory.
    - `files.kconf` is built by copying the machine-independent `kernel/*`
      section from `sys/pic32/files.kconf` and writing the `m68k/*` section
      fresh. It lists only files that exist.
    - The QEMU board is `sys/m68k/virt/`, containing `Config`, the generated
      `Makefile` and `kernel.ld`.
  - **Userland:** assembly goes in `src/libc/m68k/`, the C runtime start-up in
    `src/startup-m68k/`, and the linker script in `src/elf32-m68k.ld`. These
    names follow from `MACHINE = m68k` in `target.mk`, which `src/Makefile` and
    `src/libc/Makefile` use to select `startup-$(MACHINE)` and `$(MACHINE)`.
  - **Reference code:** `sys/pic32/`, `src/libc/mips/`, `src/startup-mips/` and
    `src/elf32-mips.ld` are not moved or renamed. They stay untouched until
    their m68k counterparts exist (D11), and are deleted later.
  - **Headers:** `include/machine` is retargeted to `../sys/m68k` in M1,
    together with `MACHINE = m68k`. `include/pic32` is removed and no
    `include/m68k` link is added. Nothing includes `<pic32/...>`; everything
    goes through `<machine/...>`.
- **Consequences:** the tree holds PIC32 and m68k code side by side for a while.
  Nothing builds both. The sizing compile of `sys/kernel` in M1 needs real
  machine headers, so minimal `sys/m68k/` headers are created in M1.
- **History:** amended after review. The original text put the symlink change
  in M2 and added an `include/m68k` link; both were dropped.
- **Superseded in part by D54:** the reference code is removed in the new
  M6, "PIC32 cleanup".

## D14: Build files are converted in place
- **Decision:** `target.mk`, `sys/pic32/Makefile.kconf` and `clang-config.mk`
  are edited in place for GCC and m68k, rather than duplicated as variants or
  selected by an `ARCH=` switch. This is the first step of M1. The old versions
  remain in git history. `clang-config.mk` is deleted once nothing includes it.
- **Consequences:** the PIC32 build breaks at that point, as allowed by D11.
  `sys/pic32/Makefile.kconf` keeps its name until the m68k board layout exists
  (D13), and is then moved.

## D15: Branch policy
- **Status:** Accepted.
- **Decision:** `retrobsd-68k` is the long-lived working branch, kept on the fork
  `denny-futurice/retrobsd` (`origin`). `master` stays an untouched snapshot of
  upstream and is not rebased or merged into the working branch (D11). The
  `upstream` remote (`RetroBSD/retrobsd`) is kept for reference and for
  cherry-picking individual patches by hand where relevant. Pushing is done
  manually by the owner.

## D16: Machine constants and memory map for QEMU virt
- **Status:** Proposed; values to be revisited once the kernel links (M2) and
  the first processes run (M5).
- **Decision:** `sys/m68k/machparam.h` keeps the PIC32 table sizes (`NBUF`,
  `NPROC`, ...), `HZ` and `DEV_BSIZE`, and sets:
  - `ENDIAN = BIG`.
  - A fixed memory map in low RAM: kernel (vector table, image, stack) at
    `0x00000000`-`0x0007ffff`, the single user region at
    `0x00080000`-`0x000bffff` (256 KiB, `USER_DATA_START`/`USER_DATA_END`).
  - `USIZE = 4096` (PIC32: 3072), to leave room for 68030 exception frames on
    the kernel stack.
  - Inside the kernel region (`sys/m68k/virt/kernel.ld`): vector table at 0
    (VBR stays 0), kernel image from `0x400`, then `u0` and `u` as the top two
    `USIZE` blocks, with the kernel stack ending at `u_end` =
    `KERNEL_DATA_END`, as on PIC32. User programs are linked at
    `USER_DATA_START` by `src/elf32-m68k.ld`.
  - Two interrupt levels, as on PIC32: `spl*()` either masks all interrupts
    (IPL 7) or none, via the status register. Real Goldfish PIC levels come
    later if needed.
  - `long double` is the 96-bit 68881 extended type (`float.h`), unlike PIC32,
    where `double` was 32 bits.
- **Consequences:** the 256 KiB user region and 2 MiB `SWAP_MBYTES` hold few
  swapped processes; swap size is revisited with the user region.
- **Accepted, revised by D46 and D73:** the per-process limit became the
  user window (D46), and the memory map moved per board into
  `machparam.h` (D73).

## D17: Keep GCC's default m68k data alignment
- **Decision:** use GCC's default m68k ABI, which aligns `int`, `long`,
  pointers and floating types to 2 bytes. `-malign-int` is not used.
- **Rationale:** performance is not critical yet. `-malign-int` would save bus
  cycles on misaligned 32-bit and `double` accesses, but it must be applied to
  every object, is a rarely tested GCC mode, and changes no on-disk layout:
  `dinode`, `fs`, `direct` and the a.out `exec` header have identical field
  offsets either way. Compatibility with existing binaries is not required.
- **Consequences:** an `-malign-int` build is kept as a measured experiment in
  the M6 performance item.

## D18: PIC32 hardware programs are not built; disabled programs stay listed
- **Context:** `src/cmd` has demos and tools for PIC32 peripherals: `adc-demo`
  (ADC), `glcdtest` (graphic LCD), `portio` (GPIO), `pwm` and `wiznet`
  (WIZnet Ethernet). QEMU virt has no equivalent hardware.
- **Decision:** they are not built for m68k. Programs left out of the build,
  these and the native toolchain (D8), are kept as commented-out
  `SUBDIR +=` / `STD +=` lines in `src/cmd/Makefile`, so a group is re-enabled
  by uncommenting one line. Their sources stay in the tree (D11).
- **Consequences:** their `rootfs.manifest` entries are removed with the M4
  root filesystem task.

## D19: Signal set operations are functions, not header macros
- **Context:** `sys/include/signal.h` defined `sigemptyset`, `sigfillset`,
  `sigaddset`, `sigdelset` and `sigismember` as comma-expression macros. Used
  as statements, GCC reports `-Wunused-value`, which `-Werror` makes fatal in
  six libc files. A GCC statement-expression rewrite would also work.
- **Decision:** remove the five macros (keep `sigmask`) and declare the
  functions, which `src/libc/gen/sigsetops.c` already provides. This is plain
  C and avoids a GCC-specific construct. `sigismember` in `sigsetops.c` is
  fixed at the same time: it tested `~sigmask(signo)` (also wrong upstream,
  hidden by the macro).
- **Consequences:** each use is a function call; acceptable for now, and an
  M6 performance item re-evaluates it.

## D20: M2 boots without storage: stubbed root device and M3 stubs
- **Context:** kconfig only emits the kernel link target for a
  `config unix root on <dev>` line, and `main()` always mounts the root.
  The virtio block driver is M4, and many machine-dependent routines
  (`copyin`, `sendsig`, `setjmp`, the trap frame users, ...) are M3. Linking
  the `sys/kernel` objects leaves 74 undefined symbols.
- **Decision:**
  - The virt board `Config` uses kconfig's raw device-number form,
    `root on major 0 minor 0` and `swap on major 0 minor 1`, so no
    `devices.kconf` entry is needed. Block major 0 in the m68k `devsw.c` is
    a "no disk" entry whose open fails.
  - `sys/m68k/stubs.c` defines every routine M2 does not implement; each
    panics with "not implemented".
  - M2 is done when the kernel boots on QEMU and prints
    `panic: No root filesystem found!` from `main()`. That output replaces
    a separate banner as the M2 proof.
- **Consequences:** the M2 boot test exercises startup, the console,
  `printf`, table setup and `panic()` without a disk. M3 empties and
  deletes `stubs.c` (done, D32); M4 replaces the stubbed root and swap with the virtio
  block device in `Config` and `devices.kconf` (done, D36).

## D21: Running the first user process moves from M3 to M4
- **Context:** M3 listed "run a static `init` as a user process". That
  needs a root filesystem (`main()` panics at `mountfs` before it creates
  process 1, D20), storage is M4, and a real `init` needs the M5 libc
  (`crt0`, syscall stubs) and a `/dev/console` node on the image.
- **Decision:** M3 ends when the machine-dependent kernel code (traps,
  clock, context switch, syscalls, signals, FPU, process 1 entry) exists,
  `stubs.c` is gone, and each part is proven by its own smoke test. The
  kernel boot test still ends at the D20 root filesystem panic. Running
  process 1 moves to the end of M4, with a freestanding test `init` on the
  root image; the real `/sbin/init` comes with M5.
- **Consequences:** M3 smoke tests drive user mode, `trap #0` and context
  switches directly, without `main()`. The first end-to-end run of process
  1 happens only once the root filesystem mounts.

## D22: The trap frame is a C struct over the hardware exception frame
- **Context:** PIC32 trap entry saves the user registers as an array of
  32-bit words; `u.u_frame` (`int *`) points at it and the kernel indexes it
  with `FRAME_*` (`exec_subr.c`, `sys_process.c`, `sys_pipe.c`, the trap and
  signal code). The 68030 pushes its own frame: a 16-bit SR, a 32-bit PC at
  byte offset 2, a format/vector word, then format-dependent words (bus and
  address errors push 16- or 46-word frames). The PC cannot be an `int[]`
  index. The alternative, copying `usp`, `sr` and `pc` into a word array on
  entry and back on exit, was rejected for code clarity.
- **Decision:**
  - `sys/m68k/frame.h` defines `struct trapframe` after NetBSD's
    `m68k/include/frame.h`: `tf_regs[16]` (`d0`-`d7`, `a0`-`a7`, where `a7`
    is the user stack pointer), `tf_pad`, `tf_stackadj`, then the hardware
    frame `tf_sr`, `tf_pc` and `tf_format`/`tf_vector`. With GCC's 2-byte
    `int` alignment (D17) `tf_pc` follows `tf_sr` without `__packed`.
  - Trap entry leaves the hardware frame in place and pushes the registers
    and `usp` below it; exit restores them and `rte`s through it. No
    `sr`/`pc` copies.
  - `u.u_frame` becomes `struct trapframe *` (`sys/include/user.h`); the
    `FRAME_*` indexes go away. `exec_subr.c`, `sys_process.c` and
    `sys_pipe.c` use the struct fields (M3 task 5). FP registers are not in
    the frame: they are in the `u` area (task 3) and the `sigcontext`
    (task 6).
  - `u.u_frame` is set only for traps taken from user mode, as on PIC32.
  - Writes to `tf_sr` from ptrace or `sigreturn` keep only the condition
    codes and the trace bit; the supervisor bit and the interrupt mask are
    forced to user values.
  - A user bus or address error is never retried (no MMU, nothing to fix):
    the process gets a signal, and the exit path replaces the long fault
    frame with a format 0 frame (NetBSD's `tf_stackadj`) so execution goes
    on at `tf_pc`.
  - ptrace single step (`PT_STEP`, PIC32 `ST_RP`) sets the trace bit `T1`
    (`0x8000`) in `tf_sr`.
  - NetBSD's m68k trap, exception return and signal code (`trap.c`, the
    `locore`/`trap_subr` exit path, `sig_machdep.c`) is the reference for
    tasks 1, 4 and 6; its BSD licence is compatible and copied code keeps
    the NetBSD copyright notices.
- **Consequences:** about 80 lines change in machine-independent kernel
  files (`user.h`, `exec_subr.c`, `sys_process.c`, `sys_pipe.c`), which is
  acceptable since MIPS no longer has to build (D11). `adb`, the only
  userland `FRAME_*` user, is out of scope (D8). Register order for ptrace
  and GDB stays `d0`-`a7`, `sr`, `pc`.

## D23: Syscall ABI: `trap #0`, number in `d0`, arguments on the user stack
- **Context:** PIC32 encodes the syscall number in the `syscall`
  instruction, passes arguments in `a0`-`a3` (5 and 6 on the stack), and on
  error returns to a different instruction in the stub with `errno` in
  `t0`. The 68030 has only 16 trap vectors, so the number cannot be in the
  instruction. The kernel needs at most 6 arguments, all 32-bit (`off_t` is
  `long`); only `pipe` returns a second value; `fork` returns 0 in the
  child and the pid in the parent as its normal result; `sigaction` takes
  the libc signal trampoline address as a hidden 4th argument. The ABI is
  fixed now because the kernel syscall path (M3 task 4), the signal code
  (task 6) and the M5 libc stubs depend on it.
- **Decision:** the BSD m68k convention (NetBSD, 4.4BSD):
  - System calls are `trap #0` with the syscall number in `d0`. Numbers
    out of range go to `sysent[0]` (`nosys`).
  - Arguments stay on the user stack where GCC's calling convention puts
    them: the kernel reads `sy_narg` longs from `usp + 4` (above the stub's
    return address) after a `baduaddr` check, and fails with `EFAULT` if
    they are not in the user region. A stub is
    `moveq #SYS_x,%d0; trap #0; bcs cerror; rts` (`move.l` instead of
    `moveq` for numbers above 127). Passing arguments in
    registers (`d1`-`d5`, `a0`, as Linux m68k does) was rejected: every
    stub would load and save registers, and the only gain is not reading
    user memory, which without an MMU is a plain load.
  - Results: `d0`, and `d1` for the second value (`pipe`).
  - Errors: the carry flag is set and `d0` holds `errno`; the stub branches
    with `bcs cerror`. Success clears the carry, so any `d0` value is a
    valid result.
  - The kernel preserves every register except `d0`, `d1` and the
    condition codes; GCC treats `d0`, `d1`, `a0` and `a1` as clobbered by
    calls anyway.
  - `ERESTART` sets `tf_pc` back by 2 (the size of `trap #0`) and leaves
    `d0`, which still holds the syscall number. `EJUSTRETURN`
    (`sigreturn`) leaves the trap frame (D22) untouched.
  - The libc `sigaction` stub passes the trampoline address as a real 4th
    stack argument. The trampoline calls `sigreturn`, then `exit` if that
    fails, as on PIC32; its frame layout is M3 task 6.
  - `trap #1` to `trap #15` from user mode raise `SIGILL`; none is reserved
    while debuggers are out of scope (D8).
- **Consequences:** syscall stubs are four instructions. The convention
  also works with an MMU, as NetBSD on the 68030 shows: only the kernel's
  argument fetch changes, from a range check and direct load to a `copyin`
  (with `moves` and fault recovery, which an MMU kernel needs for
  `copyin`/`copyout` anyway); libc stubs, results, error flag and restart
  rule stay the same.

## D24: PIC32-only syscalls and machine-dependent sysctl
- **Context:** `sys/pic32/sysctl.c` holds three 2BSD-style syscalls and
  `cpu_sysctl`. `ucall` (154, superuser only) calls any kernel function at
  a given `spl`; it comes from 2.11BSD on the PDP-11, where PIC32 used it
  for driver probe and attach code. `ustore` (152) and `ufetch` (153,
  superuser only) write and read one word at any address; they are
  RetroBSD additions that reused 2.11BSD's PDP-11 slots `nostk` and
  `fetchi`, so flash and I/O registers could be reached from user mode.
  4.4BSD and NetBSD have none of the three. Users in `src/`: `basic`
  PEEK/POKE (`ufetch`/`ustore`); `adb`'s opcode names (out of scope, D8);
  the `autoconfig(8)` man page mentions `ucall`. `cpu_sysctl` mixes
  machine-independent entries with PIC32 hardware ones.
- **Decision:**
  - `ustore`, `ufetch` and `ucall` are removed. Slots 152-154 in
    `init_sysent.c` become `{ 0, nosys }` (`"#152"`-`"#154"` in
    `syscalls.c`) and stay reserved, so later syscall numbers do not move.
    `SYS_ustore`/`SYS_ufetch`/`SYS_ucall`, the `systm.h` prototypes, the
    stubs, the `ucall(2)` man page and its `rootfs.manifest` entry go; the
    libc wrappers are not carried over to `src/libc/m68k`. The PIC32 and
    MIPS sources stay as reference (D11).
  - `basic` PEEK/POKE become no-ops (POKE does nothing, PEEK returns 0) so
    the userland builds; they are revisited, at low priority, in M5.
  - `cpu_sysctl` moves to `sys/m68k/sysctl.c` with the three ids that
    `sys/m68k/cpu.h` already keeps: `CPU_CONSDEV` (console device),
    `CPU_ERRMSG` (the `errlist` table, for libc `strerror`) and `CPU_NLIST`
    (the kernel symbol table, for `knlist` in `ps`, `pstat`, `vmstat`,
    `iostat`, `fstat` and `devupdate`). The PIC32 SD card timeouts, CPU and
    bus clock rates and TMSCP are dropped. `CPU_NLIST` copies the symbol
    name in with `copyin` (at most 16 bytes) instead of reading the user
    pointer directly, so a bad address gives `EFAULT`.
- **Consequences:** a program using syscalls 152-154 gets `SIGSYS`/`ENOSYS`
  like any unused slot. User code can no longer call kernel functions;
  that would also be wrong under a future MMU.

## D25: Code QEMU cannot exercise is written against the manuals
- **Context:** A probe on QEMU 11.1.2 (`-M virt -cpu m68030`) showed that
  QEMU raises illegal instruction, line A/F, privilege violation, trace,
  divide by zero, `CHK`, `TRAPV` and `trap #n` correctly, but does not
  emulate: bus errors (unassigned reads return data, writes are dropped;
  only `-cpu m68040` faults, with a 68040 frame), address errors (an odd
  jump target gives an illegal instruction), FPU exceptions (enabled
  exceptions only set `FPSR` bits), `fsave`/`frestore` (illegal on the
  68030 model), `rte` format errors and the 68030 PMMU (`pmove` is a line F
  trap). Musashi, checked as an alternative, has no 68030 bus or address
  error frames and no FPU exceptions either. The affected code is small and
  isolated: the bus/address error entry and frame trimming, the FPU
  exception entry, and the FPU state save in the context switch and signal
  frame.
- **Decision:** that code is written against the MC68030 and MC68881/68882
  user's manuals (and NetBSD as reference, D22) without emulator
  validation for now. Its smoke tests on QEMU hand-build the exception
  frames and FPU state frames from the manuals and enter the handlers
  directly, so the handler logic is tested even though the CPU behaviour
  is not. Real validation waits for the first real hardware board, the
  Amiga, which brings WinUAE into the flow (M6). No other emulator core is
  integrated now.
- **Consequences:** a misreading of the manuals shows up only on WinUAE or
  hardware; the M6 validation task lists the code to recheck. The QEMU
  limits are listed in `docs/porting/README.md`. `fsave`/`frestore` being
  illegal on QEMU's 68030 must be handled by the context switch (M3 task
  3), which decides how.
- **Reopened in part by D49:** WinUAE as the validation platform is
  re-evaluated in the new M7; its "M6" validation task is now M11 (D51).
- **Superseded in part by D62:** the CPU behaviour behind that code is
  now checked on WinUAE by `make check`; the handlers themselves are still
  tested on QEMU with hand-built frames until M11.
- **Superseded in part by D63:** the validation platform is WinUAE with
  the A3000.

## D26: User bus and address errors are not restarted
- **Context:** a bus or address error leaves a format A or B frame (32 or
  92 bytes) whose `rte` reruns the faulting bus cycle. NetBSD keeps that
  frame and, when it delivers a signal, copies the extra state into the
  signal frame so that `sigreturn` can restore it and rerun the cycle. That
  serves demand paging, where the fault is fixed and the cycle retried.
  Without an MMU (D4) nothing can fix the fault: a rerun faults again.
- **Decision:** `trap()` (`sys/m68k/trap.c`) posts `SIGBUS` with the fault
  address in `u.u_code` and trims the frame to format 0 straight away:
  `tf_stackadj` is set to the dropped size, and the exit path in
  `sys/m68k/locore.S` moves SR and PC up over the dropped part (NetBSD's
  `faultstkadj`). The process resumes at the frame's PC, if it resumes at
  all. Kernel-mode bus and address errors panic.
- **Consequences:** the signal frame (M3 task 7) never holds bus fault
  state. A `SIGBUS` handler that returns resumes at the frame's PC, which
  on the 68030 is not exactly the faulting instruction; handlers are
  expected to exit or `longjmp`, and an ignored `SIGBUS` may fault again.
  Demand paging with an MMU (D23 notes) would need the NetBSD scheme
  instead.

## D27: First Goldfish RTC is the clock tick, second is the time of day
- **Context:** QEMU `virt` has two identical Goldfish RTCs: RTC 1 at
  `0xff006000` (PIC 6 source 1) and RTC 2 at `0xff007000` (PIC 6 source 2),
  both at IPL 6. Each counts nanoseconds since the epoch and has one
  alarm. Writing an RTC's time moves its alarm with it, and a `TIME_LOW`
  read latches the `TIME_HIGH` value, so two users doing 64-bit reads of
  the same RTC can corrupt each other. Linux (`arch/m68k/virt`) and NetBSD
  (`sys/arch/virt68k/dev/mainbus.c`) both use RTC 1 as the timer and RTC 2
  as the time-of-day clock.
- **Decision:** the same layout. RTC 1 is the clock tick: its alarm is
  re-armed each tick at the previous deadline plus `1e9 / HZ` ns (5 ms at
  `HZ` 200), never from the current time. The tick handler does not read
  the time; if ticks were missed the new deadline is already past, the
  alarm fires again at once and the missed ticks are delivered in a burst,
  as in NetBSD. `udelay` keeps reading RTC 1's `TIME_LOW`. RTC 2 is the
  time of day: read once at boot, written only if the kernel ever sets
  the hardware clock, and its interrupt stays disabled. Both RTCs have
  their interrupt, alarm and pending interrupt cleared at startup.
- **Consequences:** only PIC 6 source 1 is enabled for the clock. Setting
  the hardware time cannot disturb the tick. `HZ` stays 200 (an exact
  number of nanoseconds per tick).
- **Amended by D80:** the kernel now sets the hardware clock: `resettodr()`
  writes RTC 2 when `settimeofday` sets the time.

## D28: User FPU state saved with or without `fsave`, chosen per board
- **Context:** the user FPU state must follow each process across the
  `u`/`u0` exchange in `longjmp` (D12). On a 68881/2 the full state is the
  `fsave` frame (up to 216 bytes for a busy 68882) plus `fp0`-`fp7` and the
  control registers; `fsave` also waits for a running FPU operation and
  keeps a pending FPU exception with the process. QEMU implements `fsave`/
  `frestore` only for its 68040 model; on `-cpu m68030` both are illegal
  instructions (`docs/qemu`, `target/m68k/translate.c`). QEMU's
  `fmovem.l` of several control registers also stores and loads them in
  reverse order (FPIAR at the lowest address, where the 68881/2 puts FPCR).
- **Decision:** `struct user` gets a `u_fpstate` area (frame, registers,
  FPCR/FPSR/FPIAR, 324 bytes) under `__mc68000__`. `longjmp` saves the FPU
  into `u` before the exchange and restores it from the new `u` after, only
  when the process changes; `fork()` calls the machine-dependent
  `savefpu()` before `swapout()` copies the live `u` for the child. By
  default the save is NetBSD's: `fsave`, and `fmovem` of the registers
  unless the frame is null; the restore mirrors it and ends in `frestore`.
  A board whose CPU model lacks `fsave` sets the kconfig option
  `FPU_NO_FSAVE` and saves only the registers; `virt` does. The control
  registers are always moved one at a time, so the layout is the same on
  QEMU and hardware. Option B (probe `fsave` at boot) and C (registers
  only everywhere) were rejected: B adds a check per switch, and C on a
  real 68881/2 would let a pending exception surface in the wrong context.
- **Consequences:** the `fsave` path is assembled but untested until a
  hardware board runs (WinUAE, M6; as D25). The kernel stack in `u` shrinks
  by 324 bytes (`sizeof(struct user)` 1330 of `USIZE` 4096). `label_t`
  gains the PC (13 words). The kernel must not use FPU registers itself
  outside these paths (checked in the disassembly: only `fpfault` and
  `fpfault_clear`).

## D29: QEMU source as a documentation submodule
- **Context:** several decisions (D25, D27, D28) depend on what QEMU's
  `virt` machine and 68030 model actually do, and checking that against
  fetched web copies is slow and unpinned.
- **Decision:** `docs/qemu` is a shallow git submodule of
  `https://gitlab.com/qemu-project/qemu.git` at tag `v11.1.2`, the QEMU
  version the smoke tests run on. It is reference material only; nothing
  builds from it. `git submodule update --init` fetches it.
- **Consequences:** when the QEMU used for `make check` changes version,
  the submodule moves to the matching tag in the same commit.

## D30: Exec entry stack: `sp` at `argc`, `argv` and `envp` vectors above it
- **Context:** PIC32 `exec_setupstack` passes `argc`, `argv` and `envp` in
  `$a0`-`$a2` and leaves four empty argument slots below `argv`. The m68k
  has no argument registers in its calling convention, so `crt0` (M5) and
  the kernel must agree on where a new program finds them. Option A was a
  ready-made C call frame (`sp` at an empty return address, then `argc`
  and pointers to the two vectors), so `crt0` could stay in C; option B
  the traditional Unix layout.
- **Decision:** option B, the layout of V7, 2.11BSD on the PDP-11, 4.3BSD
  on the VAX, and NetBSD and Linux on m68k. On entry `sp` points at
  `argc`; `argv[0]` .. `argv[argc-1]`, a null pointer, `envp[0]` ..
  `envp[envc-1]` and a null pointer follow at increasing addresses, then
  the argument and environment strings. The top word of the stack points
  at `argv[0]` for `ps`, as on PIC32. All other registers are zero and SR
  is 0 (user mode, IPL 0). `exec` also resets the FPU (D28: `u_fpstate`
  zeroed and loaded; with `fsave` that is a null frame `frestore`).
- **Consequences:** `crt0` needs a few instructions of assembly to compute
  `argv` (`sp + 4`) and `envp` (`argv + 4 * (argc + 1)`) before calling C.
  The PIC32 code reserved four times too many words for `argv` (pointer
  arithmetic on `char **`), leaving a gap before `envp`; the m68k code
  packs the vectors, which `stack.len` in `exec_aout.c`/`exec_elf.c`
  (`argc + envc + 4` words) covers exactly. Changing the layout later means
  changing the kernel and `crt0` together.

## D31: Signal context: every register in a public, extensible `sigcontext`
- **Context:** M3 task 7 needs an m68k `struct sigcontext` for `sendsig`
  and `sigreturn`. Three layouts were weighed. A: every user register in
  the public `sigcontext` (PIC32, Linux m68k). B: 4.4BSD hp300 and NetBSD
  m68k, a small public `sigcontext` (mask, `sp`, `fp`, PC, SR) followed by
  a private kernel area with the other registers, extra exception frame
  words and FPU state. C: 2.11BSD on the PDP-11, where the kernel saves only
  the scratch registers and relies on the C calling convention to keep
  the rest across the handler. C saves about 48 bytes a signal, but fails
  for handlers that do not follow GCC's convention and hides registers a
  handler may need to read or change (debuggers, emulation, `SIGFPE` fix-up).
  Without an MMU, user register values grant no privilege; only SR and PC
  need checks, in every option.
- **Decision:** option A. `sigcontext` holds the old signal mask and
  alternate stack state, `d0`-`a7`, PC and SR, so the trampoline only
  calls `sigreturn`. Two additions keep it open for an MMU:
  - A flags/size word says which optional parts follow, so later state
    (bus fault state for restartable faults with demand paging, which D26
    rules out today) can be added behind it as a private tail, as in B.
  - The FPU state is the last member, so such a tail never moves a public
    field.
  `sendsig` builds the context in a kernel buffer and `copyout`s it, and
  `sigreturn` `copyin`s and checks it, instead of using user pointers
  directly. Without an MMU these are range checks and copies; with one they
  become the real `copyin`/`copyout`, and the layout does not change.
  - Signal frame, lowest address first: the trampoline address as the
    handler's return address, `sig`, `code`, `scp`, then the
    `sigcontext`. The handler returns with `sp` at `sig`; the trampoline
    does `pea 12(%sp)`, pushes a dummy return address and calls
    `sigreturn(scp)` (D23), then `exit` if that fails. It does not use the
    `scp` slot, which a C handler may overwrite.
  - FPU: `sigcontext` ends with the whole `struct fpstate` (D28, 324
    bytes), now in `<machine/fpu.h>` so userland sees it. The handler
    starts with a reset FPU, as after exec (D30), so a pending FPU
    exception cannot fire in it; `sigreturn` loads the saved state.
  - The handler is entered from a format 0 frame without tracing:
    `sendsig` trims any other format (`trimframe`, D26), so `rte` cannot
    resume a half-done FPU instruction (format 9), and clears `T1`/`T0`;
    the saved SR keeps them for `sigreturn`.
  - `sigreturn` refuses (`EINVAL`) unknown flags, an odd PC, and an FPU
    frame `frestore` would reject with a kernel-mode format error: only a
    null frame, or one with this FPU's version byte (from the last
    non-null frame `sendsig` saved) and a 68881/2 idle or busy size. SR
    keeps only the user bits (D22), and the mask drops `SIGKILL`/`SIGSTOP`.
- **Consequences:** the layout is user-visible ABI from M5 on (libc, the
  trampoline, any handler using `scp`); a later change needs the flags word
  or a new layout. The kernel copy is 424 bytes of kernel stack, mostly
  the FPU area, which fits in `u` (D28). The version check and the `fsave`
  frame sizes cannot run on QEMU (D25) and are rechecked in M6.

## D32: Process 1 entry and `icode` in `startup.S`
- **Context:** `main()` returns in process 1 after copying `icode` to
  `USER_DATA_START` (`init_main.c`), and the reset code must then run it in
  user mode, as PIC32's does. `icode` was an empty array in `stubs.c`.
- **Decision:**
  - `startup.S` handles the return from `main()`: IPL 7, kernel stack back
    at `u_end`, `usp` at `USER_DATA_END`, every data and address register
    cleared, then `rte` through a format 0 frame with SR 0 (user mode,
    IPL 0) to `USER_DATA_START`.
  - `icode`, `initflags` and `icodeend` are assembly in `startup.S`, and
    `stubs.c` is deleted. The code is position independent (PC-relative
    addresses) and builds `argv` on the user stack, so it needs no
    relocation after the copy; system calls follow D23, and a failed
    `execv` ends in `exit(errno)`. `initflags` is `"-"` plus spare bytes,
    as on PIC32, for `main()`'s `"-s"` patch.
  - `startup.S` includes no C headers, so `sys/m68k/virt/kernel.ld` defines
    `USER_DATA_START`/`USER_DATA_END` next to its copy of
    `KERNEL_DATA_END`; they must match `machparam.h`, which the `uentry`
    test checks.
- **Consequences:** a `main()` that returns now runs whatever is at
  `USER_DATA_START`; smoke tests that do not want that must halt
  (`startup` writes the virt controller's halt command). The kernel boot
  test still ends at the D20 panic, before process 1 exists (D21).

## D33: Console receive interrupt; interrupt handlers do not nest
- **Context:** the Goldfish TTY raises PIC 1 source 32 (IPL 1) while its
  128-byte input buffer holds data; `READ_BUFFER` copies input to memory.
  The 68030 lets a higher interrupt level preempt a lower one, so the
  clock (IPL 6) could interrupt a tty handler halfway through `ttyinput()`
  and run callouts on the same queues. PIC32 interrupts did not nest, and
  D16 has only two `spl` levels.
- **Decision:**
  - `gfttyintr()` reads all buffered input in 32-byte batches and passes
    each byte to `ttyinput()`, as PIC32's `uartintr()` does. The first
    open enables the interrupt at the PIC and the device; close leaves it
    on, as on PIC32. Before that the console reads input by polling
    (`gfttygetc`).
  - `intr()` dispatches by PIC level and source with fixed cases, like the
    clock; a handler table can come with virtio in M4.
  - `intr()` raises the IPL to 7 before calling any handler, so handlers
    never nest; the exception return restores the interrupted level.
- **QEMU notes** (affect tests only):
  - `goldfish_tty` does not tell the character backend when its buffer has
    room again, so input past the first 128 bytes waits until QEMU's main
    loop wakes for something else; idle, that can take a second. The clock
    tick timer wakes it every tick, so the tests run the clock.
  - While an interrupt is raised but masked, the TCG vCPU takes and drops
    QEMU's global lock on every translated block, starving the main loop
    and its timers; a clock alarm does not fire then. The `intrnest` test
    turns the tty interrupt off while it stays in the handler.
- **Consequences:** interrupt latency is the longest handler. Separate
  interrupt levels can come later with real `spl` levels (D16).
- **Superseded in part by D100:** handlers nest; `intr()` raises only to
  `spltty`, and the clock preempts them.

## D34: 68030 caches stay off until M6
- **Context:** the 68030 has a 256-byte instruction cache and a 256-byte
  data cache, controlled by `CACR`. Without an MMU, every process runs at
  the same fixed addresses, so the instruction cache goes stale whenever
  the kernel writes code there: swap-in (the `u`/`u0` exchange in
  `longjmp`), `exec` loading a program, and `ptrace` writes. The data
  cache goes stale when a device writes memory (the Goldfish TTY's
  `READ_BUFFER`, virtio in M4, Amiga chip DMA), and without an MMU only
  the board's hardware (`CIIN`) can keep device registers out of it.
  QEMU emulates neither cache: it only stores the `CACR` bits, so no cache
  handling can be tested before M6 (D25).
- **Decision:** the kernel turns both caches off early in `_start`, with one
  `movec` that also clears them (`CI|CD`), instead of relying on the reset
  value: a bootloader such as Kickstart may hand over with the caches on.
  There is no cache flushing anywhere in the kernel.
- **Consequences:** correct on any 68030 regardless of caching hardware,
  at the cost of speed on real hardware. Cache management is an M6 task,
  on WinUAE, where it can be tested: enable the instruction cache (with
  burst fill), clear it after a process switch, at the end of
  `exec_clear()` and after `ptrace` writes, and decide on the data cache
  together with `CIIN` and device input. Supersedes the "cache enable"
  item of the assessment (`01-assessment.md`, section 2).
- **Superseded by D99:** M11 turns both caches on, with the clears listed
  there.

## D35: Machine-dependent sysctl requests skip the root check
- **Context:** `__sysctl()` in `sys/kernel/kern_sysctl.c` refuses any call
  that passes new data (`new != NULL`) unless the caller is root, before it
  looks at the name. `CPU_NLIST` (D24) is read-only but passes the symbol
  name as new data, so libc's `knlist` fails with `EPERM` for everyone but
  root. `ps`, `pstat`, `vmstat`, `iostat` and `fstat` are setgid, not
  setuid (`rootfs.manifest`), so they do not work for ordinary users. The
  PIC32 kernel has the same problem; it went unnoticed because RetroBSD on
  PIC32 is normally used as root. A port where `ps` works only for root is
  not acceptable.
- **Decision:** `__sysctl()` skips the root check for `CTL_MACHDEP` and
  leaves write permission to `cpu_sysctl()`. None of its three requests
  writes anything: `CPU_CONSDEV` refuses new data with `EPERM`
  (`sysctl_rdstruct`), `CPU_ERRMSG` ignores it and `CPU_NLIST` only reads
  the name. A writable machine-dependent request added later must call
  `suser()` itself. Every other top level keeps the root check.
- **Consequences:** `ps` and the other `knlist` users work for ordinary
  users, as far as the kernel is concerned. The check now runs after the
  name is copied in, so a bad name pointer gives `EFAULT` before `EPERM`.

## D36: virtio block driver `vd`, interrupt driven, MBR partitions
- **Context:** QEMU's m68k `virt` board has 128 virtio-mmio slots
  (`0xff010000`, `0x200` apart, interrupts on Goldfish PICs 2-5, source
  slot % 32 + 1) and forces the modern (virtio 1.0) interface: the
  registers, the rings and the configuration space are little-endian.
  QEMU fills the slots from 127 down, in command-line order. PIC32's
  `sd.c` does each transfer synchronously in `strategy` and copies the MBR
  partition entries straight into `struct diskpart`, whose `u_int` fields
  are little-endian on disk. Polling for completion with interrupts masked
  is the state in which QEMU's main loop, which completes disk requests,
  is starved by a pending masked interrupt (D33).
- **Decision:**
  - `sys/m68k/vd.c` ("virtio disk", block major 0, `/dev/vd0`, `vd0a`...)
    scans all 128 slots, from 127 down, when the first unit is probed, so
    `vd0` is the first `-device virtio-blk-device` on the QEMU command
    line. It accepts only `VIRTIO_F_VERSION_1` and reads the device's
    read-only flag; every value exchanged with the device is byte-swapped.
    Registers are read and written with `move.l` in inline assembly: GCC
    turns a masked `volatile` read into a byte `btst`, and virtio-mmio
    ignores accesses that are not 32 bits wide.
  - I/O is interrupt driven: `vdstrategy()` queues the buffer and starts
    the request; the interrupt, dispatched by `intr()` (D33), finishes it
    with `biodone()` and starts the next. One request is in flight per
    disk, on a static queue of 4 descriptors. The caches are off (D34), so
    the device writes straight into kernel or user buffers.
  - Partitions follow PIC32: an MBR in sector 0, minor = unit * 8 +
    partition, partition 0 is the whole disk, 1-4 the MBR entries. Writes
    to sector 0 are refused. The MBR is parsed by `sys/m68k/disklabel.c`,
    separate from the driver, so later disk drivers (Amiga IDE or SCSI)
    share it and an Amiga RDB parser can be added next to it (M6). Three
    partition bits allow 7 partitions per disk, enough for an Amiga disk
    with AmigaOS and BSD partitions.
  - The board `Config` puts root on `vd0a` and swap on `vd0b`. The `/dev`
    names in `rootfs.manifest` and `etc/fstab` change from `sd` to `vd`
    with the root filesystem task.
- **Consequences:** the driver needs a working `sleep()` in `biowait()`,
  including at boot when the root is opened. Without a disk, or without a
  filesystem on it, the kernel still stops at the D20 root panic until the
  mount task.

## D37: Big-endian on-disk and data formats, converted by the host tools
- **Context:** the endianness audit (M4) found that every file the build
  writes for the target assumes little-endian MIPS. `tools/fsutil` writes
  the superblock, inodes, directories, indirect and free-list blocks
  little-endian, through explicit byte helpers, open-coded shifts and raw
  host `unsigned` arrays. `tools/elf2aout` reads the ELF headers and
  writes the a.out header and symbol table in host order. The kernel and
  userland read all of these natively. The MBR is little-endian by
  definition, and the virtio interface is little-endian (D36). Some data
  files are byte streams or already big-endian (zoneinfo, `bogdict`,
  text), others are raw `struct` dumps committed as little-endian
  binaries (`adventure.dat`, `fortunes.dat`, `cards.pck`, `retroImage`).
  The structs in the dumps contain pointers and `long`s, so with the m68k
  2-byte alignment (D17) their layout also changes, not only their byte
  order.
- **Decision:**
  - Everything the kernel or userland reads natively is big-endian on
    the target: the filesystem, a.out files and binary data files. The
    kernel and userland keep reading native values; no byte swapping is
    added on the target, except where a format is little-endian by
    definition (MBR, virtio).
  - The host tools convert. `fsutil` and `elf2aout` read and write target
    values through explicit big-endian helpers, whatever the host's byte
    order; the MBR keeps explicit little-endian helpers. The tools are
    converted in place for m68k (D11, D14); they no longer produce PIC32
    images.
  - Raw struct dumps are not byte-swapped by hand. They are regenerated
    for the target ABI in M6. Until then the games and programs that read
    them (`adventure`, `fortune`, `monop`, `retroforth`) are left out of
    the m68k build and the root image.
  - Userland gets a `machine/endian.h` (`BYTE_ORDER == BIG_ENDIAN`), and
    `htonl`/`htons`/`ntohl`/`ntohs` are the identity.
  - `<sys/wait.h>` decodes the status with shifts and masks instead of
    LSB-first bitfields. The kernel builds the status numerically
    (`W_EXITCODE`, `W_STOPCODE`), and on big-endian GCC the `union wait`
    bitfields start at the most significant bit, so every `W*` macro
    would read the wrong bits.
- **Consequences:** images built by older `fsutil` versions or for PIC32
  are unreadable by the m68k kernel, and the reverse is also true. The
  `fsutil` magic numbers stay numeric (`FSMAGIC1/2`); the bytes on disk
  read `<<SF` instead of `FS<<`. The host-side `fsutil` keeps assuming a
  32-bit `time_t` (`gcc -m32`), which is unrelated to byte order.

## D38: Swap I/O sleeps: `vd` takes any byte count, `swtch` tests the u area
- **Context:** the first boot with an `fsutil` root (M4) reached the
  boot-time `newproc()`, which swaps out a copy of process 0 as process 1,
  and failed twice. PIC32's `sd` was polled and accepted any byte count;
  `vd` (D36) is interrupt driven and refused counts that were not whole
  sectors. Swap moves the u area and the data and stack segments with
  their byte sizes (`icode` is a few dozen bytes), and `swap()` now sleeps
  until the interrupt. During that swap-out `newproc()` points
  `u.u_procp` at the child, so `swtch()` took process 0 for a user
  process and `longjmp`ed to its `u_qsave`, which had never been set: the
  kernel ran from address 0 through the zeroed vector table into `_start`
  and booted again.
- **Decision:**
  - `vd` accepts any byte count, as `sd` did. The whole sectors go to
    the caller's buffer; a partial last sector goes through a 512-byte
    bounce buffer per disk, zero padded on write, and only the requested
    bytes are copied out on read. A zero count finishes at once.
  - `swtch()` decides whether it runs in process 0 by whose u area is in
    `u` (`proc[0].p_addr == &u`), not by `u.u_procp`. In every other case
    the two tests agree.
- **Consequences:** (superseded in part by D40: `swap()` no longer sleeps)
  swap I/O may sleep anywhere it is done, which PIC32
  never exercised; later swap tests (M4) must cover a user process being
  swapped while it waits. The `rootfs` smoke test checks the boot-time
  swap; `vdbytes` checks partial sectors.

## D39: User programs stay a.out; `elf2aout` reads only m68k ELF
- **Context:** the backlog asked for "the m68k a.out magic" in
  `elf2aout`, for a choice between converting and dropping the kernel's
  ELF loader, and for a choice on the `-s` symbol-file mode. `exec_aout.c`
  accepts only machine ID 0 (`MID_ZERO`) with OMAGIC; the BSD m68k
  machine IDs (`MID_M68K`, `MID_M68K4K`) describe 8 KB and 4 KB page
  layouts that do not apply without an MMU. `exec_elf.c` loads only one
  read-write-execute `PT_LOAD` segment, so it refuses the two segments
  `src/elf32-m68k.ld` makes, refuses programs without bss, and checks for
  little-endian MIPS. `-s` writes 4.4BSD `nlist` records that libc
  `nlist()` cannot parse, and no Makefile uses it.
- **Decision:**
  - User programs are OMAGIC a.out with machine ID 0, as on PIC32; only
    the header's byte order changes (D37).
  - `elf2aout` reads every ELF field through big-endian helpers, so it
    gives the same output on any host, and refuses anything but a
    32-bit big-endian `EM_68K` executable with program headers. `-s` and
    the symbol translation are removed; the section headers are not
    read.
  - `exec_elf.c` stays in the tree but is out of the m68k kernel: it is
    `optional exec_elf` in `files.kconf`, and its `execsw` entry is
    under `#ifdef EXEC_ELF`. Fixing it is the lowest priority M6 task.
- **Consequences:** a.out files carry no symbols (`a_syms` is 0), as
  before. Kernel and userland ELF files cannot be run directly; QEMU loads
  the kernel ELF with `-kernel`, which does not involve `elf2aout`.

## D40: `swap()` waits for its I/O without a context switch
- **Context:** the `swap` smoke test (M4) forks a user process and swaps
  parent and child out and in at every turn. The kernel restarted itself
  after a few turns. `swap()` slept until the `vd` interrupt (D38), and
  the sleep runs `swtch()`, which may `longjmp` to process 0 and so
  exchange the contents of `u` and `u0`. Swap I/O moves the u area from
  `p_addr` (`&u` in `newproc()`) or into `u0` (`swapin()`), and virtio
  reads and writes that memory while the request is in flight, so the swap
  image or the incoming u area could hold the other process's u. In
  `newproc()` the sleep also runs with `u.u_procp` pointing at the child.
  PIC32's `sd` finished every request inside the strategy routine, so
  `swap()` never actually slept there. The bug depends on timing: with
  gdb breakpoints in `longjmp` the test passed.
- **Decision:** `swap()` waits for `B_DONE` by calling `idle()` (`stop`
  at IPL 0) instead of `sleep()`, then sets `noproc` back to 0. No other
  process runs during swap I/O, so `u` and `u0` stay put. Nothing is
  lost: only one user process is in core, and swap I/O runs in it or in
  process 0 (`sched()`). Other block I/O still sleeps. D38's `swtch()`
  test of `proc[0].p_addr` stays.
- **Consequences:** supersedes the D38 consequence that swap I/O may
  sleep. Interrupts are still taken while waiting, but the time is
  counted as idle. The `swap` smoke test checks a forked process's data,
  bss and stack across swaps while it sleeps on a pipe.

## D41: Swap to a memory disk before M6
- **Context:** only one user process is in core (D5), so every switch
  between processes swaps whole processes. On disk that is slow, above
  all on the Amiga under WinUAE (M6). The `virt` board has 16 MB, of
  which the kernel and the user window use 768 KB. Several processes in
  core (slots without an MMU, or the PMMU) are a larger change and still
  undecided (assessment section 6). PIC32 RetroBSD already swapped to RAM
  on boards that had it (`sdramp.c`, `sramc.c`, `spirams.c`).
- **Decision:** add a memory-backed block device in M4, `md`, that the
  board `Config` can name as the swap device (`swap on md0`). Its storage
  is the physical memory above `USER_DATA_END` up to the bootinfo memory
  size, and its strategy routine copies with `bcopy` and completes the
  request at once. The process model, `swap()` and `sched()` stay as they
  are. `vd0b` remains a valid swap device.
- **Consequences:** a process switch costs a copy of the process's size
  instead of disk I/O. Swap I/O is synchronous, as on PIC32, so D40's
  wait loop never runs for `md`. The size of the swap area depends on the
  machine's memory; on QEMU it is set with `-m`.

## D42: m68k crt0 and libc machine layer
- **Context:** M5 needs the machine-dependent part of libc: `crt0`, the
  system call stubs, `setjmp`/`longjmp` and the signal trampoline. The
  generic libc has no C versions of `bcmp`, `bcopy`, `bzero`, `ffs`,
  `index`/`strchr`, `rindex`/`strrchr`, `strcmp`, `strlen` or `memmove`;
  MIPS supplies them in assembly. GCC for m68k-linux returns pointers in
  `a0` (and copies them to `d0`), and callers read `a0`.
- **Decision:**
  - The string routines are NetBSD's `common/lib/libc/arch/m68k/string/*.S`
    (commit `f7ee448f3b88`), copied unchanged into `src/libc/m68k/string/`.
    `sys/m68k/asm.h` is a subset of NetBSD's `<machine/asm.h>` and defines
    `__SVR4_ABI__`, so pointer results are set in `a0` as well. `ffs.S` is
    built with `-D_LIBC`, otherwise it is named `__ffssi2`. The `m68k`
    archive is extracted last in `src/libc/Makefile`, so these objects
    replace the `compat` C versions of the same name.
  - System call stubs (`SYS.h`): the number goes in `d0` with `moveq` up
    to 127 and `movel` above, then `trap #0` (D23); on carry they branch
    to `cerror`, which stores `errno` and returns -1 in `d0` and `a0`.
    `ptrace` clears `errno` first. `sigaction` pushes its three arguments
    again with the trampoline as the 4th and a dummy return address below.
    The trampoline calls `sigreturn(&sigcontext)` at `sp + 12` after the
    handler returns (D31), and exits with the errno if that fails.
    `vfork` stays a plain stub: libc's `SYS_vfork` is 2, which is `fork`.
  - `jmp_buf` is 33 longs: `d2`-`d7`, `a2`-`a6`, `sp`, return address,
    mask-saved flag, signal mask, `fp2`-`fp7` (12 bytes each). `longjmp`
    turns 0 into 1. `setjmp`/`longjmp` save and restore the mask with
    `sigprocmask`; `_setjmp`/`_longjmp` do not; `sigsetjmp` chooses.
  - `crt0`'s `_start` passes `argc`, `argv` and `envp` (D30) to the C
    `__start` as arguments, with a zero return address. `alloca` is
    `<alloca.h>`'s `__builtin_alloca`; nothing is needed in libc.
- **Consequences:** `src/crt0.o` and `src/libc.a` build for m68k. The
  smoke tests `libcrt0`, `libstring`, `libsys`, `libsetjmp` and
  `libsignal` run a C `/sbin/init` linked with them. The signal `code`
  argument is only meaningful for hardware traps; after `kill` it is
  stale, as in 2.11BSD.

## D43: 64-bit integer helpers from compiler-rt 12.0.0
- **Context:** `src/libc/runtime/` holds compiler-rt 12.0.0 sources (plus
  a `__mips__` alias edit in `int_lib.h` that m68k does not need, since
  GCC defines `__ELF__`). The MIPS build used them for soft float and
  64-bit division. With `-mcpu=68030 -m68881` GCC inlines 64-bit
  multiply and most shifts and all 32-bit and FP arithmetic, but calls
  `__divdi3`, `__moddi3`, `__udivdi3`, `__umoddi3`, the shifts
  `__ashldi3`/`__ashrdi3`/`__lshrdi3` (by a variable count, at `-Os`
  depending on context), and the conversions between 64-bit integers and
  `float`/`double` (`__fix[uns]{s,d}fdi`, `__float[un]di{s,d}f`), which the
  68881 does not have. Checked with `nm -u` on a probe at `-O0`, `-Os`
  and `-O2`. `long double` (`xf`) conversions are also called, but no
  built program uses `long double`, and compiler-rt's `xf` code assumes
  the x86 80-bit layout. `__ctzdi2`, `__ffsdi2`, `__popcount*`,
  `__paritysi2` come only from explicit builtins, which nothing uses.
- **Decision:** `src/libc/runtime/Makefile` builds only those 16 helpers.
  The ones missing from the tree (the shifts and the eight conversions)
  are added from the `llvmorg-12.0.0` tag, unchanged, to match the other
  files. The soft-float objects are no longer built (D12); their sources
  stay as reference. The conversions use compiler-rt's hardware-FPU paths
  (`__SOFT_FP__` is not defined).
  - Licence: the compiler-rt files are Apache-2.0 WITH LLVM-exception
    (their SPDX headers), as were the ones already in the tree.
    `src/libc/runtime/LICENSE.txt` held only the older NCSA/MIT text, so
    it is replaced by compiler-rt 12.0.0's `LICENSE.TXT` (Apache 2.0, the
    LLVM exceptions and the legacy NCSA/MIT licence), as Apache 2.0
    section 4(a) requires for redistributed sources. Apache 2.0 files may
    sit in the BSD-licensed tree, each file keeping its licence. The LLVM
    exception lifts 4(a), 4(b) and 4(d) for the helpers compiled into
    programs, so binaries need no notice. Of the programs linked with
    libc, `sre` is GPLv3 or later, which is compatible with Apache 2.0.
- **Consequences:** the `libint64` smoke test checks every helper,
  including ties to even and sticky bits in the conversions; the
  68881's extended precision does not change the results, because the
  helpers' intermediate sums are exact in extended precision. A program
  using `long double` with 64-bit integers would fail to link (missing
  `__floatdixf` etc.) until helpers written for the 68881 format are
  added.

## D44: floating point in libc and libm
- **Context:** the M5 audit of the FP code in `src/libc` (`atof`,
  `strtod`, `ecvt`/`fcvt`/`gcvt`, `doprnt` `%e`/`%f`/`%g`, `doscan`,
  `frexp`/`ldexp`/`modf`, `isnan`/`isinf`) and `src/libm`. Almost all of
  it is portable V7/4.3BSD C that does its arithmetic through `double`
  and needs no change on the 68881. Four places assume the PIC32's
  32-bit `double` or little-endian words, and `sys/m68k/float.h` already
  gives the IEEE double values:
  - `include/math.h` defined `HUGE_VAL` as `FLT_MAX` (3.4e38), so
    `ldexp`, `exp`, `log`, `tan`, `j0`/`j1`/`jn` returned a finite 3.4e38
    for overflow and poles. `printf("%f", exp(1000.))` printed 39 digits.
  - `src/libm/fmod.c` unpacked a double with the low word first, so
    every `fmod` was wrong on big-endian.
  - `doscan.c` kept the `%f`/`%lf`/`%e` stores under `#if HAVE_FLOAT`,
    which was never defined (a size saving on PIC32): `scanf` counted
    the match but stored nothing.
  - `ldexp` returned `HUGE_VAL` for exponents `>= DBL_MAX_EXP`, but
    `frexp` mantissas are in [0.5, 1), so 1024 is still finite:
    `ldexp(1., 1023)` overflowed.
- **Decision:**
  - `HUGE_VAL` is `__builtin_huge_val()` (+Inf), as ISO C allows and
    GCC's own headers do.
  - `fmod.c`'s union orders its words by `__BYTE_ORDER__`, as `wait.h`
    does (D37).
  - The `HAVE_FLOAT` guard is removed and `doscan.c` includes
    `<stdlib.h>` for `atof`; the FPU is mandatory (D12), so scanf can
    always convert.
  - `ldexp` overflows only above `DBL_MAX_EXP`.
  - `frexp(±Inf)` returns the infinity with exponent 0. It used to loop
    forever (`Inf/2` is `Inf`), which the Inf `HUGE_VAL` would otherwise
    make reachable through `log(exp(1000.))`.
  - The libm algorithms (Newton `sqrt`, Cody–Waite polynomials) stay;
    they are within 1e-14 of the correctly rounded results tested.
- **Consequences:**
  - `-std=gnu99` implies `-fexcess-precision=fast`: a `double` result
    can stay in a 68881 register at 64-bit precision, so comparing it
    exactly with a constant can fail. The tests store results to
    `volatile double` first; programs that compare floats exactly can
    behave differently from MIPS. Setting the FPCR rounding precision
    to double is possible later, but is not done.
  - Smoke test `libfp` (printf, scanf, atof/strtod, ecvt/gcvt, modf,
    frexp/ldexp, isnan/isinf, HUGE_VAL and 20 libm results). Libc tests
    now link `-lm -lc`, and `run.sh` builds `src/libm`. Each of the fixes
    above, and fewer `sqrt` iterations, is caught when reverted.
  - Remaining known limits, not port-specific: `ldexp` flushes results
    below `DBL_MIN_EXP - 2` to 0 (no denormals), `sqrt(Inf)` is NaN, and
    there is no `long double` libm.

## D45: building the userland and the root image

- **Context:** the M5 task builds the reduced userland with GCC and packs it
  into `sdcard.img`. The first full build showed:
  - `m68k-linux-gnu-gcc` predefines `linux`, `__linux`, `__linux__` and
    `__gnu_linux__`; `virus` took its Linux branch and wanted `termios.h`.
  - With `-ffreestanding`, GCC knows nothing about `exit`/`abort` being
    noreturn, so `basic`, `viless`, and flex scanners (`awk`, `atc`) fail
    `-Werror=return-type`; and `abs`/`labs`/`fabs` are not built-ins, so
    the calls need libc, which had no `abs`, `labs` or `fabs` objects.
  - `tip`'s `zzhack` union read `short`/`char` members out of a
    `char *` set to `(char *)TRUE`; on a big-endian CPU those are the
    high bytes, i.e. 0. Every boolean and character variable was off.
  - A few new GCC warnings (`-Wmisleading-indentation` in `scm`,
    `-Wint-in-bool-context` in `backgammon`).
  - `rootfs.manifest` still listed PIC32 devices, the native toolchain
    (D8), the PIC32 hardware programs (D18) and PIC32 machine headers.
- **Decision:**
  - `target.mk` undefines the four `linux` macros for userland, and the
    clangd `compile_flags.txt` files follow. The kernel does not test them.
  - `exit`, `_exit` and `abort` are declared
    `__attribute__((__noreturn__))`; libc gains `abs.o`, `labs.o` and
    `fabs.o`.
  - `tip`'s `zz_boolean`/`zz_character` become `int`, the size of the
    pointer they alias, and `tip` builds with `-fno-strict-aliasing`.
  - `scm` and `backgammon` are fixed in place.
  - `retroforth`, `adventure`, `fortune` and `monop` stay out of the build
    and the manifest (little-endian data files, D37); they come back in M6.
  - `src install` installs `termcap.small` as `/etc/termcap` (avoiding the
    host `ex` run that rebuilds `termcap.full`) and the `libvmf` and
    `libgpanel` man pages.
  - The manifest's devices follow `sys/m68k/devsw.c`: `vd0`/`vd1` with
    partitions a-d, `md0`, `swap*`, the character devices of majors 0-6
    with one `tty0` (`NGFTTY` is 1) and the ptys. `/include/machine` lists
    the m68k headers. `etc/fstab` mounts `vd0`; `etc/ttys` has `tty0` only.
  - The top-level `make` builds the kernel in `sys/m68k/virt`.
- **Consequences:**
  - `make` at the top builds tools, kernel, userland and `sdcard.img`;
    `fsutil --check` is clean, and the image boots to multi-user in QEMU
    (login as root, `ls`, `ps`, `df`, `bc` work by hand).
  - Smoke test `userland`: runs the top-level make, fails on any manifest
    file that was not installed and checks the image with `fsutil`.
    Reverting each fix above (or adding a bogus manifest entry) is caught.
  - Still PIC32-flavoured: `/etc/rc` sets hostname `pic32`, and
    `etc/MAKEDEV` knows `sd*` only.

## D46: the per-process memory limit is the user window

- **Context:** `MAXMEM` in `sys/include/param.h` was 96 KB, sized for
  PIC32's 128 KB of RAM. It caps `exec` (`exec_estab`) and `brk`
  (`kern_mman.c`) and is printed as "user mem". The m68k user window is
  256 KB (`USER_DATA_SIZE`, D16), so programs between 96 and 256 KB were
  refused. Testing the new limit found three more bugs:
  - `exec_estab` summed text, data, heap and stack but not bss, so an
    a.out whose bss reached into the stack was loaded and run (in this
    case jumping to address 0, which hung the machine).
  - `execve` tried every format handler until one returned 0, so the
    a.out handler's `ENOMEM` was overwritten by the script handler's
    `ENOEXEC`.
  - libc `sbrk` (from RetroBSD's MIPS libc) printed "Out of memory" and
    returned the *old* break on failure. 2.11BSD returns -1, and
    `malloc`, `sh` and `csh` test for -1; so they took a failed `sbrk`
    as success and used memory beyond the break, which here can be the
    stack.
- **Decision:**
  - `MAXMEM` moves to `sys/m68k/machparam.h` as `USER_DATA_SIZE`: text,
    data, bss, heap and stack together may fill the window. The `brk`
    check then stops the heap at the current stack.
  - `exec_estab` counts `bss.len` in the `MAXMEM` sum.
  - `execve` stops at the first handler that returns anything other
    than `ENOEXEC` ("not my format"), as NetBSD's `check_exec` does.
  - `src/libc/m68k/sys/sbrk.c` returns -1 on failure, with `errno` set by
    the `_brk` stub, and no longer prints a message. The MIPS copy is
    left as it is (D11).
- **Consequences:**
  - The banner says "user mem = 256 kbytes"; a process can grow to
    256 KB, and whole-process swapping moves up to that much.
  - Smoke test `libmem`: an init with 160 KB of bss runs; `sbrk` in 4 KB
    steps fails with `ENOMEM` within 16 KB of the stack; a `fork` with the
    window full swaps both processes and the patterns survive; an a.out
    with 255 KB of bss is refused with `ENOMEM`. Reverting `MAXMEM`, the
    `brk` check, the bss term, the `execve` loop or `sbrk` is caught.
  - The stack can still grow down into a heap that has been extended
    after it; `growstack` catches it only at the next trap (as before).

## D47: end-to-end userland smoke test and awk fixes

- **Context:** the last M5 task boots `sdcard.img` to a shell and checks
  the core commands. The first run showed that `awk` printed `$0` for
  any program. That bug is not m68k-specific: RetroBSD's switch of the
  V7 awk lexer from lex to flex broke it on PIC32 too, as a native host
  build of the same sources shows. The hostname in `etc/rc` was still
  `pic32`.
- **Decision:**
  - Smoke test `userland-e2e` (`run.sh`; named for the range of
    userland it covers, not just the shell) boots the real image through `init`,
    `rc`, `getty` and `login`, and drives the console through a FIFO.
    It logs in as root and types each line of `userland-e2e.cmds` followed by
    `echo @@N@`, waiting for that marker before sending the next line.
    It then sends `sync; halt` and requires QEMU to exit with status 0.
    Every line of `userland-e2e.expect` must appear as a whole console line;
    `@PASSWD_LINES@` stands for the line count of `etc/passwd`. Expected
    values are computed independently (for example `2^100`, the MD5 of
    `abc`, and the big-endian `od -x` words).
  - `etc/rc` sets the hostname to `m68k`.
  - The `awk` fixes:
    - `awk.lx.l`: flex ignores the custom `input()` and reads `yyin`,
      so awk read its input data as the program. A `YY_INPUT` now calls
      `input()`, which reads the program string `lexprog` up to its NUL
      (otherwise `yyin`, for `-f`).
    - `awk.lx.l`: the start-state switch (`INITIAL` to `A`, and `sc` to
      `A` returning `}`) now uses flex's `YY_START`.
    - `parse.c`: `ALLOC` sizes nodes as `sizeof(node) + n` pointers,
      because `BOTCH` became 0.
    - `b.c`: `cfoll` shares equal follow sets, so `freetr` clears the
      duplicates before freeing them; `cgotofn` no longer frees
      `state[0]`, which is `foll[0]`. Both were double frees, found
      with ASan.
  - Known limits of this V7 awk that remain: `/=/` lexes as the `/=`
    operator (write `/[=]/`), and a program with only `BEGIN` still
    reads its standard input.
- **Consequences:** `make check` boots the full system and exercises
  the shell, text tools, `awk`, `bc`, files, pipes, background jobs,
  `ps`, `df` and `cal`. Each run takes a few minutes, mostly for the
  build. The hostname, a bogus expected line and reverting the `awk`
  fixes are each caught.

## D48: BASIC INP/OUT through /dev/mem

- **Context:** `basic`'s `OUT addr,value` and `INP(addr)` (PEEK/POKE)
  used the RetroBSD `ustore`/`ufetch` syscalls, removed in D24, and have
  been no-ops since. They should work again, at the least effort, and
  only for root. The kernel already has `/dev/mem` (`sys/m68k/mem.c`),
  which reads and writes kernel RAM and the user window.
- **Decision:**
  - `basic` reads and writes the 32-bit word at `addr & ~3` (as
    `ufetch`/`ustore` did) through `/dev/mem`: read-only for `INP`,
    read-write for `OUT`. If the open, seek or transfer fails it prints
    the `perror` message and stops the program with a new "Memory
    access" error. No syscalls are re-added.
  - `/dev/mem` and `/dev/kmem` become mode 0640 (root, group wheel; `ps`
    and `pstat` are setgid wheel). They were 0664, so anyone could read
    them.
  - The 4.4BSD securelevel policy is kept: `init` raises the securelevel
    to 1 in multi-user mode, where opening `/dev/mem` for writing gives
    `EPERM` even for root. So `OUT` works in single-user mode only, which
    is acceptable: BASIC programs that poke memory are not expected to
    run in multi-user mode. (Without an MMU this protects little, since
    any program can write kernel memory through a pointer.)
  - `rootfs.manifest` gave `/dev/null`, `/dev/zero` and `/dev/tty` mode
    `666`, which `fsutil` reads with `strtoul(..., 0)` as decimal (octal
    1232). Non-root users could not read them. They are now `0666`.
- **Consequences:**
  - Smoke test `basic` uses the same console driver as `userland-e2e`
    (`run_console`), so it fails separately. Two new line types in the
    `.cmds` files, `@send` (type without a marker) and `@wait` (wait for
    a console line), let it drop to single-user with `kill -TERM 1`.
    Making `/dev/mem` readable again, opening it read-write for `INP`,
    dropping the error, or dropping the alignment is caught; so is the
    old `/dev/null` mode, by a new `userland-e2e` line.
  - Only RAM is reachable; device registers are not. On the Amiga,
    reaching the custom chips and CIAs is an M6 task.

## D49: Choose the bring-up platform first (new M7)

- **Context:** D7 and D25 made the Amiga under WinUAE the first real board
  and the place to validate what QEMU cannot emulate (bus and address
  errors, FPU exceptions, `fsave`/`frestore`, `rte` format errors, PMMU).
  WinUAE may be heavy to integrate into the agent workflow, which needs
  scripted boots and a remote debugger, and other emulators model a 68030
  with a PMMU too.
- **Decision:**
  - A new milestone M7, "Bring-up platform", comes before any board work.
    It evaluates Hatari (TT emulation with the PMMU), stock WinUAE, WinUAE
    forks, FS-UAE and ARAnyM against three requirements: runs on Linux,
    a competent remote debugger (CLI or MCP), and MMU emulation accuracy.
    It ends with a recorded choice of platform and first board.
  - The old M6, "Optional / future", moves after it and is split into
    smaller milestones (M9-M17, D51, D53).
  - Older decisions are not edited for the renumbering: "M6" in D1-D48
    means that old milestone. D7 and D25 are marked as reopened.
- **Consequences:** the Amiga is no longer assumed as the first board;
  Amiga-specific tasks (RDB partitions, custom chip access from `basic`)
  depend on the choice. Until it is made, no emulator other than QEMU is
  integrated.
- **Superseded in part by D61:** only stock WinUAE is evaluated; Hatari
  and the Atari TT030 are deferred, and the WinUAE forks, FS-UAE and
  ARAnyM are not evaluated.
- **Superseded in part by D62:** WinUAE joins `make check` before the
  platform choice, for CPU tests only.
- **Superseded in part by D63:** the choice is made: WinUAE and the
  A3000.

## D50: Assess memory models before board work (new M8)

- **Context:** the kernel has one memory model: one user process in core
  in a fixed window, whole-process swapping and no MMU (D5, D41, D46).
  The 68030's goal is full virtual memory with the PMMU. Board bring-up
  and the rest of the old M6 would add more code that assumes the current
  model.
- **Decision:**
  - A new milestone M8, "Memory models", comes after the platform choice
    (M7) and before the board work (M9, D51). It inventories what assumes the
    current model, studies how 2.11BSD, 4.4BSD and NetBSD separate the
    memory model, and decides whether one codebase can build kernels for
    both models, selected at configuration time. The interface must not
    exclude a later 68040 MMU model, but no 68040 work is planned.
  - If feasible, M8 also puts the current model behind the chosen
    interface without changing behaviour, adds the selection with the
    current model as the default and a stub virtual memory model, builds
    both in `make check`, and plans the virtual memory implementation.
    Implementing virtual memory is not part of M8.
  - The old M6 task "Evaluate keeping several user processes in memory"
    moves into M8.
- **Consequences:** PMMU code written in M8
  can only run on the M7 platform; the assessment itself does not need it.

## D51: Split the old M6 into milestones M9-M16

- **Context:** after D49 and D50, the old M6, "Optional / future", mixed
  board bring-up, validation, userland, tuning and low-priority items
  such as BASIC `INP`/`OUT` on Amiga chip registers. Board hardware
  support (serial ports, a console on screen with keyboard input) had no
  task at all.
- **Decision:** the old M6 is split:
  - M9, board bring-up: the board chosen in M7 with an early console,
    the clock interrupt, a kernel loader and a RAM disk root.
  - M10, board hardware support: interrupt-driven hardware serial ports,
    and a console TTY on the display with keyboard input. Both can be the
    console and take logins. Later also the disk driver (with RDB
    partitions if it is the Amiga) and the real-time clock.
  - M11, hardware validation: the D25 recheck and cache management (D34).
  - M12, virtual memory, as planned in M8.
  - M13, memory size and tuning beyond the 128 KB heritage limits.
  - M14, userland completeness: target-format data files (D37) and
    running ELF directly (D39).
  - M15, performance: the alignment (D17) and signal set call (D19)
    experiments.
  - M16, future: BASIC `INP`/`OUT` on hardware registers (D48), low
    priority (M17 since D53).
- **Consequences:** "M6" in D1-D48 means the old milestone; its tasks are
  now in M9-M17. The board-specific wording in M9-M17 follows the M7
  choice.

## D52: 4.4BSD and NetBSD as reference and source code

- **Context:** the port already reads 4.4BSD (hp300, luna68k) and NetBSD
  for its m68k design (D22, D23, D25 and others) and has copied code from
  NetBSD (the string routines, D42). The memory model work (M8) and the
  board work (M9 onwards) will lean on them more. Which sources may be
  read, and which may be copied, was only recorded case by case.
- **Decision:**
  - 4.4BSD (including its hp300 and luna68k ports) and NetBSD are valid
    references for design and behaviour.
  - NetBSD source code may be copied ("cherry-picked") to fill in an
    implementation where that is needed, rather than writing it anew.
    Its BSD licence is compatible; copied files or fragments keep their
    copyright and licence notices and name the NetBSD file they come from.
  - Every time implementation code is transferred from another code base,
    the user is told explicitly: the source (project, file and version),
    what was taken, how much was changed, and the licence. Design read
    from a reference without copying code needs no such flag. Code from
    other sources (for example compiler-rt, D43) still needs its licence
    checked and a decision of its own.
- **Consequences:** copied code stays traceable to its origin, and the
  user can review each transfer and its licence when it happens.
- **Amended by D82:** 4.4BSD-Lite2 code may be copied too, under the same
  rules.

## D53: Assess bringing TCP/IP back (new M16)

- **Context:** RetroBSD removed 2.11BSD's networking to fit PIC32. Only
  the socket syscall slots (stubs), `include/netinet/in.h`, a few socket
  users and the PIC32-only WIZnet library remain; the stack is not in this
  repository's history. The 68030 boards have more memory and can carry
  network hardware.
- **Decision:** a new milestone M16, "Networking (TCP/IP)", before the
  future items (now M17). It first assesses feasibility and estimates the
  effort: what is missing against 2.11BSD, which source to use (2.11BSD,
  4.4BSD or NetBSD parts, D52), the fit in memory and with the memory
  models (M8), and the hardware. The hardware target is SLIP over the M10
  serial ports and one Ethernet board per platform (`virtio-net` on QEMU
  `virt`, one board for the M7 platform). Implementation tasks are added
  only if the assessment decides to go ahead.
- **Consequences:** M16 depends on M10 (serial ports) and, for the
  Ethernet board, on M7 and M9. The milestone after it, "Future", is M17.

## D54: Remove the stale PIC32 code before the next milestones (new M6)

- **Context:** D11 abandoned PIC32 but kept its code and docs as reference
  until told otherwise (also D13). M0-M5 are done: the m68k kernel and
  userland build and boot, and what was needed from the PIC32 code has
  been ported. The leftovers (`sys/pic32/`, the MIPS libc and startup,
  `clang-config.mk`, PIC32-only libraries and programs, PIC32 docs) now
  get in the way of searches, `clangd` and readers.
- **Decision:** a new milestone M6, "PIC32 cleanup", before the bring-up
  platform choice. It inventories the PIC32 and MIPS content, removes as
  much as possible in focused commits with `make check` passing after
  each, and rewrites the docs for the m68k system. Anything kept gets a
  reason in the inventory. Git history keeps the removed code as
  reference. The milestones after it move up by one: bring-up platform
  M7, memory models M8, board work M9-M10, validation M11, virtual memory
  M12, memory size M13, userland M14, performance M15, networking M16,
  future M17. The numbers in D49-D53 are the new ones.
- **Consequences:** supersedes the "keep PIC32 code and docs" part of D11
  and D13 once M6 is done; until then the M6 tasks are the only place
  where PIC32 code is deleted. The M1 task to delete `clang-config.mk`
  moves into M6.

## D55: A native C compiler as future work (M17)

- **Context:** D8 kept native compilers and tools out of scope; all code
  is cross-built with GCC on the host. A 68030 system with a disk and
  more memory than PIC32 can host a small compiler, and vbcc and the
  maintained fork of PCC both have a 68k backend.
- **Decision:** M17 gets tasks to evaluate vbcc against PCC (code quality,
  FPU, ABI compatibility with the GCC-built libc, assembler and linker
  needs, a.out output, memory fit, licence), then port the chosen compiler
  with an assembler, linker and the files native builds need, tested by
  compiling and running a program on the target. GCC stays the system
  compiler for building the tree.
- **Consequences:** reopens D8 for the C compiler and its tools only. The
  old native tools (`as`, `ld`, `cc`, `adb`, PCC/`ccom`, `lcc`, `smlrc`)
  are not revived unless the evaluation picks one.

## D56: Amiga chipset access through a dedicated interface

- **Context:** the M17 task let `basic` `INP`/`OUT` reach the Amiga
  custom chips and CIAs through `/dev/mem` (D48). Raw register access
  gives no chip RAM allocation for DMA, no coordination with the kernel's
  own drivers and nothing reusable by other programs.
- **Decision:** replace that task with an analysis of how to expose the
  chipset: system calls behind a userland library API and/or device
  files in `/dev`, followed by implementing the chosen interface.
  `basic` becomes one consumer of it.
- **Consequences:** `/dev/mem` stays the generic PEEK/POKE path (D48); the
  chipset interface depends on the board work (M9, M10) and is designed
  with the memory models (M8, M12).
- **Superseded in part by D64:** the chipset tasks are now in M18.

## D57: Hardware manuals are linked and fetched, not committed

- **Context:** M7 adds the CPU manuals under `docs/hardware/`, committing
  those that may be redistributed. The first two, MC68030UM (third
  edition, Motorola) and MC68881UM (second edition, Motorola/Freescale
  1989), both say "All rights reserved. No part of this book may be
  reproduced, in any form or by any means, without permission in writing
  from the publisher". NXP hosts both, but its server refuses `curl`
  (404) while `wget` works.
- **Decision:** do not commit them. `docs/hardware/README.md` links each
  manual and summarises which sections the port uses;
  `docs/hardware/fetch.sh` downloads them with `wget` into the gitignored
  `docs/hardware/pdf/`, warns if a file's SHA-256 differs from the copy
  verified here, and makes a text copy with `pdftotext` for searching.
  Later manuals (board documentation) follow the same rule unless their
  licence allows redistribution; MC68000UM (ninth edition, © Motorola
  1993) and M68000PRM (© Motorola 1992), neither granting permission,
  were added on these terms.
- **Consequences:** reading the manuals needs a one-time fetch and network
  access; code cites them by name and section (for example "MC68030UM
  8.4"). The MC68030UM text is OCR of a scan, with split words.

## D58: Manuals without a public download are copied from local media

- **Context:** the Amiga Hardware Reference Manual (3rd edition) is
  needed before the M7 platform choice. It has no official download; the
  Amiga Developer CD v2.1 has it as AmigaGuide-to-HTML pages
  (`Reference/HTML/Hardware_Manual.html`), and the CD's `COPYRIGHTS` file
  reads "Copyright (c) 1985-1999 Amiga, Inc. All Rights Reserved". So
  D57's rule applies, but `fetch.sh` has nothing to download.
- **Decision:** `docs/hardware/fetch.sh` copies the manual from a mounted
  CD named by `AMIGA_DEVCD` into the gitignored `docs/hardware/amiga-hrm/`,
  with a text copy of every page (`Hardware_Manual.txt`) for searching,
  and the Rigid Disk Block pages and headers into `docs/hardware/amiga-rdb/`.
  `docs/hardware/README.md` indexes it as for D57. Other manuals that
  are only on local media follow the same pattern: an opt-in variable
  naming the source, and a gitignored directory per manual.
- **Consequences:** these copies are only readable by those with the CD; the HRM is
  cited as "HRM" with the chapter and page title. The copy has no
  checksum, since there is no single file to verify.

## D59: Non-public manuals are listed by checksum and placed by hand

- **Context:** the Gayle specification exists in two revisions: June 24,
  1991 on archive.org (a scan without the register pages) and July 10,
  1991 (with them, and OCR'd), which is not publicly available. It cannot
  be downloaded or committed (D57), but the port needs it.
- **Decision:** `docs/hardware/fetch.sh` lists such manuals with their
  SHA-256 and `-` instead of a URL. If the file is in
  `docs/hardware/pdf/`, the script checks it and makes the text copy;
  otherwise it says where to place it. `docs/hardware/README.md` marks
  the manual as not public and names the public revision, if any.
- **Consequences:** contributors without the file read the public
  revision and the README's summary; code that relies on the non-public
  revision cites it by name, date and section.

## D60: Hardware references come from NetBSD, not Linux

- **Context:** the board work (M7 onwards) needs working drivers to check
  the manuals against. The Gayle notes first used Linux's driver for this,
  but Linux is GPL: reading its code while writing ours risks GPL
  fragments reaching the BSD-licensed tree by accident.
- **Decision:** for hardware behaviour and driver implementation, the
  references are NetBSD and 4.4BSD (D52), plus the manuals and emulator
  behaviour. Linux and other GPL sources are not read or cited as
  implementation references, and nothing is copied from them.
  - Emulator source (QEMU in `docs/qemu`, WinUAE, Hatari and the other
    M7 candidates) may be read to check what the emulator does, since
    its code is unlike a driver and the risk of it reaching the
    implementation is low. It is not used as a reference for how our
    drivers program the hardware, and nothing is copied from it.
- **Consequences:** hardware notes cite NetBSD files and revisions; the
  Gayle caveats in `docs/hardware/README.md` were re-checked against
  NetBSD's `wdc_amiga.c` 1.43 and `gayle.h`. Where NetBSD lacks a driver,
  the manuals and the emulator are the reference, and a different source
  needs its own decision.

## D61: Evaluate only stock WinUAE in M7; defer Hatari and the TT030

- **Context:** M7 was to evaluate Hatari, stock WinUAE, WinUAE forks,
  FS-UAE and ARAnyM (D49). WinUAE 6.1.1 (2026-12-09) runs natively on
  Linux, with a GDB remote stub, a TCP serial port and 68030 MMU fixes.
  Probes through its stub showed address errors, FPU exceptions,
  `fsave`/`frestore` frames, illegal instructions, PMMU faults and, with
  Fat Gary, bus errors for accesses to nothing
  (`docs/porting/04-emulators.md`). Hatari's developers are about to
  rebase its CPU emulation onto this WinUAE release, and the current
  Hatari CPU core has known defects compared with it.
- **Decision:**
  - Stock WinUAE is the only emulator evaluated in M7. Its GDB stub with
    `gdb-multiarch` is the remote debugger.
  - Hatari is not evaluated until its CPU core has been rebased. The
    Atari TT030 is deferred with it, since it has no other usable
    emulator (ARAnyM is not evaluated).
  - The WinUAE forks and FS-UAE are not evaluated: their reason was a
    native Linux build, which stock WinUAE now has.
- **Consequences:** the M7 board choice is between Amiga models under
  WinUAE (the A3000, or an A600/A1200 with a full 68030). The Atari
  documentation in `docs/hardware/` is kept for later. Results are
  recorded in `docs/porting/04-emulators.md`.

## D62: WinUAE CPU tests in `make check`

- **Context:** QEMU does not emulate the 68030 behaviour behind the bus
  and address error, FPU exception and FPU state code (D25). WinUAE 6.1.1
  does (D61), runs headless with SDL's dummy drivers, and has a built-in
  AROS ROM, so it needs no Kickstart file. Its GDB stub can load and run a
  freestanding test.
- **Decision:**
  - `make check` gets single-purpose WinUAE tests (`uae-*`, in
    `docs/porting/smoke/uae/`), before the M7 platform choice. Each test
    runs in its own headless WinUAE: GDB loads it, starts it with SR
    `$2700`, waits for it at `done` and prints its result string; WinUAE
    is then stopped with `SIGINT`, since GDB cannot stop it.
  - The tests check the CPU against the manuals: address errors, Fat
    Gary bus errors (A3000), PMMU faults, FPU exceptions,
    `fsave`/`frestore` frames and `rte` format errors. They do not run
    kernel code; the handlers stay tested on QEMU with hand-built frames
    until M11.
  - The configurations are an A1200 and an A3000 with a 68030, its PMMU,
    a 68881 and `kickstart_rom_file=:AROS`. `fpu_softfloat=true` is
    needed: without it WinUAE takes no FPU exceptions.
  - Without `winuae`, `gdb-multiarch` or `ss` the tests are skipped, not
    failed. The GDB port is 23456, or `UAE_GDB_PORT`.
- **Consequences:** where WinUAE differs from the manual the test checks
  only what the kernel relies on and says so: WinUAE's 68030 address error
  SSW has no rerun bits (RC, RB), and its null FSAVE frame keeps the size
  `$18`, which the 68881 manual leaves undefined. The D49 rule that no
  emulator but QEMU is integrated before the choice no longer holds for
  these tests.
- **Amended (M9):** the test configurations write Paula's serial port to
  a file (`unix.serial_port=<file>`, which `od-unix/serial.cpp` opens and
  appends to), and `uae-serial` checks that file instead of a GDB result
  string. This is the console capture for the headless kernel boot. WinUAE
  writes serial output only on a scan line, so a test waits a few lines
  after the last byte before stopping at `done`.
- **Superseded in part by D71:** the tests are now built as the
  Kickstart ROM and end WinUAE themselves; GDB no longer drives them.

## D63: WinUAE and the A3000 are the bring-up platform

- **Context:** the M7 evaluation (D61, `docs/porting/04-emulators.md`)
  shows that WinUAE 6.1.1 runs headless on Linux, has a working GDB stub
  and emulates the 68030 behaviour QEMU lacks (D25). Fat Gary's bus
  timeout gives bus errors only on the A3000 chip set. The A3000 SDMAC
  with the WD33C93 and the A600/A1200 Gayle IDE are both emulated. Only
  the A3000 has a full 68030 (with PMMU) on the motherboard.
- **Decision:**
  - The bring-up platform is stock WinUAE; the first board is the A3000
    (`sys/m68k/a3000/`): Fat Gary, Ramsey, the SDMAC and WD33C93 SCSI
    controller and the RF5C01/RP5C01 clock. Its disk driver is SCSI.
  - An A1200 with a full 68030 and Gayle IDE is a second board, later.
    It needs an accelerator board on real hardware, and gives no bus
    errors for accesses to nothing.
  - The Atari TT030 stays deferred with Hatari (D61).
- **Consequences:** M9-M17 are retargeted to the A3000 under WinUAE, and
  the A1200 gets its own later tasks (in M18, D64). Probing for absent hardware may
  rely on bus errors on the A3000 only. D7, D25 and D49 are superseded in
  part.

## D64: Split the future milestone; later boards in M18

- **Context:** with the A3000 chosen (D63), the Atari TT030 alternatives
  written into M9-M11 and the Amiga chipset tasks in M17 do not apply to
  the first board, but are kept for later. The Atari text is not dropped.
- **Decision:**
  - M17, "Future", is split into M17, "Future application features"
    (the native compiler, D55, and `/opt` packaging), and M18, "Future
    hardware support features".
  - M18 holds the Amiga chipset interface tasks (D56, with `basic` as its
    consumer), the A1200 with Gayle IDE as the second board (D63), and
    the Atari TT030 tasks moved out of M9-M11, behind a Hatari
    re-evaluation (D61). Each Atari task names the M9-M11 task it
    mirrors.
  - M9-M11 name the A3000 under WinUAE, and state board-neutral
    requirements where another board would differ: board code stays in
    `sys/m68k/<board>/` behind kconfig; loader entry, interrupt dispatch,
    clock chip and cache-inhibit set-up are per-board; device probing
    must not need bus errors; partition parsers are chosen per board;
    disk DMA allows bounce buffers for memory the controller cannot
    reach; the SCSI layer is kept apart from the controller driver.
- **Consequences:** a later board adds code under `sys/m68k/<board>/`
  rather than changing the A3000 work. "M17" in D53-D56 means the old
  milestone; the compiler tasks of D55 stay in M17 and the chipset tasks
  of D56 are now in M18.

## D65: No new A3000 manuals or agent skills for M9-M11

- **Context:** M7 ends with two open tasks: complete the chosen board's
  documentation and evaluate the existing m68k agent skills.
- **Decision:**
  - The A3000 needs no new manuals for M9-M11. The HRM, the Fat Gary,
    Ramsey and WD33C93 manuals and the NetBSD sources mapped in
    `docs/hardware/netbsd-references.md` (D60) cover the memory map,
    interrupt routing, the SDMAC, the RP5C01 clock and AutoConfig.
    Super Buster is documented when a Zorro III card is targeted (M16,
    M18). The AmigaOS hunk format is a toolchain question for the M9
    loader task, not a hardware one.
  - The existing m68k Atari and Amiga agent skills were reviewed and
    found lacking for this port; none are added.
- **Consequences:** M7 is complete; the next milestone is M8.

## D66: Several processes in memory with the PMMU; keep a no-MMU build

- **Context:** assessment section 6 left open how to keep more than one
  user process in core: process slots without an MMU (6a) or the 68030
  PMMU (6b). The M8 evaluation is in `docs/porting/05-memory-model.md`,
  "Several processes in memory". M7 chose the A3000 (D63), which has a
  full 68030 with its PMMU.
- **Decision:**
  - Process slots without an MMU are discarded. Lack of protection would
    be acceptable, but relocatable a.out files, a new exec loader and a
    `fork` unlike 2.11BSD's cost too much for what they give, and M12
    would replace them.
  - The PMMU model is implemented: each process gets its own memory and
    translation tables mapping it at the same user address, `fork`
    copies the image and whole-process swapping stays at first. It is
    the first step of M12, not a separate model.
  - The current model stays as the no-MMU build. It is the configuration
    for QEMU `virt` and `make check`, and a supported build for physical
    hardware without a usable MMU (68EC030 boards and accelerators) or
    where the PMMU is not wanted.
- **Consequences:** supersedes D5's "no MMU use" for PMMU boards; D5's
  model lives on as the no-MMU build. The configuration-time selection
  (M8) chooses between the two. How the kernel reaches user memory and
  how the kernel itself is mapped are left to the M8 decision task.
  `elf2aout` keeps dropping relocations.

## D67: Separate supervisor and user address spaces in the PMMU model

- **Context:** the PMMU model (D66) needs the kernel to reach user memory.
  The 68030 can run the kernel on its own root (`TC.SRE` set: SRP for
  supervisor accesses, CRP for user accesses), as NetBSD does, or share
  one root with the process (`SRE` clear), with the kernel mapped
  supervisor-only into every process's tables. See
  `docs/porting/05-memory-model.md`, "The kernel's own address space".
- **Decision:** separate roots. `TC.SRE` is set; the kernel uses SRP and
  each process CRP, loaded at a switch with a user ATC flush. The kernel
  reaches user memory only with `moves` (SFC/DFC set to user data) with
  fault recovery, in `copyin`/`copyout`, `fu*`/`su*` and the other user
  access routines of the interface.
- **Consequences:** every direct kernel dereference of a user address
  listed in the M8 inventory has to go through the user access routines
  before the PMMU model runs; the no-MMU build implements them as today.
  The user window can stay at `0x80000` in both builds. How the
  supervisor space itself is mapped (tables or TT0/TT1, and the kernel
  link address) is left to the M8 decide task.
- **Amended by D101:** on the A3000 the user window stays at the board's
  address, `0x07080000`, in both builds (D78), not at `0x80000`.

## D68: One codebase, memory model chosen at configuration time

- **Context:** D66 keeps the no-MMU model and adds a PMMU model; D67
  gives the PMMU model separate supervisor and user roots. M8 asks
  whether one codebase can build both, selected at configuration time,
  and how the PMMU kernel itself is mapped. NetBSD/amiga's start-up was
  read in the `docs/NetBSD` submodule (`netbsd-10`); see
  `docs/porting/05-memory-model.md`, "The kernel's own address space".
- **Decision:**
  - **Selection.** One kconfig option per model: `MMU_NONE` or
    `PMMU_68030` (a later `PMMU_68040` fits the same scheme). An option
    without a value both defines `-D<name>` and satisfies `optional
    <name>` in `files.kconf`, so model files are selected there.
    `machparam.h` stops the build unless exactly one is set. Each board
    and model pair is its own configuration directory, since kconfig
    writes the Makefile there; until the A3000 exists a build-only
    `sys/m68k/virt-pmmu/` holds the PMMU stub.
  - **Kernel mapping.** As NetBSD/amiga: the PMMU kernel stays linked
    at 0 and is mapped by the supervisor tables onto the RAM the loader
    chose (the fastest on the machine), cached. Start-up runs
    position-independent until translation is on. Chip RAM and devices
    are mapped through the tables, cache-inhibited. TT0 and TT1 are not
    used: one cache setting per 16 MB block cannot cover both the kernel
    and the Amiga's chip and device block.
  - **Userland.** The same a.out binaries run under both models, linked
    at `USER_DATA_START` (`0x80000`).
  - **Cost.** The interface is macros or inline functions over today's
    code in the no-MMU build. Its kernel size is compared before and
    after; the only growth expected is from the direct user
    dereferences that now go through the access routines.
  - **Testing.** The no-MMU build keeps running in `make check` on QEMU.
    The PMMU build is build-only there until M12, which runs it on
    WinUAE.
  - **68040.** The interface stays MMU-neutral; each MMU type has its
    own `pmap` file.
- **Consequences:** the M8 implementation tasks are adjusted to this.
  The no-MMU build of a board links the kernel where that board has RAM
  for it; the PMMU build links at 0 on every board. The kernel's direct
  user dereferences go through the user access routines (D67) in both
  builds.
- **Amended by D69:** build directories are per board, CPU and model;
  kconfig derives `-mcpu` from `cpu` and selects files by CPU.
- **Amended (M8, model header):** the model is chosen in a
  machine-independent `sys/include/vmmodel.h`, not in `machparam.h`. It
  declares the address-space operations and is the one place with a
  model conditional: it includes the model's header (`sys/m68k/vm_nommu.h`
  with today's code as macros and inline functions, later
  `sys/m68k/pmap.h` for the PMMU) and stops the build unless exactly one
  model is set. The model headers, `machparam.h` and the kernel `.c`
  files test no model; model `.c` files are selected in `files.kconf`.
  The operations use the historical BSD `vm_` prefix (a thinner layer
  than 4.4BSD's `vm_map` machinery): `vm_exec`, `vm_resize`, `vm_fork`,
  `vm_vforkreturn`, `vm_init1`; `swapin`/`swapout` and 4.4BSD's
  `vslock`/`vsunlock` keep their names. The PMMU code under them uses
  `pmap_`. The header's body is under `#ifdef KERNEL`.
  Deferred to M12: `sched`'s rule of one user process in core becomes
  the no-MMU model's `VM_ONECORE`; the PMMU model may use it only until
  M12 lifts it, never as its long-term mode. `/dev/mem` gets a separate
  implementation per model, chosen at build time. BASIC's `INP`/`OUT`
  through `/dev/mem` and its smoke test may be broken or disabled if
  they block that work.
- **Superseded in part by D70:** the PMMU kernel is not linked at 0 and
  mapped by tables; TT0 maps the fast RAM block holding it, and the
  kernel is linked at its physical address there.
- **Amended by D101:** `/dev/mem` in the PMMU model gives identity
  access within the TT blocks, without temporary mappings.

## D69: Several CPU and memory model builds per board

- **Context:** a board must be buildable for more than one CPU and
  memory model, for example an A1200 no-MMU and 68030 build, or an A3000
  68030 and 68040 build. One kernel binary for several CPUs is not
  required; each is a build-time choice. D68 gave one configuration
  directory per board and model, but `Makefile.kconf` passes a fixed
  `-mcpu=68030` (the `cpu` line only adds `-DM68030`), `files.kconf`
  cannot select files by CPU, and CPU-specific code is not only the MMU
  (caches: `CACR` against `cinv`/`cpush`; exception frames such as the
  68040's format 7; FPU state).
- **Decision:** amends D68:
  - A board has one source directory, `sys/m68k/<board>/` (board
    sources, linker scripts), and one build directory per CPU and model,
    `sys/m68k/<board>-<variant>/` with its `Config`, for example
    `a3000-030`, `a3000-040`, `a1200-nommu`. The `ldscript` line already
    names scripts relative to `sys/m68k`.
  - kconfig derives the compiler's `-mcpu` from the `cpu` line; the
    fixed flag in `Makefile.kconf` goes.
  - kconfig's `optional` also matches `cpu` names, so CPU-specific files
    are selected in `files.kconf` as model files are.
  - `machparam.h` stops the build on an invalid pair: the 68030 takes
    `MMU_NONE` or `PMMU_68030`, the 68EC030 only `MMU_NONE`, the 68040
    `MMU_NONE` or `PMMU_68040`. The 68LC040 and 68EC040 have no FPU and
    stay excluded (D12).
  - The 68040's FPU lacks some 68881 instructions (`fsin` and others).
    Integrating Motorola's FPSP, so that one userland runs on both CPUs,
    is wanted but deferred; it and the 68040 builds are M18 tasks.
- **Consequences:** the M8 selection task includes the kconfig changes.
  The A3000 (M9) and A1200 (M18) tasks name board and build directories.
  The QEMU `virt` directory keeps its name until a second build of it
  exists; `virt-pmmu` follows the new scheme.
- **Amended by D72:** with `virt-pmmu` as the second build, the virt
  sources are in `sys/m68k/virt/` and its build directories are
  `virt-nommu` and `virt-pmmu`.
- **Amended:** the pair check is in `sys/include/vmmodel.h`, not
  `machparam.h` (see the M8 amendment of D68).
- **Amended (M8, selection):** kconfig does not derive `-mcpu` itself:
  it writes the `cpu` line into the generated Makefile as `CPU`, and
  `sys/m68k/Makefile.kconf` maps it (`MCPU_M68030 = 68030`,
  `MCPU_M68EC030 = 68030`, as GCC has no `-mcpu=68ec030`;
  `MCPU_M68040 = 68040`), stopping on an unknown CPU or more than one.
  This keeps kconfig free of m68k knowledge. `vmmodel.h` also checks
  that exactly one CPU is set, and rejects `PMMU_68040` until M18.

## D70: The 68030 PMMU model: kernel through TT0, 4 KB pages, copying fork

- **Context:** the last M8 task plans M12, the 68030 PMMU model (D66,
  D67, D68). The targets are slow and small: a 16-25 MHz 68030 (A3000,
  A1200 accelerators) with 2 MB of chip RAM and typically 4-16 MB of
  fast RAM, a 512 KB kernel region and `NPROC` 25. The 68030 has a
  22-entry ATC shared by supervisor and user translations, and logical
  256-byte caches that must be flushed when the mapping changes
  (`MC68030UM.txt` around line 25849). User programs are small (`sh` 36
  KB text and data, `ls` 25 KB, `cat` 13 KB) and `OMAGIC` (`elf2aout`),
  so text cannot be shared yet. The Bourne `sh` makes every command with
  `fork` (`src/cmd/sh/xec.c:525`); `csh`, `popen` and `system` use
  `vfork`.
- **Decision:**
  - **Kernel translation: TT0.** TT0 maps the 16 MB-aligned fast RAM
    block that holds the kernel, supervisor accesses only, cacheable.
    The kernel is linked at its physical address there (as the no-MMU
    build of the board already is), takes no ATC entries and no table
    walks, and reaches every page of that block directly to zero or
    copy it. `moves` with a user function code does not match TT0 and is
    translated through CRP. The supervisor tables (SRP) map only the
    rest: chip RAM, the custom chips, the CIAs and Zorro space
    cache-inhibited, and the u area. TT1 is free (a second fast RAM
    block if one is needed). The fast RAM block's address is a build-time
    option of the board configuration for now; a kernel that configures
    itself from the loader's memory map is an M18 task.
  - **Pages and tables: 4 KB pages, three levels**, short format, TC
    widths 8/6/6/12 with the CRP limit trimming the root. A process with
    the 256 KB window needs a 16-byte root, one 256-byte level B and one
    256-byte level C table, about 0.5 KB, against about 9 KB with
    NetBSD's 8 KB two-level layout (8/11/13): 13 KB against 225 KB for
    25 processes. The third level costs one more memory read per ATC
    miss; with the kernel in TT0 all 22 ATC entries (88 KB) serve the
    user. The page size is a build-time constant so 8 KB pages
    (7/6/6/13) can be measured in M15.
  - **fork copies** the image (about 48 KB for `sh`, a few ms), which is
    no more work than today's fork through swap. Copy-on-write is a
    later stage.
  - **u area: one page per process**, mapped at the fixed `u` address by
    the supervisor tables at each switch (one descriptor and one
    `pflush`), replacing the `u`/`u0` copy.
  - **Context switch:** load CRP, flush the user ATC entries, invalidate
    the caches, map the u area.
  - **Physical pages:** free lists threaded through the free pages (no
    per-page metadata), fast RAM before chip RAM, which is slower and
    shared with the custom chips' DMA.
  - **Swapping:** whole-process swapping stays, through each process's
    page list.
  - **Later stages, optional, measured in M15 first:** shared read-only
    text (`NMAGIC` with page-aligned text, a text table as 2.11BSD's
    `vm_text.c`), copy-on-write fork (a byte of reference count per
    page), and demand paging (swap blocks in the free bits of invalid
    descriptors; small gain while programs are far below RAM size).
- **Consequences:** supersedes D68's "TT0 and TT1 are not used" and its
  kernel link address at 0 for the PMMU build. The M12 tasks follow this
  entry. M18 gets a task for a kernel that takes the memory map from the
  loader.
- **Amended by D101:** TT1 is used, supervisor-only, for the A3000's low
  16 MB, so the supervisor tables map only the u area. The PMMU user
  window is 8 MB, the pool is fast RAM only until M13.

## D71: WinUAE tests run as the Kickstart ROM

- **Context:** the `uae-*` tests (D62) are loaded and started by GDB through
  WinUAE's GDB stub, and WinUAE is stopped with `SIGINT`, since GDB cannot
  stop it. Each test takes seconds and needs `gdb-multiarch`, `ss` and a
  free TCP port. M9 asked whether a custom boot ROM holding one test works
  instead. Tests in WinUAE are never meant to run on real hardware: that
  feedback loop is far too long, and real hardware only sees the kernel
  once it is debugged in WinUAE.
- **Evaluation (WinUAE `91fade1`):**
  - `kickstart_rom_file` takes a raw 512 KB image, mapped at `0xF80000`
    and over 0 at reset (CIA-A `OVL`). The first two longs are the reset
    SSP and PC. WinUAE checks the checksum only when the image contains
    `exec.library` (`read_kickstart` in `memory.cpp`), so none is needed.
    WinUAE also loads an ELF or hunk file as the ROM; a raw image is used
    so as not to depend on its loader.
  - Until the ROM clears `OVL`, writes to chip RAM at 0 are lost.
  - With `boot_rom_uae=full` the UAE boot ROM is present without
    AmigaOS, and a `jsr` to its base plus `0xFF60` with 13 on the stack
    calls uaelib `ExitEmu` (`uaelib.cpp`), which quits WinUAE with exit
    status 0. The base is `0xF00000`, or `0xEF0000` when the machine has
    the A3000 SCSI DMA (`check_boot_rom` in `expansion.cpp`). With `min`
    the A3000 gets no boot ROM.
- **Decision:**
  - Each `uae-*` test is linked as a 512 KB ROM image (`uae/uae.ld`:
    code at `0xF80000`, `.data` copied to chip RAM). `uae/crt.S` holds the
    reset vectors, takes the machine (interrupts and DMA off, `OVL` off,
    PMMU and caches off), sends `result` to Paula's serial port at 9600
    baud and calls `ExitEmu`. The harness passes the boot ROM base as
    `RTAREA`.
  - The result is the first line of the serial file
    (`unix.serial_port=<file>`). The harness keeps a 30 s limit
    (`SIGINT`, then `SIGKILL`) for a test that hangs.
  - GDB leaves `make check`: the tests need only `winuae`. `UAE_DEBUG=1`
    builds the test to spin at its first instruction and runs WinUAE with
    its GDB stub on `UAE_GDB_PORT` and no time limit.
  - The headless kernel boot (M9) uses the same mechanism: a ROM stub
    copies the kernel to RAM and jumps to it, and the kernel's halt calls
    `ExitEmu` in test builds. The AmigaOS loader stays a separate task.
- **Consequences:** the seven tests take about 3 s together instead of
  seconds each. The tests and the kernel's test exit depend on WinUAE's
  uaelib and are emulator-only, which is intended. The ROM image is also a
  route to short board tests (CPU state, drivers) with no loader.

## D72: Board interface and the virt source directory

- **Context:** the A3000 (M9) is the second board. The QEMU `virt` code
  sat in common files: the bootinfo walk, the PIC masking, the halt and
  reset and `udelay` in `machdep.c`, the Goldfish PIC dispatch in
  `trap.c`, and the Goldfish RTC clock, tty and virtio disk next to them
  in `sys/m68k/`. `sys/m68k/virt/` was a build directory, and D69 asked
  for a source directory per board with build directories beside it.
- **Decision:**
  - `sys/m68k/board.h` is the interface the common code calls:
    `board_startup()` (mask the interrupt sources, size the memory into
    `physmem`, early console), `board_identify()` (the CPU and memory
    line in `kconfig()`), `board_intr(tf, level)` (levels 1 to 7, entered
    with interrupts masked) and `board_halt()`/`board_reset()`. The clock
    entry points (`clkstart`, `clockintr`, `udelay`, `sc_msec`,
    `inittodr`) are the board's too and keep their kernel declarations.
  - `trap.c` keeps the autovector range check and the interrupt count,
    then calls `board_intr()`. Vectored interrupts (64 and up) stay
    stray until a board needs them.
  - `sys/m68k/virt/` becomes the source directory: `board.c` (the code
    moved out of `machdep.c` and `trap.c`), `clock.c`, `gftty.*`,
    `vd.*`, `virt.h`, `virtio.h`, `kernel.ld` and a `files.kconf`.
    Headers are included as `<machine/virt/virt.h>`.
  - kconfig reads `../<board>/files.kconf` after `../files.kconf`, with
    the `board` line in lower case as the directory name (it read
    `files.<BOARD>` in the build directory before). The board name is
    `VIRT` (`-DVIRT`), no longer `QEMU_VIRT`.
  - The build directories are `virt-nommu` (the old `virt`, booted by
    `make check` and the top-level build) and `virt-pmmu`.
  - `board_reset()` waits for the reset. Before, `boot()` went on to the
    halt, and QEMU handles a shutdown request before a reset request
    (`main_loop_should_exit`), so `reboot` stopped QEMU instead of
    restarting it.
- **Consequences:** a board is a directory with its `files.kconf`,
  `board.c` and drivers. `disklabel.c` (MBR) and `md.c` stay common. The
  no-MMU kernel grows by about 130 bytes of text (the call through
  `board_intr` and the reset loop). The smoke tests that link `machdep.c`
  also link `virt/board.c`; `ktest.c` gives a weak `clockintr()` for
  those that do not link the clock.

## D73: Per-board memory map and preprocessed kernel linker scripts

- **Context:** the A3000 has chip RAM at 0 and its motherboard fast RAM
  at the top of the 32-bit space, filling down from `0x07FFFFFF`. The
  user chose to run the kernel and the no-MMU user window in fast RAM.
  The map (D16) was fixed at 0 in `machparam.h` and again, as literal
  numbers, in `sys/m68k/virt/kernel.ld` and `startup.S`.
- **Decision:**
  - `machparam.h` picks `KERNEL_DATA_START` per board: `0x07000000` for
    `A3000` (16 MB of fast RAM, WinUAE `mbresmem_size=16`), 0 for `VIRT`
    and for userland (`!KERNEL`). Another board is an `#error`; a Config
    may set it with `options "KERNEL_DATA_START=..."`. The rest of the
    map (`USER_DATA_*`, `KERNEL_DATA_END`) stays relative to it.
  - The kernel linker script goes through cpp: `Makefile.kconf` builds
    `kernel.lds` from the Config's `ldscript` with `cpp -P -undef
    -nostdinc -I. ${PARAM}` (`-undef` keeps `m68k` in `OUTPUT_ARCH`),
    with dependencies in `.deps`. `kernel.ld` includes `machparam.h`
    and defines `u_end`, `u`, `u0`, `user_data_start` and
    `user_data_end` from it; `startup.S` uses those symbols. ld symbols
    are lower case so cpp leaves them alone. Without `KERNEL`, the part
    of `machparam.h` the scripts see must stay preprocessor lines.
  - `physmem` is a size counted from `KERNEL_DATA_START`; `md.c` puts the
    swap memory disk from `USER_DATA_END` to `KERNEL_DATA_START +
    physmem`.
  - Userland stays linked for virt (`src/elf32-m68k.ld` at `0x80000`).
    Building it per board is deferred until the A3000 first runs
    userland in M9.
- **Consequences:** the virt kernels are unchanged (the same addresses in
  `unix.nm`). A3000 userland must be relinked for its window before it
  runs. `run.sh` preprocesses `virt/kernel.ld` the same way for the
  smoke tests that link the kernel files themselves.
- **Amended by D78:** userland is built per board: `src/elf32-m68k.ld`
  goes through cpp like the kernel scripts, and the A3000 userland is
  built in a board tree.

## D74: The A3000 board skeleton

- **Context:** the M9 board-directory task. The A3000 kernel must build
  before the loader, the clock and a root filesystem exist, and the user
  asked for polled serial output from the start for early debugging.
- **Decision:**
  - `sys/m68k/a3000/` holds `a3000.h` (Paula's interrupt, DMA and serial
    registers, the CIAs, the top of fast RAM), `board.c`, `clock.c`,
    `ser.c`/`ser.h`, `kernel.ld` and `files.kconf`. The build
    directories are `a3000-nommu` (`MMU_NONE`, the bring-up target) and
    `a3000-030` (`PMMU_68030`, build only). Neither sets `FPU_NO_FSAVE`:
    the A3000's 68881/68882 has `fsave`/`frestore`.
  - `board_startup()` turns off every Paula interrupt source and DMA
    channel, disables and clears the CIA interrupts, clears `INTREQ` and
    sets the master enable. `physmem` is the fast RAM from
    `KERNEL_DATA_START` to `0x08000000` until the loader passes it.
  - `board_intr()` takes the enabled and requested sources of the level
    from `INTREQR & INTENAR`; a source without a handler is reported,
    disabled and cleared. Only the serial receive interrupt (level 5,
    RBF) has a handler. The CIA `ICR` reads for levels 2 and 6 come with
    their first handlers.
  - The console is Paula's serial port, `ser0` at the serial tty major
    (`UART_MAJOR`, devsw slot 6, shared with `gftty`), 9600 baud 8N1.
    Output is polled, so it works before interrupts and in a panic;
    input is polled through `cngetc()` and comes from the RBF interrupt
    once the tty is open.
  - The clock is a stub (no tick, the time of day from the root file
    system) and `udelay()` a busy loop sized for a 25 MHz 68030, until
    the clock task's CIA timer.
  - `board_reset()` restarts through the ROM as exec's `ColdReboot()`
    does: `reset` and `jmp (2)` in one aligned longword. `board_halt()`
    stops the CPU.
  - Root is a placeholder on `md0`, which is also the swap device, until
    the RAM-disk root task.
- **Consequences:** the `kernel-a3000` and `kernel-a3000-pmmu` smoke
  tests build both configurations; `kernel-a3000` checks the entry point
  at `0x07000400` and that `ser.c` is linked in. Nothing runs them yet.
  The A3000 headers are installed under `/include/machine/a3000` with
  the virt ones.
- **Amended by D75:** the entry point moved to `0x07000404` for loadbsd's
  version word, and `physmem` comes from loadbsd.
- **Amended by D79:** the tty's output uses the transmit interrupt and its
  speed is set from the tty; only the console stays polled.

## D75: The A3000 kernel is started by NetBSD's loadbsd from a template disk

- **Context:** the M9 kernel-loader task. The A3000 boots from ROM into
  AmigaOS, so the kernel needs a loader run from there. The user provides
  `docs/disks/loadbsd_template.hdf` (local, gitignored): a 12 MB RDB
  disk image with one bootable FFS partition holding AmigaOS and NetBSD's
  `loadbsd` 3.3 (`sys/arch/amiga/stand/loadbsd/loadbsd.c` 1.38,
  `startit.s`; BSD licence), whose `S:Startup-Sequence` runs
  `C:LoadBSD sys:kernel.img`.
- **Decision:**
  - The loader is that `loadbsd`, unchanged and not built here: no hunk
    executable has to be made with our toolchain. No NetBSD code is
    copied into the tree; the kernel only follows loadbsd's interface.
  - loadbsd loads an ELF's segments at their `p_vaddr` plus the start of
    the fast RAM segment it picks, then copies the image there and jumps
    to the entry. A3000 builds (`-DA3000` in `PARAM`) therefore also
    write `kernel.img`: `unix.elf` without symbols, moved down by the
    address of `vectors` (`KERNEL_DATA_START`) so its segments start at
    vaddr 0 and the entry is `0x404`. The rule is in `Makefile.kconf`,
    after the link.
  - `startup.S` (A3000 only) puts loadbsd's kernel interface version
    before `_start`: the words 0 and 3 (version 3, the fast RAM load).
    `_start` moves to `0x07000404`.
  - The kernel stays linked for `0x07000000` and is not relocatable.
    `startup.S` compares `_start`'s run address (PC-relative) with its
    link address and stops the CPU if they differ, before any absolute
    reference. loadbsd takes the largest fast segment, so the machine's
    only fast RAM must be the A3000 motherboard bank below `0x08000000`
    (WinUAE `a3000mem_size`; `mbresmem_size` is the bank above it).
  - `startup.S` saves the registers loadbsd passes, `d0`-`d7` then
    `a0`-`a7`, in `bootregs` (`.data`, so that clearing BSS keeps them):
    `d0` the fast segment's size, `a0` its start, `d1` the chip RAM size,
    `d3` the Amiga flags, `d4` the E clock frequency, `d5` the CPU and
    machine id, `d7` `boothowto`, `a4` the end of symbols. A3000
    `board_startup()` takes `physmem` from `d0`. The AutoConfig devices
    and the memory list loadbsd stores after `_end` are not read yet.
  - `tools/mkbootdisk.sh kernel.img out.hdf [template]` copies the
    template (default `docs/disks/loadbsd_template.hdf`) to `out.hdf` and
    writes the kernel to its root as `kernel.img` with amitools'
    `xdftool`. It never writes the template.
- **Consequences:** the `boot-a3000` smoke test builds `a3000-nommu`,
  makes the boot disk and boots it on WinUAE as an A3000 with the A3000
  Kickstart 3.1 (`docs/roms`, local) and 16 MB at `0x07000000`
  (`uae/a3000-boot.uae`). AmigaOS runs loadbsd, and the kernel prints on
  Paula serial up to the root filesystem panic in about 10 s. It is
  skipped without `winuae`, `xdftool`, the ROM or the template. Other
  Amiga boards use the same loader; their kernels need the same version
  word and a link address at the start of the fast RAM loadbsd picks.

## D76: CPU state at entry and bus error probing on the A3000

- **Context:** the M9 CPU-state task. The kernel must not depend on the
  loader for the PMMU state, and devices are to be found by probing,
  which needs a bus error for an access to nothing and a kernel that
  survives it. Until now a kernel bus error panicked.
- **Decision:**
  - `startup.S` stays one file for every CPU and memory model. On the
    A3000 (`#ifdef A3000`; QEMU has no `pmove`) it clears `TT0` and
    `TT1`, and `TC` when the CPU is the full 68030 (`M68030`): the
    68EC030 has no `TC`, and its `TT0`/`TT1` are its ACUs. A PMMU kernel
    turns translation on later; its early set-up before C (D68: linked at
    0, mapped onto the loader's RAM) goes in a model file chosen in
    `files.kconf`, not in a second `startup.S`. Interrupts, `VBR` and the
    caches were already set (D34).
  - A3000 `board_startup()` sets bit 7 of Fat Gary's `0xDE0001` (TOENB),
    so a bus timeout is a bus error. The backlog named `0xDE0000`, which
    is the timeout itself (WinUAE `gayle.cpp` `mbres_write`, and the
    `uae-buserr` test).
  - `badaddr(addr, size)` in `locore.S` reads 1, 2 or 4 bytes and returns
    1 on a bus error. It sets `nofault` to its recovery point; `trap()`
    resumes a kernel bus error there when `nofault` is set, after cutting
    the frame to format 0 with `trimframe()` so that the access is not
    retried. Written for this tree after the idea of hp300's `badaddr`
    and `nofault`; no code is copied. Probing stays per board: boards
    without bus errors for an access to nothing (virt, the A1200, D61) do
    not use it.
- **Consequences:** the A3000 kernel prints `gary: bus error on timeout`
  when `badaddr()` finds nothing at `0xD00000` and chip RAM at 0, which
  `boot-a3000` checks; without the Gary write it prints `no bus error`.

## D77: The A3000 clock on the CIA-B timers

- **Context:** the M9 clock task. The A3000 kernel had a stub clock and a
  `udelay()` that guessed a loop count for a 25 MHz 68030.
- **Decision:**
  - The tick is CIA-B timer A in continuous mode at `HZ` (200), through
    Paula's `EXTER` at level 6, as NetBSD's `amiga/dev/clock.c` does
    (no code copied). The period is the E clock over `HZ`, rounded to
    the nearest count (3547 on PAL). The E clock frequency is loadbsd's
    `d4` (D75), or PAL (709379 Hz) when that is missing or not near PAL
    or NTSC.
  - `board_intr()` reads the CIA-B `ICR` once per level 6 interrupt,
    since the read clears every flag, then clears `EXTER` in `INTREQ`.
    Timer A is the only CIA-B source enabled; the flags of disabled
    sources that the read also returns are ignored.
  - `udelay()` runs CIA-B timer B in one-shot mode and polls its `START`
    bit, not the `ICR`, so that it cannot take the clock's flag. Steps
    of at most 4 ms keep `usec * eclock` within 32 bits; each count is
    rounded up, so the delay is never short.
  - CIA-A stays free for the keyboard, the parallel port and the TOD
    counter (AmigaOS uses both CIAs' timers, but the kernel owns the
    machine after loadbsd).
- **Consequences:** checked by hand on WinUAE against CIA-A's TOD: 201
  ticks and a 1 s `udelay()` per 50 TOD counts (1 s). `boot-a3000`
  checks the `clock:` line, which shows loadbsd's E clock. The kernel
  still panics too soon after `spl0()` for a tick to be seen, so a
  lasting tick test (`sleep` or `msec` at a shell) comes with the M9
  root filesystem task.
- **Amended by D78:** `boot-a3000` reaches a shell and times a `sleep 5`
  against host time.

## D78: Per-board userland trees and a root image embedded in the kernel

- **Context:** the M9 root filesystem task. No-MMU programs are linked at
  the fixed user window, `0x80000` on virt and `0x07080000` on the A3000
  (D73), and `ps` and `w` also compile `USER_DATA_END` in, so virt
  binaries cannot run on the A3000. The A3000 has no disk driver until
  M10, and loadbsd cannot pass a second file such as an initrd.
- **Decision:**
  - **Userland per board (option A).** `src/elf32-m68k.ld` goes through
    cpp with `machparam.h` to `elf32-m68k.lds`, like the kernel scripts.
    `target.mk` reads an optional `board.mk` at `TOPSRC` and passes
    `BOARD_DEFS` (`-DA3000` for `BOARD = a3000`, nothing for virt) to
    the compiler and to that cpp step. The top tree stays the virt
    build.
  - `tools/boardtree.sh board dir` makes a board tree: the root
    filesystem directories and `src/` copied from the source tree's
    tracked and untracked files with rsync (which keeps times, so a
    rebuild is incremental), links back for `include`, `sys`, `tools`,
    `target.mk` and `cross.mk`, a `board.mk`, the files in
    `sys/m68k/<board>/root/` over it (the A3000 `etc/fstab` names
    `/dev/md1`), and `rootfs.manifest` without the paths in
    `sys/m68k/<board>/rootfs.exclude`. `TOPSRC` in the copied Makefiles
    is the board tree, so `make install` installs there.
  - `make a3000` builds the tree in `build/a3000` (ignored by git), its
    userland and an 8 MB `root.img` (`fsutil --new --size`, no partition
    table), then the `a3000-nommu` kernel with it. The A3000 image
    leaves out `/share/man`, `/games`, `/include` and `/share/examples`
    (no use before the M17 native compiler): fsutil gives one inode per
    16 KB, so 8 MB has 512 inodes for about 340 entries, with 3.7 MB of
    the 8 MB used.
  - **Embedded root (option `MD_ROOT`).** `Makefile.kconf` turns
    `MDROOT` (default `build/a3000/root.img`) into `mdroot.o` with
    `objcopy -I binary`, in a section `.mdroot`; `mdroot.path` records
    the path so that another image relinks. The A3000 `kernel.ld` puts
    it in a `PT_LOAD` segment of its own at `USER_DATA_END`, above the
    user window. loadbsd loads every segment at its address relative to
    the kernel's start, so the image lands in place with no copy by the
    kernel. `md.c` gains unit 1 (kconfig minor 8, `/dev/md1`), the
    image used in place, and md0 (swap) starts after it. Without
    `MD_ROOT`, `md.c` is as before. `a3000-nommu` sets `MD_ROOT` with
    `root on md1`; `a3000-030` does not.
  - loadbsd puts the `ConfigDev` list and memory list it passes after the
    loaded image. Swap on md0 now starts there and overwrites them, which
    is harmless while the kernel reads neither.
  - **Option B, deferred to M14:** relocatable a.out, relocated by exec
    at load time, so one userland runs on every board.
- **Consequences:**
  - The A3000 boots to multi-user from `md1` under WinUAE (16 MB: 512 KB
    kernel region, 256 KB user window, 8 MB root, 7.4 MB swap).
    `kernel.img` grows to 8.4 MB, which loadbsd reads from the boot disk
    and copies at each boot.
  - `boot-a3000` runs `make a3000`, uses WinUAE's TCP serial port
    (`TCP://127.0.0.1:port/wait`; `uae/serial.py` connects, logs in
    and runs `boot-a3000.cmds`), times a `sleep 5` against host time
    (the lasting tick test, D77), checks `boot-a3000.expect` and halts.
    `kernel-a3000` builds with `build/a3000/root.img` if it exists, so
    the `kernel.img` it leaves still boots, and otherwise with a
    one-block dummy image, so it needs no userland.
  - A full A3000 userland build is a second build of all of `src/`.
    `MD_ROOT` stays optional: root moves to the disk with the M10 SCSI
    driver.

## D79: Interrupt-driven Paula serial on the A3000

- **Context:** the first M10 task. `ser.c` (D74) took input from the
  receive interrupt but sent output by polling, a whole output queue at a
  time, and ran at a fixed 9600 baud. Paula has a one-byte buffer each
  way, no FIFO and no parity.
- **Decision:**
  - **Transmit interrupt (TBE, level 1).** `serstart()` sends one byte
    and sets `TS_BUSY`; `serxint()`, from `board_intr()`, clears the
    request, and if the buffer is empty clears `TS_BUSY` and starts the
    next byte, as 2.11BSD's `dz.c` and the PIC32 `uart.c` did. Both
    interrupts are enabled by the first open. A process now sleeps on the
    output queue above its high water mark and is woken by
    `ttyowake()`.
  - **The console stays polled** (`serputc()`, `sergetc()`), so that it
    works before interrupts and in a panic. `serputc()` runs at
    `spltty` so that the interrupt cannot fill the buffer between its
    wait and its write. When the console holds the buffer, `serstart()`
    sends nothing but still sets `TS_BUSY`: the console's byte raises
    TBE too, and `serxint()` sends only when `SERDATR` shows the buffer
    empty.
  - **Speed.** `serparam()` sets `SERPER` from `t_ospeed`, with the
    colour clock as five times loadbsd's E clock (D75), so PAL and NTSC
    are both right; on open and after `TIOCSETP`/`TIOCSETN`. Paula has
    one speed for both directions: `serioctl()` refuses (`EINVAL`)
    different input and output speeds and speeds outside 150 to 115200
    baud (B0, B50 and B75 need a `SERPER` above 15 bits). Always 8 data
    bits, no parity, one stop bit.
  - Receive overruns are counted (`seroverruns`) only. No modem lines
    (DTR, RTS, CD, CTS on CIA-B) or hardware flow control: WinUAE's TCP
    serial port has none.
  - `etc/MAKEDEV` (still PIC32's, D45) gains a `tty0` case (c 6 0);
    `etc/ttys` already has `tty0`, off since it is the console.
- **Consequences:**
  - `boot-a3000` sets 38400 baud with `stty`, checks that `stty 75` is
    refused, and prints a 300-line burst through the transmit interrupt
    and the output queue's sleep and wakeup. WinUAE's TCP serial port
    ignores the speed.
  - Found on the way, not bugs: this `awk` reads its standard input even
    for a program with only a `BEGIN` block, so at a terminal it waits
    for input; `sh`'s `echo -n` ends each word with a space.

## D80: Battery-backed clock on the A3000, `resettodr()` on every board
- **Context:** the second M10 task. The A3000's `inittodr()` took the root
  filesystem time. The A3000 has a Ricoh RP5C01 (RF5C01A) at `0xdc0000`:
  sixteen 4-bit registers in the low nibble of every fourth byte, BCD
  digits in bank 0 and the 12/24 hour select and leap year counter in
  bank 1. 2.11BSD's `settimeofday` had its `resettodr()` call under
  `#ifdef notyet`, and no board had one. WinUAE's RP5C01 (24 hour mode on
  the A3000) returns the host's local time and ignores writes to the time
  registers.
- **Decision:**
  - **`sys/m68k/a3000/rtc.c`**, after NetBSD's `amiga/dev/a34kbbc.c`
    (v1.23, written from it, not copied): clearing `TIMER_EN` holds the
    count; `inittodr()` reads the digits (12 hour mode decoded too),
    years before 1970 are 20xx, and falls back to the root filesystem
    time with virt's warning if the date is not valid or is earlier.
    `resettodr()` selects 24 hour mode, writes the leap year counter
    (`year % 4`) and the digits, then lets the clock run in bank 0.
  - **The chip holds UTC**, as BSD's kernel time. Option
    `RTC_OFFSET=<minutes west>` (as NetBSD's `rtc_offset`) is for a
    machine whose RP5C01 keeps local time for AmigaOS.
  - **`sys/m68k/clock_subr.c`**, shared by boards with a calendar clock
    chip: `clock_ymdhms_to_secs()` (fields checked, years 1970 to 2037)
    and `clock_secs_to_ymdhms()`.
  - **`resettodr()` is called** from `settimeofday` (the `#ifdef notyet`
    removed) and is a board entry point; virt writes RTC 2's `TIME_HIGH`
    then `TIME_LOW` (amends D27).
  - No probe: every A3000 has the chip. On a board where it may be
    missing, `badaddr()` (D76) can find it.
- **Consequences:**
  - QEMU tests `settodr` (the virt write reads back) and `clocksubr`
    (known dates, out-of-range fields refused).
  - `boot-a3000` runs WinUAE with `TZ=UTC` and checks the time read at
    boot against host time, and that `date -u` can set the year to 2030.
    The RP5C01 write is not tested: WinUAE ignores it.

## D81: The A3000 test disk is `sdcard.img` as a raw SCSI hardfile
- **Context:** the first step of the M10 SCSI task: the disk driver needs
  a WinUAE disk with RetroBSD's MBR image on the A3000's built-in
  controller (SDMAC and WD33C93, present with the A3000 preset's
  `cs_mbdmac=1`), while AmigaOS keeps booting loadbsd from its own disk.
  WinUAE adds a virtual RDB in front of a hardfile (`hardfile.cpp`,
  `hdf_hd_open()`) only when it is given a geometry (surfaces and
  sectors) and the first block is not `RDSK`; it unscrambles AdIDE or
  byte-swapped disks only when block 0 starts with their magic.
- **Decision:**
  - `sdcard.img` is used unchanged: no conversion and no `make` target.
    It is attached as
    `hardfile2=rw,DH1:<image>,0,0,0,512,-128,,scsi1_a3000`, SCSI ID 1 on
    the built-in WD33C93. Geometry 0,0,0 adds no virtual RDB, so the
    drive is the image sector for sector; boot priority -128 keeps
    AmigaOS on the `uae0` boot disk (DH0).
  - The README's WinUAE example is not changed yet; it gains the line
    when the driver uses the disk.
- **Consequences:**
  - `boot-a3000` copies `sdcard.img` (built by `make` or the `userland`
    test) and attaches it, fails if it is missing, and checks WinUAE's
    log for "Adding SCSI HD 'scsi_a3000' unit 1". Until the driver
    exists, it checks only that the boot is unaffected.
  - That the drive shows the image unshifted is confirmed only when the
    driver reads the MBR in sector 0.

## D82: SCSI layer copied from 4.4BSD-Lite2 `sys/dev/scsi`
- **Context:** the second step of the M10 SCSI task: is there SCSI code
  in 2.11BSD to bring back, and which SCSI layer to use. The
  2.11BSD tree (`docs/BSD2.11`) has none: its disk drivers (`pdpuba/`:
  `ra` for MSCP, `xp`, `rk`, `rl`, `si` for the SI 9500) talk to disk
  controllers, and on a PDP-11 a SCSI disk sits behind an MSCP adapter
  that handles SCSI in its firmware. Only `DTYPE_SCSI` in `disklabel.h`
  remains. NetBSD's `dev/scsipi` is about 200 KB of source and needs
  kernel threads, mutexes, autoconf(9), bus_dma and pools. 4.4BSD-Lite2's
  hp300 `scsi.c`/`sd.c` is tied to HP's SPC chip. 4.4BSD-Lite2's
  `sys/dev/scsi` (Torek, LBL, for the sparc) is about 40 KB with its
  disk driver and has the split M10 asks for: an `hbadriver` (polled
  `hd_icmd`, queued `hd_start`, `hd_reset`) and a `unitdriver`, with
  helpers for TEST UNIT READY, REQUEST SENSE and INQUIRY.
- **Decision:**
  - **Copying 4.4BSD-Lite2 code is allowed**, under D52's rules (notices
    kept, the source file named, the user told at each transfer; amends
    D52). Its files are copyright the Regents of the University of
    California, whose 1999 rescission removes the advertising clause, as
    NetBSD did for the same files.
  - **The SCSI layer is 4.4BSD-Lite2's `sys/dev/scsi`**, in
    `sys/m68k/scsi/`, apart from any controller driver: `scsi.h` and
    `scsivar.h` copied (`__P` and types adapted), `scsi_subr.c` copied
    with 4.4BSD's autoconf (`struct device`, `config_found`) replaced by
    a static probe of the targets. Its `sd.c` is built on 4.4BSD's disk
    framework and `readdisklabel()`, so the disk driver is rewritten as
    a 2.11BSD block and character driver that uses
    `sys/m68k/disklabel.c` (D36) for the MBR.
  - **The A3000 controller driver** (SDMAC and WD33C93) uses NetBSD's
    `amiga/dev/sbic.c`, `sbicreg.h` and `ahsc.c` as reference; parts may
    be copied under D52. It starts polled, without disconnect and
    reselect, and then moves to interrupt-driven DMA.
- **Consequences:** the definitions and probe code come from a tested
  source. The disk driver and the WD33C93 driver are this port's work.
- **Amended by D83:** the disk driver is a block driver only for now, as
  `vd` is; the character device comes with the raw disk tools.

## D83: SCSI layer shape: hba contract, probe and the `sd` driver
- **Context:** the third step of the M10 SCSI task builds D82's layer in
  `sys/m68k/scsi/` before any controller driver exists, so the interface
  a controller must offer has to be fixed now, and it is tested without
  hardware.
- **Decision:**
  - **The hba contract is 4.4BSD's, as `esp.c` implements it**, and is
    written down in `scsivar.h`: `hd_icmd` is polled, returns the status
    byte or -1 when no target answers, and may be called from a unit's
    intr routine (for REQUEST SENSE); `hd_start` hands the bus out at once
    or queues the request; `hd_go` gets the buffer to move (`b_addr`,
    `b_bcount`, `B_READ`) and returns 0 once started; on completion the
    hba marks itself idle but keeps `hba_busy`, calls the unit's intr
    routine with the status (or -1) and the residual count, then hands
    the bus to the next in its queue. `hba_softc` gains `hba_id`, the
    adapter's own ID, which the probe skips.
  - **The probe is static:** the controller driver calls
    `scsi_hbaattach()` from its own kconfig probe; it sends TEST UNIT
    READY to every other target, and on each answering target probes
    LUNs 0 to `SCSI_NLUNS - 1` (default 1, as some SCSI-1 devices answer
    on every LUN) with TEST UNIT READY, REQUEST SENSE and INQUIRY. Units
    whose INQUIRY says not connected are skipped; each other unit is
    offered to the unit drivers in a table (`sd` under `SD_ENABLED`).
    Targets come from a static table of 8.
  - **`sd`** is block major 2 (PIC32's unused `sdramp` slot), up to 4
    disks numbered in probe order, minors as `vd`'s (unit << 3 | MBR
    partition). It takes disks, WORM, CD-ROM and MO units with 512-byte
    blocks only; READ CAPACITY is tried again after a CHECK CONDITION, up
    to 3 times, for a unit attention or a disk spinning up. A partial last
    sector is a second command through a bounce sector, as in `vd`, so
    the hba never pads. Errors fetch the sense; no sense, recovered error
    and unit attention (keys 0, 1 and 6; 4.4BSD retried only 0 and 1) are
    retried twice, others fail with EIO, as does a short transfer.
    Sector 0 refuses writes. The kconfig `sd` probe only reports
    whether the hba probe attached that unit, so the Config lists the
    controller before `sd0`.
  - **Tests use a fake adapter** (`docs/porting/smoke/scsistub.h`) that
    keeps the contract above, with RAM disks, a tape, a 2048-byte block
    disk and a unit attention: `scsiprobe`, `sdpart`, `sdrw`, `sdbytes`
    and `sderror`.
- **Consequences:** a controller driver only implements the contract,
  and the layer and disk driver are tested before it exists. `sd`'s
  bounce sector and request queue are one request per disk at a time,
  like `vd`; DMA limits of the controller are the controller's (the
  bounce-buffer task). The layer and `sd` add about 5.5 KB of text.

## D84: The A3000 SCSI driver: WD33C93 chip part and SDMAC glue
- **Context:** the fourth step of the M10 SCSI task drives the A3000's
  built-in controller, a WD33C93 behind the SDMAC DMA chip, under the hba
  contract of D83. Only WinUAE runs it (QEMU has no Amiga), so the code
  follows the WD33C93A/B data sheet and NetBSD's `amiga/dev/sbic.c`,
  `sbicreg.h`, `ahsc.c` and `ahscreg.h` (netbsd-10), and WinUAE's model
  (`a2091.cpp`) was read only to check what it emulates (D60).
- **Decision:**
  - **Chip part and glue apart:** `sys/m68k/scsi/wd33c93.c` drives the
    chip through ports and DMA hooks in its softc; `sys/m68k/a3000/ahsc.c`
    is the SDMAC glue (registers at 0xdd0000, adapter ID 7, chip clock
    14.3 MHz), its kconfig probe and the level 2 (PORTS) interrupt, which
    `board_intr` calls before it clears INTREQ. A2091/A590 glue or the
    A1200 later reuse the chip part.
  - **One Select-with-ATN-and-Transfer per command**, with an interrupt
    only at its end (EDI), asynchronous transfers, no disconnect or
    reselection, and none of the 33C93A/B advanced features, so the
    original chip's behaviour is enough. After an unexpected phase the
    driver goes on as `sbic.c` does: a data phase is moved by Transfer
    Info, a status phase resumes the command at phase 0x46 (at most 4
    times); anything else aborts the command.
  - **Errors reset the chip** (RESET, own ID rewritten before it), which
    also drops its state for the target; the A3000 cannot reset the SCSI
    bus. The CDB size register is written only for CDB groups other than
    0, 1 and 5, which the chip sizes itself.
  - **DMA is interrupt-driven:** `hd_go` starts the SDMAC (word or
    longword transfers, so the buffer and length must be 4-byte aligned)
    before the command, and `wdc_intr` finishes it, with a 30 s watchdog.
    A buffer the glue refuses is moved by polled I/O inside `hd_go`, as is
    every `hd_icmd`: in polled mode the chip asks for each byte through
    the aux status, not by interrupt. Completion and the next queued
    command run in a loop in `wdc_finish`, not by recursion. The buffer
    cache (`bufdata`) and `sd`'s bounce sector are 4-byte aligned so that
    disk blocks always take DMA.
  - **DMA addresses are kernel addresses**, as for `vd`; the caches are
    off. A user buffer under the PMMU and the 16 MB limit of Zorro II
    boards are the bounce-buffer step.
  - **No code is copied:** register numbers and values are from the data
    sheet, checked against `sbicreg.h` and `ahscreg.h`; the command
    sequence follows `sbic.c` but is written anew for the hba contract.
  - **Root stays on `md1`** (D78) until the Partitions task; `/dev/sd0*`
    and `/dev/sd1*` are on the root images, and `boot-a3000` mounts
    `sd0a` (the copy of `sdcard.img`), writes a file over several
    blocks, reads it back after a remount, and on the host checks the
    image with `fsutil --check` and compares the file.
- **Consequences:** the A3000 kernels gain about 2.7 KB of text. WinUAE's
  WD33C93 does nothing on ABORT and its SDMAC interrupt is never cleared
  by the emulator, hence the chip reset and the board clearing INTREQ;
  both are right on real hardware too. Real-hardware timing (the 5 s
  step limit, the 250 ms selection timeout) is untested until M11.
- **Superseded in part by D97:** the real-hardware timing is checked in
  M18, not M11.

## D85: A3000 root on a SCSI disk found at boot, swap on `md0`
- **Context:** with the WD33C93 driver (D84) the A3000 can take its root
  from a SCSI disk instead of the image the kernel carries (D78). The
  M10 Partitions task keeps it simple: a second, non-Amiga drive with
  the MBR partitions `sdcard.img` has, so `disklabel.c` (D36) is enough
  and AmigaOS keeps its own boot drive; RDB partitions wait for M18.
  `sdcard.img` itself cannot be that disk: its programs are linked at
  virt's user window, not the A3000's (D78). And `sd` numbers disks in
  probe order (D83), so behind an AmigaOS drive on a lower SCSI ID, as
  on most real A3000s, the disk is `sd1`, not `sd0`.
- **Decision:**
  - **The root is found at boot:** a kconfig service, `sdroot` in
    `sd.c`, runs just before the root is mounted (the buffers are ready
    then, not at probe time). It opens each attached disk and makes
    partition 1 of the first one whose MBR gives it as a 2.11BSD file
    system (type 0xb7) the root, `rootdev`; without one, the root stays
    as the Config set it (`root on sd0a`, which also gives the major),
    and the mount fails. The interrupts are let in for its reads, as for
    the mount. `init_main` sets `pipedev` after the services.
  - **Swap stays on `md0`** in the no-MMU builds: whole-process swapping
    to RAM is faster than to the disk. `md0` now has all the fast RAM
    above the user window, 15.6 MB on a 16 MB A3000.
  - **The kernel no longer carries a root:** `a3000-nommu` drops option
    `MD_ROOT` and `md1`, so `kernel.img` shrinks from about 8.5 MB to
    about 110 KB; the option stays, with `make a3000-mdroot` making its
    8 MB image without the manual pages, games and headers.
  - **The A3000 disk image:** `make a3000` builds `build/a3000/disk.img`
    from the board tree, partitioned as `sdcard.img` (100 MB root, 2 MB
    swap, 100 MB `/u`) and with the whole tree on its root.
    `/etc/fstab` names `/dev/sd0a`; behind an AmigaOS drive on SCSI it
    must be edited to `/dev/sd1a`, as the README says.
  - **Tests:** `boot-a3000` attaches `disk.img` as SCSI ID 1 and checks
    the root is `sd0a`, writes a file on it and compares it on the host;
    `sdroot` checks the search on the fake adapter: `sd0a`, then `sd1a`
    past a disk without a 2.11BSD partition 1, then neither.
- **Consequences:** one kernel boots from the disk wherever it sits on
  the bus, but the device name in `fstab` does not follow it, and with
  two BSD disks the lower SCSI ID wins. The A3000 cannot boot without
  the disk unless built with `MD_ROOT`. The PMMU build `a3000-030` has
  the same root search; where it swaps is decided in M12.

## D86: Screen console architecture: `ite` on libvterm, shared renderer, Amiga backends
- **Context:** the M10 screen console requirements are agreed in
  `06-graphics-console.md` (parts A-D): 640-wide PAL/NTSC modes with 1
  or 4 bitplanes, libvterm in the kernel, blitter and copper rendering,
  8x8 and 8x16 fonts, the screen always the console on Amiga boards,
  loadable keymaps, and a later Atari TT030 port that must reuse the
  shared layers.
- **Decision:** the architecture is part E of `06-graphics-console.md`.
  In short:
  - **Driver:** `ite`, a tty on character major 7 (the free PIC32 USB
    serial slot), `/dev/ttye0`; `CONS_MAJOR=ITE_MAJOR` on the A3000 once
    it works; `cons.c` is unchanged.
  - **Layers:**
    - `sys/m68k/vterm/`: libvterm 0.3.3 (MIT), state layer only, vendored
      unchanged, with kernel shims and a static arena allocator.
    - `sys/m68k/cons/`: shared glue, keyboard handling, fonts and the CPU
      planar renderer.
    - `sys/m68k/amiga/`: `amifb`, `amikbd`, the chip RAM allocator, and
      `custom.h` moved out of `a3000.h`.
    - Renderer interface: a table of operations in character cells
      (E4), with a scroll fast path and a hook for scrollback later.
  - **Character set:** the rest of the system is 7-bit: the tty, `sh`,
    `csh`, `ed` and `ctype`.
    - libvterm still runs in UTF-8 mode, with the glue converting
      Latin-1 and 8-bit C1. The console is then correct when `LITOUT` is
      set, with no change to libvterm.
    - Non-ASCII key characters go to the tty only when it has `PASS8`.
      Otherwise they are dropped with a bell.
    - Making the system 8-bit clean is not planned.
  - **Fonts:** Spleen 8x16 (BSD 2-clause) and font8x8 (public domain),
    plus our own DEC graphics glyphs. Each is generated from a BDF into a
    `struct itefont` and chosen by a Config option, so either font can
    be replaced without code changes.
  - **Keymaps:** shared key codes are the Amiga raw codes. US is built
    in; the other layouts are our own tables loaded with
    `ITEIOCSKMAP`/`loadkmap`. NetBSD's 4-clause keymaps and fonts are not
    copied.
  - **Kernel messages over serial:** option `log` on the A3000 and a new
    `dmesg` reading `/dev/klog` without blocking. `boot-a3000` logs in
    on the serial getty.
  - **Tests:** `vterm`, `planar`, `font`, `itekbd`, `uae-blit`, and
    `uae-kbd` if WinUAE can type headless; the display is checked by
    eye.
- **Consequences:** about 25 KB of libvterm plus the glue and fonts (about 6
  KB of glyphs) in the A3000 kernel. Latin-1 typing works only with
  `stty pass8`. The Atari port adds `ttfb` and `ikbd` backends and
  reuses everything else. The work is split into the seven tasks of E11
  in the backlog.

## D87: Console fonts linked by file, chosen by struct name; renderer types in `itedisp.h`
- **Context:** D86 and E1 say a Config option picks each console font.
  kconfig only lets options without a value select `optional` files
  (`opteq` in `tools/kconfig/mkmakefile.c`), so `ITE_FONT8=<name>` cannot
  choose which font file is built. The fonts and `planar.c` must also
  build on the host for the `font` and `planar` tests, without the
  kernel headers `ite.h` needs.
- **Decision:**
  - Every font C file in `sys/m68k/cons/fonts/` that the kernel may use
    is listed in `files.kconf` as `optional ite`. Each defines its own
    `const struct itefont itefont_<name>`, generated by `bdf2font.awk`
    from a BDF and the DEC graphics BDF of the same height, and committed.
    `make` in `fonts/` regenerates them; the host test `fontgen` checks
    that the committed files are up to date.
  - The options `ITE_FONT8` and `ITE_FONT16` name the structs, with the
    defaults `itefont_font8x8` and `itefont_spleen8x16` in the glue. Both
    fonts are linked, as the mode ioctl may switch between them (R6).
  - The renderer interface (`struct itefont`, `itemode`, `itedisplay`,
    the `ITE_ATTR_*` bits) moves from `ite.h` to `itedisp.h`, which
    needs nothing else. `ite.h` includes it. The fonts and `planar.c`
    include only `itedisp.h` and `planar.h`.
  - DEC Special Graphics glyphs sit in slots 1-31 of every font (the
    character's index in the DEC set plus one); slot 0 is never drawn.
- **Consequences:** replacing a font means a BDF, `make` in `fonts/`, a
  `files.kconf` line and the option; no code changes, as D86 wanted.
  Both fonts cost about 6 KB of kernel text, and `planar.c` about 2 KB.
  An unused font is still linked until a board drops its `files.kconf`
  line.

## D88: Amiga display: blitter primitives, a ring bitmap scrolled by double-buffered copper lists
- **Context:** M10 task 3 (E11) puts the D86 console on the A3000's
  screen. E5 gives the outline: chip RAM from loadbsd's `d1`, copper
  lists per field, blitter characters, a scroll by moving the bitplane
  pointers. It leaves open how the blits are tested without a display,
  how a scroll is switched without tearing, and how interlace keeps its
  fields in step while the console holds the interrupts off (`spltty` is
  `splhigh`).
- **Decision:**
  - **Split:** the blits are `sys/m68k/amiga/amiblit.c`. It describes the
    bitmap as `planar.c` does (base, stride, plane step, bytes per line,
    depth) and works in pixel lines, with no kernel headers. The WinUAE
    test `uae-blit` links it with `planar.c` and the fonts. `amifb.c`
    holds the modes, the copper, colours, the bell and the mapping of
    text rows to lines. The custom-chip and CIA definitions are
    `sys/m68k/amiga/custom.h`, included by `a3000.h`.
  - **Blits** (HRM chapter 6): a character is one blit per plane, B the
    glyph cache word (the glyph in the high byte, shifted 8 for odd
    columns), A disabled with its masks 0xFF00 or 0x00FF selecting the
    byte, C and D the screen. The minterm comes from the plane's fg and
    bg bits: 0x0A, 0x3A, 0xCA, 0xFA. Line copies are A to D, descending
    when they overlap downwards, and erases are D only. With interleaved
    planes and a background of 0 or all ones, one blit covers all planes.
    `erasecols` uses C and D with the first and last word masks. Blits
    are split at 1024 lines. Each call waits for the blit before it
    (`DMACONR` BBUSY, after one dummy read), not for its own.
  - **Bitmap:** the planes are interleaved, one text row taller than the
    screen (the spare row), in chip RAM sized for the largest mode
    (640x512x4, plus the spare row at 16 lines: about 169 KB PAL). The glyph cache
    (8 KB) and the copper lists (1 KB) come from the same top-down
    allocator `chipmem`, over the chip RAM in `d1` (1 MB if the value is
    not between 256 KB and 2 MB).
  - **Scroll:** a full-screen scroll moves the ring's top row; only the
    newly exposed rows are erased. A partial scroll region is drawn
    with row copies. Rows are copied one at a time, as neighbouring
    screen rows need not be neighbours in the ring.
  - **Copper:** each list sets the display registers and the plane
    pointers at the top row. If the ring ends inside the window, it
    waits for that line (after a wait for line 255 when it is past 255)
    and points the planes at the start of the ring. There are two sets
    of lists: a scroll writes the set not shown, then rewrites the 16-bit
    `COP1LCL` only (all lists share one 1 KB block, so `COP1LCH` never
    changes). In interlace the long field shows the bitmap's even lines
    and the short field starts one line down, as NetBSD's `grfabs_cc.c`
    does; each list ends by loading `COP1LC` with the other field's
    list, so the fields alternate even with the interrupts held off. The
    `VERTB` interrupt (enabled only in interlace) restarts the copper on
    the right list if the parity slipped.
  - **CPU fallbacks:** the cursor (XOR), `copycols`, underline and bold
    below 4 planes are drawn by `planar.c`, after waiting for the
    blitter.
  - **Early console:** `itecninit(display, mode)` in `ite.c` attaches the
    display with the font chosen by `ITE_FONT`, from `board_startup`
    after the serial port. While another device is the console,
    `cnputc` also writes to the screen (unit 0 of `ite`), so the kernel
    messages show there. The probe line `amifb0` reports the chip RAM.
  - **Options:** `ITE_LACE` (1, 640x512), `ITE_DEPTH` (4) and `ITE_FONT`
    (16), set in the A3000 Configs, and `AMIGA_NTSC`.
  - **Bell:** `COLOR00` inverted for a tenth of a second, only once the
    callouts exist (`callfree` set), as `timeout` cannot run before.
  - **Measurement** (superseded by D90: measured in M15 on hardware):
    WinUAE is not cycle-exact in the test configurations,
    so blitter against CPU per character is measured by hand on a
    cycle-exact A3000 configuration and recorded here; until then the
    blitter draws characters, as E5 assumed.
- **Consequences:**
  - Two scrolls within one frame can show a frame with one of them;
    the screen catches up on the next frame.
  - The display is checked by eye: `boot-a3000` shows the kernel
    messages on the screen, which a screenshot through WinUAE's GDB
    monitor (`monitor screenshot <file>`) confirmed, including the ring
    wrapping mid-screen after 70 lines and the ANSI colours.
  - The chip RAM is used uncached because the caches are off (D34). M11
    must keep it cache-inhibited.
  - NetBSD `amiga/dev/grfabs_cc.c` was a reference for the register
    values and the interlace handling; no code is copied.

## D89: Amiga keyboard: `amikbd` raw codes into the shared `itekbd` layer, US map built in
- **Context:** M10 task 4 (E11) adds keyboard input to the screen console. E6
  gives the outline: Amiga raw key codes as the shared codes, `itekbd` for
  modifiers, dead keys and repeat, a `{mode, code}` keymap. It leaves open
  what Meta and the reset warning do, how the console reads keys while the
  interrupts are off, how repeat starts before the callouts exist, and how
  the CIA handshake is tested without hardware.
- **Decision:**
  - **`amikbd`** (`sys/m68k/amiga/amikbd.c`, `device amikbd`): the core
    (`amikbd_init`, `amikbd_rx`, `amikbd_event`) needs only `custom.h` and
    `udelay`, so the WinUAE test links it as is. `amikbd_rx` reads the CIA-A
    `SDR`, inverts it, pulses KDAT low through `CRA` SPMODE for 200 us (the
    HRM asks for at least 85 us) and rotates right one bit. `amikbd_event`
    counts lost-sync (0xF9) and overflow (0xFA) codes, ignores the
    power-up stream (0xFD..0xFE) except for the modifiers, prints a
    self-test failure (0xFC) once and the reset warning (0x78). The
    interrupt is CIA-A SP on PORTS: `board_intr` reads the CIA-A `ICR`
    once and calls `amikbdintr` and then `ahscintr`.
  - **Reset warning, option (a):** the driver handshakes as for any code
    and prints a warning; the keyboard resets the machine about 10 s
    later. Holding KDAT low on the second 0x78 to sync before the reset
    is a backlog item.
  - **Superseded in part by D96:** the reset warning holds KDAT low and
    syncs the disks; with the 200 us handshake the keyboard reset the
    machine at once, not after 10 s.
  - **`itekbd`** (`sys/m68k/cons/itekbd.c`, shared, with `device ite`):
    Shift, Alt, Ctrl and Caps Lock select and alter the map entry. Ctrl
    turns `@`..`~` and space into control codes. The Amiga keys are
    **Meta**: a character is sent with `ESC` in front, a `VTermKey` with
    `VTERM_MOD_ALT`. Characters go straight to the tty as Latin-1 bytes;
    a byte of 0x80 or more without `PASS8` rings the bell and is dropped.
    Dead keys compose with the next character from the dead-key table,
    or send the accent and then the character. Cursor, function, keypad
    and editing keys go through `vterm_keyboard_key`, so they follow the
    cursor and keypad application modes.
  - **Single-character keys:** Return, Backspace, Esc, Tab and the keypad
    in numeric mode are sent without Shift and Ctrl (Shift-Tab still gives
    `CSI Z`), as libvterm would otherwise send `CSI n;m u` sequences that
    no program here reads.
  - **Repeat:** after `hz/2`, then every `hz/30`, through `timeout`; armed
    only while the tty is open and the console is not polling, since
    2.11's `timeout` cannot run before the callouts exist. Another key or
    the release stops it.
  - **Polled console input:** `itegetc` raises to `spltty`, marks the
    console as polling and calls the backend's poll routine
    (`ite_attach_kbd`) until a byte is queued; while polling `ite_input`
    queues bytes (16) instead of passing them to the tty.
  - **US map** (`sys/m68k/cons/kmap_us.c`): written for this tree from
    the HRM raw key code table; Alt gives the Latin-1 letters å, þ, ø, æ,
    ð, ç and the dead keys ´ ` ^ ~ ¨ on Alt-f..k; Help is F11.
  - **Tests:** `itekbd` (map, modifiers, Caps Lock, Meta, dead keys,
    `PASS8`, `VTermKey` sequences in both modes, polled input) and
    `itekbdrep` (repeat delay and rate, stop on release and on another
    key, no repeat before the tty is open) on QEMU with stubs
    (`kbdstub.c`); `uae-kbd` runs the `amikbd` core on WinUAE, which
    types keys injected through its GDB stub (`monitor input sequence`),
    and checks the decoded events.
- **Consequences:**
  - `uae-kbd` needs `gdb-multiarch` and is skipped without it. The input
    sequence only advances while GDB stays attached, so GDB continues
    until WinUAE exits.
  - WinUAE does not time the handshake: removing the delay still passes,
    while removing the pulse or the rotate fails. The pulse length is
    checked on hardware (M11).
  - **Superseded in part by D97:** the pulse length is checked on
    hardware in M18, not M11.
  - WinUAE's injected Caps Lock is a plain press and release
    (0x62, 0xE2), unlike the keyboard's toggle; the test presses it once.
  - KP Enter sends `\n` in numeric mode, as libvterm does.
  - NetBSD `amiga/dev/kbd.c` and `kbdmap.c` were references only; no code
    is copied.

## D90: Blitter against CPU character drawing measured in M15
- **Context:** D88 left the choice between the blitter and the CPU for
  single characters to a measurement by hand on a cycle-exact WinUAE.
  WinUAE is not cycle-exact for the 68030 (M15), so the result would say
  little about the hardware.
- **Decision:** the measurement moves to M15 and is made on real
  hardware, with the other performance work. Until then the blitter
  draws characters (D88). This supersedes D88's measurement bullet.
- **Consequences:** M10 task 3 no longer waits on it; the code keeps both
  paths (`amiblit.c` and `planar.c`), so the switch is a small change.

## D91: A manual keyboard check in `uae-kbd`
- **Context:** before the screen is a terminal (M10 task 5) the keyboard
  cannot be tried by hand: the kernel decodes the keys but no tty is
  open on the screen, and `uae-kbd` (D89) is headless and expects one
  fixed sequence.
- **Decision:** `UAE_KBD_MANUAL=1 sh docs/porting/smoke/run.sh uae-kbd`
  builds the same ROM with `-DKBD_MANUAL` and runs WinUAE with its
  window and no time limit. The test runs `amikbd`'s core, sends a
  line for each code to the serial file (the byte, then the key number
  and up or down), which `run.sh` follows with `tail -f`, and sets the
  background colour on each press. Esc ends it through `ExitEmu`; the
  harness prints `DONE uae-kbd`.
- **Consequences:** it checks the raw codes only, not the keymap or
  `itekbd`; those are tried by hand once the screen has a login
  (task 5). `make check` never sets the variable, so it stays automatic.

## D92: The screen is the A3000 console
- **Context:** with the display (D88) and the keyboard (D89) working,
  M10 task 5 moves the A3000 console from Paula serial to the screen
  (06 E8). `boot-a3000` (D78) drives a root shell over serial, and its
  checks read the kernel messages from the serial port.
- **Decision:**
  - Both A3000 Configs set `CONS_MAJOR=ITE_MAJOR`, `CONS_MINOR=0` and
    `service log`; virt is unchanged. The ite cdev (major 7) is
    `/dev/ttye0` in `rootfs.manifest` and `etc/MAKEDEV`.
  - `loginit()` runs first in `main()`, so the message buffer has the
    banner and the probe lines too. The `service log` hook `logattach()`
    does nothing.
  - Kernel messages on serial are chosen at boot, not in the Config:
    with loadbsd `-v` (NetBSD's `AB_VERBOSE`, 0x20000, in `d7`, see
    NetBSD `stand/loadbsd/loadbsd.c` and `startit.s`), `board_startup`
    initialises Paula and sets `cons_uartcopy`, and `cnputc` copies each
    byte to `ser`'s polled output. Other loadbsd flags are ignored.
  - A new `dmesg` (`src/cmd/dmesg.c`, our own code) reads `/dev/klog`
    with `O_NDELAY` until it is empty. The log driver discards what it
    returns, so a second `dmesg` prints only newer messages; without
    `log` (virt) it fails on the open.
  - TERM on the screen is a new self-contained termcap entry
    `amigaterm-color` (in `src/libtermlib/termcap/termcap.small`, which
    is installed as `/etc/termcap`) (8 colours, built on `amigaterm`): xterm's
    sequences that libvterm handles, DEC graphics through `ac`, `kb`
    0177, no Insert/Home/End/page keys (the Amiga keyboard has none),
    and Help as F11. `xterm-color` was not usable: it needs the missing
    `xterm-r6`.
  - The A3000 board tree's `etc/ttys` runs getty `std.default` on the
    console and `std.9600` on `tty0`; the comment says to turn `tty0` off
    to use the port for SLIP.
  - `etc/MAKEDEV` had the PIC32 majors for `klog` (3) and `fd` (4); they
    are now 5 and 3, as in the manifest.
  - Testing: `tools/mkbootdisk.sh -l flags` rewrites the copy's
    `C:LoadBSD sys:kernel.img` line, and `boot-a3000` boots with `-v`.
    `uae/serial.py` gains `@keys [text]`: it types text and Return as US
    raw key codes through WinUAE's GDB stub, speaking the remote protocol
    itself (connect, `monitor input sequence`, continue, poll `input
    status` until completed, detach). `boot-a3000` logs in on the screen
    as root, writes `$TERM` to a file there and reads it over serial,
    and checks the banner and `amikbd0` in `dmesg`.
- **Consequences:**
  - The screen getty and the serial getty both run; `boot-a3000` keeps
    its serial shell, so its other checks are unchanged.
  - `@keys` needs no `gdb-multiarch`. Each call stops the machine briefly
    when it connects; the stub cancels a sequence on detach, so it
    detaches only once the sequence is completed.
  - Without `-v` nothing goes to the serial port until getty opens it.
  - The flag semantics come from NetBSD's loadbsd (reference only);
    nothing is copied.

## D93: Backend-neutral screen mode ioctls and `itemode`
- **Context:** M10 task 6 (06 E7) planned `ITEIOCSMODE`/`ITEIOCGMODE`
  with `struct itemodereq { lace, depth, font }`. Those fields describe
  Amiga modes only; the Atari's modes (06 part D) do not fit them.
- **Decision:**
  - Supersedes the `struct itemodereq` bullet of 06 E7. A mode is named
    by its index in the backend's `itedisplay.modes` table.
    `sys/include/iteioctl.h` (userland `<sys/iteioctl.h>`) defines
    `struct itemodeinfo { im_index, im_font, im_name[16], im_width,
    im_height, im_depth, im_cols, im_rows }` and, in ioctl group `'Z'`
    (NetBSD's ite group, our own numbers), `ITEIOCGMODE` (0x60, the
    current mode), `ITEIOCSMODE` (0x61, switch to `im_index` with font
    `im_font` 8 or 16, 0 for the current one, then report the new mode)
    and `ITEIOCGMODES` (0x62, entry `im_index`, `EINVAL` past the end).
  - A switch runs `ite_attach` at `spltty`, which clears the screen, and
    sets the tty's `t_winsize`; `SIGWINCH` goes to the tty's process
    group only when the rows or columns changed. A bad mode or font, or a
    backend `init` failure, gives `EINVAL` before the screen changes.
  - No permission check beyond having `/dev/ttye0` open, as with `stty`.
  - `itemode` (`src/cmd/itemode.c`, man page `itemode(1)`) works on its
    standard input: no argument prints `name WxHxD 8xF CxR`, `-l` lists
    the modes with `*` on the current one, `itemode name [8|16]`
    switches.
  - `closei()` treats `/dev/console` and the device behind it as one
    device: a new `cndev()` in `sys/m68k/cons.c` maps a device whose
    `d_open` is `cnopen` to `CONS_MAJOR`/`CONS_MINOR`. Before this,
    `itemode </dev/ttye0` closing its descriptor was taken as the last
    close of `ttye0`, although the screen's login shell had it open
    through `/dev/console`; `iteclose` hung up the tty and the shell
    exited.
- **Consequences:**
  - An Atari backend lists its own modes; `itemode` and the ioctls need
    no change.
  - The 2.11BSD tty already handles `TIOCGWINSZ`, so `stty size`,
    curses, `vi` and `more` follow a switch.
  - Testing: `itevterm` checks the ioctls against the fake display;
    `boot-a3000` lists and switches modes on the screen, then types a
    command on the screen to show its shell survived.

## D94: Follow-ups from the adversarial review of the port
- **Context:** an outside review of the tree at `d61ba3c`
  (`docs/porting/tmp-adversarial-assessment.md`) checked the backlog,
  the decisions and the code. Its claims were rechecked against the tree;
  the ones below hold.
- **Decision:**
  - **Every implementation commit builds on its own** (CLAUDE.md,
    Commits). `f990d0a` calls `cndev()` in `sys_inode.c`, but `cndev()`
    is declared and defined only in the next commit, `482facc`, so
    `f990d0a` does not build. Both are pushed and stay as they are; a
    bisect that lands on `f990d0a` should skip it.
  - `itestart` returns to its caller's priority between 64-byte chunks,
    and stops when the tty is stopped between them. Every `spl` is
    IPL 7 (inherited from PIC32), so this helps only callers below
    `spltty`, which is the usual `ttwrite` path; separate interrupt
    levels are a backlog task in M11.
  - The polled keyboard queue is a ring, not shifted with an
    overlapping `bcopy`, whose overlap behaviour is undefined.
  - `sdstrategy` and `vdstrategy` check the partition number before
    taking its table entry; before, minors 5-7 read past the table
    before the check rejected them.
  - `.dockerignore` keeps `docs/` out of the build context except
    `docs/porting`, and `build/` and Amiga ROM and disk images
    (`*.rom`, `*.hdf`, `*.adf`) anywhere: before, a tree set up for the
    A3000 copied the Kickstart, the AmigaOS template, a boot disk made
    from it, the manuals and the reference trees into an image layer.
  - Stale statements were corrected: the porting index, `sys/m68k/README`,
    `sys/m68k/a3000/README` (root on `sd0a`, D85), the `a3000-030` Config
    header, the WinUAE memory option in `machparam.h`, `@SCSI@` in the
    porting README, the M9 WinUAE task, the test name `itevterm` in 06,
    and status notes on D9 and D16. The BSD2.11 submodule URL is HTTPS,
    as the others are, so a fresh clone needs no SSH key.
  - The project's licence statement is left for the owner to decide,
    and is a release task, as are the notices, the GPL programs on the
    image and a check of the images already published.
  - New backlog tasks: interrupt priority levels (M11), the scheduler's
    residency policy and `swap()`'s count (M12), separate limits for
    program size and process count, and no panic when swap is full
    (M13), a PL500 parity table defining "full 2.11BSD" and raw disk
    devices with a correct residual (M14), and the release requirements.
- **Consequences:**
  - The review is an input, not a decision record; it stays in
    `docs/porting/` as a temporary file until its tasks are placed.
  - Its blog fact check (section 7) is outside the tree and not acted
    on here.

## D95: Loadable keymaps, US and Finnish/Swedish only
- **Context:** M10 task 7 (06 E6, E11). 06 planned nine layouts besides
  US (UK, DE, FR, SE/FI, DK, NO, IT, ES, CH) and a binary map loaded
  through `ITEIOCSKMAP` from `/usr/share/keymaps`. The owner asked for
  US and the Finnish/Swedish layout only. A `struct kmap` is 1024 bytes,
  but an ioctl's argument is at most 255 (`IOCPARM_MASK`).
- **Decision:**
  - **Layouts:** US, compiled into the kernel (`kmap_us.c`, D89), and
    Finnish/Swedish (`sys/m68k/cons/kmap_fi.c`), from the SFS 5966 /
    SS 66 22 41 layout on the Amiga key positions of the HRM. The Amiga's
    international keys are the ISO keys: 0x2b beside Return is `' *`,
    0x30 beside left Shift `< >`; 0x0d beside Backspace is `\ |`. Alt is
    AltGr (`@ £ $ { [ ] } \` on 2-0 and +, `|` on <), with the US map's
    other Alt symbols; dead keys acute/grave beside +, and
    diaeresis/circumflex/(Alt) tilde beside Å. The other layouts are
    dropped; another one is a new `kmap_xx.c` and an entry in
    `src/share/keymaps/Makefile`. Danish and Norwegian differ from it
    (Æ/Ø), so `fi` does not serve them.
  - **Format:** `struct kmap` moves from `itekbd.h` to
    `sys/include/kmap.h` (`<sys/kmap.h>`), unchanged, with
    `KM_NKEYS` (`ITEKBD_NKEYS` stays as its alias). The maps' macros
    and the Latin-1 dead-key table are in `sys/m68k/cons/kmapdef.h`.
    `KM_KEY` and `KM_KP` codes are libvterm `VTermKey` values, so the
    files follow the vendored libvterm.
  - **ioctls** (`<sys/iteioctl.h>`, group `'Z'`): the argument is the
    map's address, `ITEIOCSKMAP` (0x63) loads it, `ITEIOCGKMAP` (0x64)
    copies the map in use out. The kernel keeps one loaded map (1 KB of
    bss); while it is copied in, keys use the US map, and a map with a
    mode past `KM_FN`, a zero dead key, or a `KM_KEY`/`KM_KP` code past
    libvterm's keys is refused with `EINVAL`, leaving US. A load drops
    a pending dead key and stops repeat. Anyone with `/dev/ttye0` open
    may load, as with `itemode`.
  - **Files:** `src/share/keymaps` compiles each `kmap_xx.c` on the host
    with `mkkmap.c` and writes its bytes as `xx.kmap`, installed in
    `/share/keymaps` (the image has no `/usr/share`). The format is
    bytes only, so the files do not depend on the host.
  - **`loadkmap`** (with `loadkmap(1)`), on its standard input like
    `itemode`: `loadkmap name` loads `/share/keymaps/name.kmap` (or a
    path with `/`), `loadkmap -s file` saves the map in use.
- **Consequences:**
  - The map is not kept across a reboot; a line
    `loadkmap fi </dev/ttye0` in `/etc/rc` loads it at boot (`etc/rc`
    does not run `/etc/rc.local`).
  - Tests: `itekbdmap` loads `kmap_fi` through `iteioctl` and checks
    its keys, `ITEIOCGKMAP`, a refused map and `EFAULT`; `boot-a3000`
    compares the kernel's map with `us.kmap`, loads `fi` and types by
    US key position, so Shift-2, Shift-7 and Shift-\ must come out as
    `"`, `/` and `|`.
  - The `fi` map is checked against the published layout, not yet
    against a Finnish Amiga keyboard; key 0x00 (`§ ½`) and 0x0d are the
    ones most likely to differ.

## D96: Keyboard reset warning: hold KDAT, process 0 syncs, then release
- **Context:** M10's last task. Ctrl-Amiga-Amiga makes the keyboard send
  the reset warning, code 0x78, twice (HRM appendix G, node0178): the
  first is acknowledged as any code, on the second the computer must
  hold KDAT low within 250 ms; the keyboard resets the machine when KDAT
  is let go, or after 10 seconds. D89 acknowledged the second code like
  any other, and its release ended the warning: WinUAE (`cia.cpp`
  `resetwarning_check`) resets at once. `sync()` can sleep, the keyboard
  shares the PORTS level with the SCSI controller, and all spl levels are
  IPL 7 (D94), so the disks cannot be synced in the interrupt. NetBSD's
  `KBDRESET` option (`amiga/dev/kbd.c`, off by default) calls
  `bootsync()` in the interrupt and then spins 30 s.
- **Decision:**
  - **`amikbd`:** `amikbd_rx` counts 0x78 codes in a row; on the second
    it leaves `CRA` SPMODE set (KDAT low) and sets `amikbd_held`.
    `amikbd_event` returns `AMIKBD_RESETWARN` for that one only, nothing
    for the first. `amikbd_release()` clears SPMODE. Always on, no
    option. This is the protocol core, shared with the WinUAE tests.
  - **Sync in process 0:** the interrupt prints `amikbd0: reset warning`
    and calls `schedsync(done)` (`vm_sched.c`), which wakes `sched()`.
    At the top of its loop, at spl0, `sched()` runs `bootsync()` and
    then `done`, here the release. `bootsync()` is the "syncing disks"
    part of `boot()` (`sync()`, then at most about 8 s for busy buffers),
    moved out of it in `machdep.c`.
  - **Only a sync:** processes get no signal and nothing is unmounted;
    KDAT is let go as soon as the sync is done, so the machine resets at
    once. A warning before process 0 runs, early in boot, is held until
    it does, or until the keyboard's 10 s.
- **Consequences:**
  - Test `uae-kbdreset` (WinUAE ROM, `resetwarning=true`): Ctrl-Amiga-Amiga
    through the GDB stub; the first 0x78 is a plain code, the second gives
    the event with SPMODE set; WinUAE must not reset in 2 s of holding,
    and must reset after `amikbd_release()` (a mark in chip RAM survives
    the reset). The kernel path was checked by hand once on `boot-a3000`'s
    setup with `resetwarning=true`: a file written without `sync` was on
    `sd0a` after the reset, which came about 0.5 s after the keys, and
    the file system checked clean. That check is not in `make check`.
  - The HRM says only some A1000 and A2000 keyboards do the reset
    warning; on a keyboard without it Ctrl-Amiga-Amiga resets at once, as
    before. It is still to be tried on the owner's hardware.
  - NetBSD's `kbd.c` was a reference for where the hold goes; no code is
    copied.

## D97: Physical hardware validation deferred to the top of M18
- **Context:** the owner's hardware is not reachable for now. M11 is
  validation on WinUAE's A3000 "and hardware where available", and
  several decisions leave a check for real hardware: the SCSI timing
  (D84, "until M11"), the keyboard handshake pulse (D89, "M11"), the
  reset warning on the A3000 keyboard (D96), the Finnish map on a
  Finnish keyboard (D95), the copper display by eye (D88), Paula's baud
  rates, which WinUAE's TCP port ignores (D79), and the cache behaviour
  with SCSI DMA (D34).
- **Decision:**
  - Every check that needs physical hardware moves to a new first
    section of M18, "Physical hardware validation", taken first when the
    hardware is back: the A3000 set-up and a boot to multi-user, faults,
    caches, SCSI, Paula serial, keyboard and screen, one task each.
  - M11 stays, on WinUAE only: fault validation, cache management and
    the interrupt priority levels. Its tasks point to M18 for the
    hardware part.
  - M15's set-up task builds on M18's hardware set-up; its
    measurements, including the worst masked interrupt time from M11's
    priority task, stay in M15.
- **Consequences:**
  - M11 and M12 can be closed on WinUAE alone; a fault, cache or SCSI
    problem found later on hardware reopens the matching code, not M11.
  - Nothing in `make check` changes: the tests were never meant to run
    on hardware (D71).

## D98: Fault validation on WinUAE's A3000; WinUAE's FPU exception entry bug
- **Context:** M11's first task rechecks the fault code QEMU cannot run
  (D25) on WinUAE's A3000 (D97): user bus and address errors with their
  format A/B frames, FPU exceptions through `fpfault`, and
  `fsave`/`frestore` in the context switch and the signal frame. The
  `uae-*` tests check the CPU's frames without the kernel (D71); the
  kernel's handling of them needs the kernel and a user program.
- **Decision:**
  - A new smoke test, `fault-a3000`, boots the A3000 kernel as
    `boot-a3000` does, adds `faulttest` (`smoke/faulttest.c`) to the
    disk, and runs one check per command at the root shell
    (`fault-a3000.cmds`/`.expect`):
    - `buserr`: SIGBUS from Fat Gary's timeout for a read and a write,
      the handler resuming;
    - `addrerr`: SIGBUS from a jump to an odd address;
    - `default`: a bus error killing a process with no handler;
    - `fpswitch`: FPU registers and FPCR kept across preemption;
    - `fpsignal`: the FPU state around a signal handler.

    The kernel's line for each fault is checked in `dmesg`. A write bus
    error may stack the faulting or the next instruction's PC (format
    A/B, MC68030UM table 8-6); the test accepts either, since the kernel
    does not restart user faults (D26).
  - **WinUAE bug:** on a 68020/68030 with a 68881/68882, in WinUAE's
    prefetch modes (`cpu_compatible`), an FPU exception that was pending
    and is taken at the next FPU instruction starts its handler at the
    second word; the exception frame itself is right. `fpfault` loses its
    `clr.l -(sp)`, `trap()` gets a frame 4 bytes off, and the kernel
    panics.
    - The cause is in `fp_exception_pending()` (WinUAE `fpp.cpp`): it
      does not set `regs.fp_exception`, so the FPU opcode loads one word
      too many into the prefetch.
    - The report for upstream, with a standalone reproduction, is
      `winuae-fpu-exception-bug.md`.
    - No kernel workaround: the hardware runs the handler from its first
      word.
  - `faulttest fpe` stays in `faulttest` but out of `fault-a3000.cmds`.
    It runs on the A3000 in M18 (D97). The fpe path otherwise worked in
    a debug build whose handler started with padding.
  - `uae-fpuentry` checks that the handler runs from its first word. It
    reports WinUAE's bug as a known bug, which `run.sh` shows as SKIP; it
    passes once WinUAE is fixed, and then `fpe` can return to
    `fault-a3000`.
  - With the divide-by-zero trap enabled, the 68881 leaves the
    destination register unchanged (MC68881UM 6.1.6); `fpe` checks that.
- **Consequences:**
  - `uae/serial.py` waits for the shell prompt before typing a command,
    so a command's output does not land on the prompt line.
  - `faulttest` buffers its output until exit, after the kernel's lines.
  - Reading `/dev/klog` (`dmesg`) consumes the messages: a test reads
    them once into a file.
  - FPU exception entry through the kernel is checked only on hardware
    (M18), unless WinUAE is fixed first.

## D99: 68030 caches on, with write allocate; TT1 inhibits the A3000's low 16 MB
- **Context:** D34 kept both caches off until they could be tested on
  WinUAE. Without an MMU, every process runs at the same addresses (D66),
  and the kernel writes user memory in supervisor data space (FC 5):
  `copyout`, swap-in, `exec` loading and signal frames. User programs read
  it in user space (FC 1). The 68030 tags data cache lines with the
  function code (MC68030UM 6.1.2), so a line a user read cached stays
  stale after a supervisor write, unless write allocate (`WA`) is on:
  then an aligned long write replaces the line and a shorter or
  misaligned write invalidates it (6.1.2.1). The same holds for a user
  write followed by a kernel read.
- **Decision:**
  - `startup.S` sets `CACR` to `0x3919`: both caches cleared and on,
    with burst fill and write allocate. This holds for every board, virt
    included; QEMU keeps the bits but emulates no cache (D25).
  - The instruction cache is cleared (`CI`) where the kernel writes code
    that may already be cached:
    - in `longjmp` after the `u`/`u0` exchange, the process switch, after
      which another image may sit in the user region;
    - at the end of `exec_clear()`, after the new image is loaded;
    - after `ptrace` writes (`PT_WRITE_I`/`PT_WRITE_D`).

    The signal trampoline is in libc (`u_sigtramp`), so sending a signal
    writes no code. User programs cannot clear the cache (`movec` is
    privileged): a program that writes code and runs it goes stale, as
    on any 68030 without an OS call for it.
  - The data cache is cleared (`CD`) after a device writes memory the
    CPU may have cached: the A3000 SCSI DMA read (`ahsc_dmastop`), and on
    virt the virtio completion (`vdintr`) and the Goldfish TTY's
    `READ_BUFFER`. Output needs nothing, since the data cache writes
    through. The virt device registers have no `CIIN`, which is
    acceptable only because QEMU emulates no cache.
  - `machparam.h` has `icache_clear()` and `dcache_clear()`. They set the
    clear bit with a read, or, write of `CACR`; the clear bits read as 0
    on the 68030.
  - The A3000 sets TT1 to `0x00008507` in `startup.S`: the low 16 MB, any
    function code, cache-inhibited (MC68030UM 9.7.3; TT0/TT1 work with
    translation off, also as the 68EC030's ACUs, D76). This covers chip
    RAM, Zorro II, the CIAs, the custom chips and the SDMAC. Fat Gary's
    `CIIN` does the same on the A3000, but a CPU card may not see it. TT1
    is per-board set-up; boards with an MMU table can do it there (M12).
- **Tests:**
  - `cacr` (QEMU) checks the `CACR` value after boot and that both clear
    bits were written.
  - `uae-cache` (WinUAE, data cache emulated): a user read after a
    supervisor write is stale without `WA` and fresh with it (long and
    word writes), and the instruction cache is stale after a code write
    until `CI`.
  - `uae-ttci`: TT1 with CI must keep both caches out of its range.
  - `boot-a3000` and `fault-a3000` run with both caches on, with
    WinUAE's data cache emulation on in `uae/a3000-boot.uae`; both
    pass.
- **WinUAE findings** (source at `91fade1`):
  - The data cache is emulated only with `cpu_data_cache=true` and
    `cpu_compatible`. When the UAE boot ROM is in use (ExitEmu,
    hardfiles), it also needs `uaeboard=full+indirect`. With that board,
    uaelib's ExitEmu does not work from a bare ROM, so `run.sh` stops
    WinUAE once `uae-cache` or `uae-ttci` has printed its result.
  - The data cache shows no stale reads with `mmu_model` unset, so the
    tests use `mmu_model=68030`.
  - With an MMU model, chip RAM is data-cacheable in WinUAE (by design,
    `memory.cpp` `set_memory_cacheable()`), unlike the A3000, where Fat
    Gary asserts `CIIN`.
  - WinUAE ignores the CI bit of TT0/TT1: both caches fill in the
    matched range. That is a WinUAE bug, reported with a standalone
    reproduction in `winuae-ttci-bug.md`. `uae-ttci` shows it as SKIP and
    passes once WinUAE is fixed.
  - So under WinUAE the A3000 kernel's chip RAM is data-cached. The
    screen console reads chip RAM after blitter writes, but the boot
    tests pass anyway.
- **Consequences:**
  - Real cache behaviour (Fat Gary's `CIIN`, TT1, burst fill, SCSI DMA
    into fast RAM) is checked on hardware in M18 (D97).
  - M12 (PMMU) keeps TT1 for the low 16 MB, or replaces it with CI in
    the page descriptors. The 68030's caches hold logical addresses,
    so with separate address spaces a switch to another space clears
    both caches, in place of the swap-in clear.
  - Supersedes D34.
- **Amended by D101:** the PMMU build keeps TT1 but for supervisor
  accesses only (`0x00008543`).

## D100: Interrupt priority levels: handlers nest, spl raises, callouts at level 1
- **Context:** every `spl` was IPL 7, inherited from PIC32, and `intr()`
  ran every handler at IPL 7 (D33), so console drawing, SCSI completion,
  serial input and the clock masked one another (D94). The 2.11 code
  already calls `spltty`, `splbio`, `splclock` and `splhigh` in the right
  places for a machine with levels (the PDP-11). The Amiga's Paula has
  serial transmit at 1, keyboard (CIA-A) and SCSI at 2 (PORTS), vertical
  blank and the blitter at 3, serial receive at 5 and the CIA-B clock at
  6 (EXTER); QEMU virt's Goldfish PICs put the tty at 1, virtio at 2 to 5
  and the clock RTC at 6. NetBSD amiga puts bio, tty and net at
  `IPL_VM` 4 and uses `splraise`. Choices from the owner: the PDP-11
  model, with nesting handlers and `ttyinput` called directly from the
  receive interrupt, named `spl` calls that only raise, `spltty` 5 on
  the A3000, and a check of the kernel stack's depth.
- **Decision:**
  - The map, in `machparam.h`:

    | | `splsoftclock` | `splbio` | `spltty` | `splclock` | `splhigh` |
    |---|---|---|---|---|---|
    | A3000 | 1 | 2 | 5 | 6 | 7 |
    | virt  | 1 | 5 | 5 | 6 | 7 |

    `splbio` must not be above `spltty` (an `#error`): disk completion
    wakes processes and touches the buffer cache, which tty code may
    also reach. On the A3000, `splbio` at 2 masks SCSI and the keyboard
    only, so serial input and the clock still run during buffer cache
    work. On virt, virtio spans 2 to 5, so `splbio` is 5.
  - **Handlers nest:** `intr()` raises to `spltty` before calling a
    handler below it, and leaves the handler at its own level otherwise.
    So on the A3000 serial transmit, the keyboard, SCSI and vertical
    blank run at 5, the receive interrupt at 5 and the clock at 6, which
    preempts all of them; on virt the tty and virtio run at 5.
  - **Named `spl` calls only raise** (`_splraise`), as NetBSD's
    `splraise` and 2.11's PDP-11 `spl` for code that may run at a
    higher level already. `splx` and `spl0` set the level. `splhigh`
    sets 7. `splnet()` stays a set to 0: there is no network, and
    `bootsync()` and `tsleep()` after a panic use it to let interrupts
    in.
  - **Callouts run at level 1:** `hardclock` calls `softclock()` after
    `spllowersoftclock()` (IPL 1) when it interrupted base priority, as
    2.11 does; otherwise the due callouts wait for a later tick. Both
    boards clear the tick interrupt before `hardclock`, so lowering is
    safe, and a callout raises to its own level where it needs one
    (`endtsleep` `splhigh`, `wdc_watchdog` `splbio`, the keyboard repeat
    and `bell_end` `spltty`). A callout does not run nested in another
    because the tick at level 6 sees IPL 1, not base priority.
  - **Measurement:** two read-only sysctls. `machdep.kstack_free` is the
    least free kernel stack seen at exception entry (`trap()`; bytes
    between the `struct user` and the trap frame), approximate, since
    only entries are sampled. `machdep.clock_late_max` is the longest
    the tick was taken late, in µs: on the A3000 from CIA-B timer A's
    count since its reload, which wraps past one 5 ms period; on virt
    from the RTC against the alarm time. The first tick, held off while
    `main()` boots at IPL 7, is not counted.
  - **Kept for later:** a separate interrupt stack (the 68030's master
    and interrupt stack pointers, the M bit) is evaluated in M18.
    Serial receive can still overrun on the A3000 while the screen
    console draws, since `itestart` draws at `spltty`, which masks the
    receive interrupt; that is the price of calling `ttyinput` directly.
- **Measured** on the `boot-a3000` and `userland-e2e` commands:

  | | `kstack_free` | `clock_late_max` |
  |---|---|---|
  | A3000, all at IPL 7 (before) | 1622 bytes | 4393 µs |
  | A3000, D100 | 1394 bytes | 949 µs |
  | virt, D100 | 1766 bytes | 525 µs |

  The A3000 value before is a lower bound, since a tick held off for a
  whole period reads modulo the period. Nesting costs about 230 bytes of
  kernel stack; at least 1 KB stays free.
- **Tests:**
  - `splraise` (QEMU): the named calls only raise, `splx` and `spl0`
    set, `spllowersoftclock` sets 1, and the virt map.
  - `calloutipl`: a callout runs at IPL 1.
  - `intrnest` now checks that the tick nests in a tty handler, and
    `ttyrx` that the receive handler runs at `spltty`; `vdread` that
    the disk completes at `splbio`.
  - `userland-e2e` and `boot-a3000` print both sysctls and check that at
    least 1 KB of kernel stack stayed free (`kstack ok`).
- **Consequences:**
  - The worst time the clock is masked on the A3000 drops from at least
    4.4 ms to under 1 ms in these runs; to check on hardware in M18.
  - Supersedes D33's "handlers never nest".

## D101: The M12 virtual memory plan
- **Context:** M12 brings in the 68030 PMMU model (D66, D67, D68, D70).
  `docs/porting/07-virtual-memory.md` plans it against the inherited
  2.11 kernel and the decisions made since D70: the per-board userland
  linked at the board's window (D78), the scheduler's residency and
  `swap()` count (D94), fault validation (D98), the caches and TT1 (D99)
  and interrupt levels (D100). Its open questions were put to the owner.
- **Decision:** the plan in `07-virtual-memory.md` is agreed, with these
  answers (its part E):
  - **User address:** the A3000 userland stays linked at `0x07080000`,
    and the same board tree's binaries run under both A3000 kernels.
    TT0 and TT1 match only supervisor accesses, so user addresses in the
    TT0 block's range do not clash (amends D67).
  - **TT1 supervisor-only** in the PMMU build, `0x00008543` (FC base 4,
    mask 3) in place of D99's `0x00008507`, so user programs cannot reach
    chip RAM, the CIAs or the custom chips. TT0 is `0x07008143`. The
    supervisor tables map only the u area (amends D70 and D99).
  - **User window: 8 MB** in the PMMU build, `0x07080000`-`0x07880000`;
    `MAXMEM` and `USER_DATA_END` differ by model, the no-MMU window stays
    256 KB. Tables are built only for pages in use. The A3000 disk's
    swap partition (2 MB today) grows to hold at least one full-size
    process.
  - **Swap on `sd0b`** in the PMMU build, no `md0`: the fast RAM above
    the kernel is the page pool.
  - **Growth without free pages** swaps the process out at its new size,
    as 2.11's `expand()`; calls fail only when swap is full.
  - **Page pool:** fast RAM only; chip RAM joins it in M13, mapped CI.
  - **Fast RAM beyond the TT0 block:** each further block is mapped one
    to one, cached, supervisor-only, by early termination page
    descriptors in the SRP tables (16 MB per level A descriptor, 256 KB
    per level B), so the kernel still reaches every pool page at its
    physical address. The page pool takes a list of RAM blocks from the
    board. Implemented in M13 on WinUAE Zorro III fast RAM; the list
    comes from loadbsd in M18 (D70). Zorro II RAM, under TT1's CI
    block, stays out of the pool until M18. This replaces D70's "TT1 is
    free (a second fast RAM block if one is needed)".
  - **`/dev/mem`:** identity access within the two TT blocks, `EFAULT`
    elsewhere (amends D68).
  - **`virt-pmmu`** is removed once `a3000-030` builds the real model.
  - **`u` address:** the last page below `0xFF000000` (`0xFEFFF000`),
    outside both TT blocks, mapped by SRP.
  - **2.11BSD code** (`expand()`, `sched()`, `swapin`/`swapout` in
    `docs/BSD2.11/src/sys/sys`) may be copied with its notice, asked
    case by case.
- **Consequences:** the M12 section of `02-backlog.md` is the plan's
  task list, in implementation order; it includes a task to enlarge
  the A3000 disk's swap partition. Fast RAM beyond the TT0 block and
  chip RAM in the pool are M13 tasks. The interface in
  `vmmodel.h` grows by the switch, swapping, `vm_exit`, the fault entry,
  the residency test and the u area access, each moved first into the
  no-MMU model.

## D102: The PMMU kernel starts with translation on over the window model
- **Context:** M12's first kernel step (D101) turns translation on in
  `a3000-030` before the page pool and per-process address spaces
  exist. The kernel still needs swapping, exec and fork from somewhere.
- **Decision:**
  - **Interim model:** the PMMU build keeps the no-MMU window operations
    (`vm_nommu.c`, `vm_swap.c`, now `standard` in `files.kconf`) and one
    process in core, with translation on. Each later M12 task replaces
    one operation in `pmap.c`.
  - **Mappings:** `vm_bootstrap()` (`pmap.c`, from `startup.S` before
    `main`) loads TT0 over the kernel's 16 MB fast RAM block and TT1 over
    the board's I/O block (`IO_BLOCK_START` in `machparam.h`: the low
    16 MB on the A3000, `0xFF000000` on `virt`), both supervisor only;
    SRP maps only the u page; CRP maps the 256 KB user window one to
    one; `TC` is `0x82C08660`. The tables are static, in the kernel's
    BSS, until the table allocator.
  - **`u` address:** `UADDR` comes from the model header (`0xFEFFF000`
    under the PMMU, `KERNEL_DATA_END - USIZE` without), which the kernel
    linker scripts include with `LDSCRIPT` defined. The u page's
    physical page `u_pa` is the old `u` location, below it `u0` as
    before, so the u area exchange in `swtch` and the swap are
    unchanged. The boot stack is `u_pa_end` until translation is on.
  - **RAM above the TT0 block** is not used until M13; `vm_startup()`
    clamps `physmem` and prints so, then the TC and TT values.
  - **DMA to `u`:** the SDMAC takes physical addresses, so `ahsc`
    transfers to or from a buffer in `u` (the kernel stack) are polled.
    Raw I/O to user pages needs nothing yet: the window is one to one.
  - `/dev/kmem` accepts the `u` range, for `ps` and `sysctl`.
  - `make a3000` builds `a3000-030` as well as `a3000-nommu`.
- **Consequences:** the PMMU kernel boots on WinUAE to multi-user and
  runs `boot-a3000.cmds` (test `boot-a3000-pmmu`, added now rather than
  with the `virt-pmmu` removal); user programs can no longer reach the
  kernel or the custom chips. `virt-pmmu` stays a build check until its
  removal task. D101's "no `u0`" applies once the address spaces task
  maps each process's u page.

## D103: Page pool, table allocator and swap on disk under the PMMU
- **Context:** M12's page allocator task (D101) needs the fast RAM above
  the window, which `md0` takes as swap, and tables from outside the
  kernel region.
- **Decision:**
  - **Page pool:** `sys/m68k/vm_page.c` keeps the free pages of fast RAM
    in one list threaded through each page's first word. Ranges are
    added in ascending order, whole pages only, never page 0; frees go to
    the head. Only process context uses it.
  - **Tables:** `sys/m68k/pte030.c` gives cleared 256-byte level B and C
    tables (and the 128-entry roots), 16 to a pool page, and
    `pte_enter`/`pte_find` over the D101 layout. The boot tables are
    seeded from `.bss` by `vm_bootstrap()`. Table pages never return to
    the pool.
  - **RAM blocks:** boards list their RAM through `board_ramblocks()`
    (`board.h`); `vm_startup()` adds each block, clipped to the TT0
    16 MB block, less the kernel region and the user window. On the
    A3000 that is 15616 KB.
  - **Swap on disk now:** D101's end state "swap on `sd0b`, no `md0`" is
    brought forward, since `md0` would take the pool's RAM. `a3000-030`
    swaps on `sd0b`, `virt-pmmu` on `vd0b`; `pmap.c` refuses to build
    with `md0`. The A3000 `disk.img` is extended (sparse) to its last
    partition, so WinUAE sees all three (206849 KB).
  - u areas still live in the kernel region; they come from the pool
    with the address space task.
- **Consequences:** while one process stays in core, every switch in the
  PMMU kernel swaps through SCSI; `boot-a3000-pmmu` still passes (about
  75 s). The 2 MB swap partition is enlarged with the window task. Tests
  `pagepool` and `ptebuild` run the pool and the tables on QEMU without
  the PMMU.

## D104: Per-process u page and user root, resident while swapped out
- **Context:** M12's address space task (D101) gives each process its own
  user root and maps its u page at the fixed `u` address. The image is
  still the one window that `vm_swap.c` swaps whole, until the
  page-list swapping task.
- **Decision:**
  - **u page:** under the PMMU each process has a u page from the pool,
    and `p_addr` is always its physical address, reached through TT0.
    The u page and the tables stay in core while the image is swapped
    out, so `vm_swap.c` swaps no u (`USWAP` 0). There is no `u0`; process
    0 keeps the boot's u page and root and is never reaped. `p_daddr`
    and `p_saddr` keep their swap-block meaning until page-list swapping.
  - **User root:** one 64-entry level A table per process (CRP limit
    63, VA below 1 GB) that maps the window one to one for now. The root
    pointer is in the u area (`u_crp`).
  - **Switch:** `longjmp` at IPL 7 rewrites the SRP descriptor of `u`,
    runs `pflusha`, clears both caches (they are logical, and `u` now
    maps other memory), loads the CRP from the new u, and only then
    touches the stack.
  - **Fork and reap:** `vm_ufork()` copies u to a new page and builds the
    child's root; a pool shortage panics for now. The parent's `wait`
    frees the zombie's tables and u page (`vm_reap`). `p_addr` moved out
    of the `p_alive` union, since `p_dead` overwrites it.
  - **Userland:** a `p_flag` bit `SUCORE` (0x0040) marks a u area in
    core at `p_addr`; `ps` and `w` then read it from `/dev/mem` even when
    the process is swapped out, so one userland serves both kernels (R9).
    Under the PMMU `/dev/kmem` and `/dev/mem` accept the RAM of the TT0
    block (`KMEM_START`-`KMEM_END` in the model header), not only the
    kernel region.
  - The common code reaches these through the model macros `vm_ucur()`,
    `vm_uarea()`, `vm_reap()` and `VM_URESIDENT`.
- **Consequences:** `struct proc` and `struct user` changed, so `ps`,
  `w`, `pstat` and `fstat` must be rebuilt with the kernel.
  `boot-a3000-pmmu` passes with a u page and root per process; test
  `ptefree` covers `pte_remove`/`pte_destroy` on QEMU.

## D105: User access through `moves`, with fault recovery in the u area
- **Context:** M12 (D101, R2, R8): with separate supervisor and user roots
  the kernel reaches user memory only with `moves`, and a fault during a
  copy must return `EFAULT` instead of panicking.
- **Decision:**
  - `copyin`, `copyout`, `copyinstr`, `fubyte`, `subyte` and `suword` in
    `machdep.c` keep their user window range check in C for both models,
    then call the model primitives `vm_copyin` ... `vm_suword`. In the
    no-MMU header these are macros over plain accesses; under the PMMU
    they are `sys/m68k/copy030.S`, which sets SFC/DFC to user data (FC 1)
    and accesses user memory with `moves` only.
  - Each routine stores its recovery label in `u.u_onfault` (new, in
    `struct user`) and clears it on return; write paths run a `nop`
    first, so a pending write faults inside the routine (MC68030UM
    11.2.5.2, 3.5.4). `copyinstr` sets `*lencopied` on a fault as well.
  - `trap.c`: after the `badaddr` (`nofault`) check, a kernel bus error
    whose data fault has FC 1 and `u_onfault` set is trimmed to format 0
    and resumes there, `u_onfault` cleared. Any other kernel fault
    panics. The no-MMU kernel never sets `u_onfault`.
  - The FC_* constants move from `mmu030.h` to `frame.h`.
- **Consequences:** `struct user` grew, so `ps`, `w`, `pstat` and `fstat`
  are rebuilt with the kernel. The PMMU kernel cannot fault in a copy
  yet (the user roots map the whole window); that comes with the `vm_`
  operations task. Tests: `uae-moves` (the routines on WinUAE),
  `konfault` and `ksfault` (the `trap.c` rule on hand-built frames).

## D106: The `vm_` operations under the PMMU
- **Context:** M12 (D101, R6 to R8): with per-process roots (D104) and user
  access through `moves` (D105), exec, `brk`, the stack, fork, `vfork`,
  process 1 and `sched` must map real pages instead of the one-to-one
  window. Page-list swapping is a later task.
- **Decision:**
  - `sys/m68k/pmap.c` implements `vm_exec`, `vm_resize`, `vm_forkprep`,
    `vm_fork`, `vm_vforkreturn`, `vm_init1`, `vm_exit` and `vm_fault`.
    Data pages are mapped from `USER_DATA_START`, stack pages below
    `USER_DATA_END`, all zeroed, and at least one unmapped page always
    keeps data and stack apart, so a stack that runs into the data faults.
    Process 0, an exiting process and a `vfork` child that has handed the
    image back have an empty root, `nullroot`, which is never freed.
  - Fork copies every page of the image into a new root, allocated in
    `newproc` through `vm_forkprep` before the child exists; `vfork`
    shares the parent's root and `vm_vforkreturn` points the child at
    `nullroot`. `vm_exec` builds the new root before it gives up the old
    image (and before `endvfork`), so a failed exec returns to the caller.
    `vm_exec` now returns an error, for both models.
  - Out of pages, the operation fails cleanly for now: exec, fork and
    `brk` return `ENOMEM`, and a stack fault that cannot grow is
    `SIGSEGV`. R6's swap-out at the new size comes with page-list
    swapping.
  - `vm_fault` (from `trap.c`, user bus errors): an invalid page in the
    window between the data's end and the stack's bottom, on a data
    access, grows the stack down to it and the cycle is rerun from the
    untrimmed frame; other invalid or protected pages are `SIGSEGV`, a bus
    error with the page valid is `SIGBUS` (R8). The kernel's console line
    still says "bus error". Under the PMMU a user access to an unmapped
    address is now `SIGSEGV`, not `SIGBUS`.
  - Cache rule: every change to the current root reloads CRP (which also
    flushes the ATC) and clears both caches; copying a page through its
    physical address clears the data cache first (D99).
  - `sched` keeps the one-process rule only under `VM_ONECORE`, now a
    no-MMU property (`vm_nommu.h`); under the PMMU every image stays in
    core and finding one swapped out panics until page-list swapping.
  - The fast RAM the window used to take joins the page pool: only the
    kernel region is left out.
  - `physio` copies through a kernel buffer (`VM_PHYSBOUNCE`, chunks of
    `MAXBSIZE`, `copyin`/`copyout`) until the raw I/O task gives it
    physical pages. No character disk device calls `physio` yet, so this
    path is untested.
  - Kernel code that dereferenced user addresses directly, correct only
    with the one-to-one window, is fixed: `mount` copies its names with
    `copyinstr`, `/dev/zero` reads go through `uiomove`. `/dev/mem` reads
    of user addresses (the arguments `ps` shows) still see physical memory
    until the `/dev/mem` and `ps` tasks.
- **Consequences:** several images are in core at once, each with its own
  pages. Tests: `fault-a3000-pmmu` (new: `SIGSEGV` resumed and by default,
  a stack overflow killed, stack growth from faults, four forked images
  and a `vfork`, the break shrunk, regrown and refused, FPU state), and
  `faulttest`'s `stack`, `fork` and `brk` also run in `fault-a3000` on the
  no-MMU kernel. `boot-a3000-pmmu` expects a page pool of 15872 KB.

## D107: The 8 MB PMMU user window and 32 MB of A3000 swap
- **Context:** D101 (E3) set the PMMU user window at 8 MB,
  `0x07080000`-`0x07880000` on the A3000, and asked for an A3000 swap
  partition that holds at least one full-size process; it was 2 MB (D103).
- **Decision:**
  - `machparam.h`: `USER_DATA_SIZE` is 8 MB under `PMMU_68030`, 256 KB
    otherwise; `USER_DATA_END` and `MAXMEM` follow. Userland is built
    without a model, so it keeps the 256 KB values: its link limit stays
    the no-MMU window and the same binaries run under both A3000 kernels
    (R9). Under the PMMU only heap and stack grow past it.
  - The A3000 `disk.img` gets its own swap size, `A3000_SWAP_MBYTES` = 32
    (owner's choice): room for a few full-size processes, twice the page
    pool. The disk becomes 237569 KB. The virt `sdcard.img` keeps
    `SWAP_MBYTES` = 2 (virt swaps on `md0`; `virt-pmmu` is build-only).
- **Consequences:** a PMMU process may have up to 8 MB; two of that size
  do not fit the 15.5 MB pool together until page-list swapping, so the
  second gets `ENOMEM` (D106). `faulttest`'s `brk` asks for 16 MB to be
  refused under both models; `bigbrk` (PMMU only) takes 6 MB of heap and
  forks with it. `boot-a3000-pmmu` checks `user mem = 8192 kbytes` and
  `swap size = 32768 kbytes`. `ps` and `w` still compute the stack of a
  swapped-out process from the 256 KB window; that is part of their task.

## D108: `swap()` counts the bytes moved
- **Context:** the inherited `swap()` submits the whole count in one
  request, panics on any residual and then does `count -= count`, so its
  loop runs once and its advance of `coreaddr` and `blkno` (by the
  already zeroed count) is dead. No current driver moves less than asked,
  but page-list swapping (D101) and drivers with a transfer limit may.
- **Decision:** after each request `swap()` takes the bytes moved,
  `b_bcount - b_resid`, from the count and advances `coreaddr` by them and
  `blkno` by their blocks, then submits the rest. It panics "hard err:
  swap" on `B_ERROR`, on nothing moved, on more moved than asked, and on a
  short transfer that is not a whole number of blocks, as the next request
  could not start mid-block. Each request still waits with `idle()`
  without switching (D40).
- **Consequences:** test `swapcount` runs `swap()` over a fake device that
  moves one or three blocks a request and checks every request's address,
  block and count, and the data both ways; the old code panics on it.

## D109: Whole-process swapping through the page list
- **Context:** under the PMMU every image stayed in core and a shortage of
  pages failed the call with `ENOMEM` (D106); R6, R7 and E5 of
  `07-virtual-memory.md` ask for whole-process swapping through each
  process's page list, with growth swapping the process out at its new
  size as 2.11BSD's `expand()` does.
- **Decision:**
  - `swapout` writes the pages mapped within the process's sizes, in one
    `swap()` request per run of physically contiguous pages
    (`vm_imageout`), and frees its pages and tables; `swapin` maps fresh
    pages for the sizes and reads them (`vm_imagein`), or returns 0 when
    the pool cannot hold the image. Data and stack take whole pages on
    swap (`vm_swsize`). The u page stays resident (D104).
  - `p_daddr`/`p_saddr` keep their swap-block meaning while a process is
    swapped out, and the fixed user addresses while it is in (owner's
    choice): no new `proc` field. This amends D104's plan to replace it.
  - `sched()` under the PMMU is 2.11BSD's (`docs/BSD2.11/src/sys/sys/
    vm_sched.c` 1.2) without the text segments: if the chosen image does
    not fit, it swaps out dead wood (asleep more than `maxslp + 10` s),
    else the interruptible sleeper or stopped process with the largest
    f(size in KB, sleep time), else the oldest runnable one once the
    waiting image has been out 2 s; a vfork parent and child are never
    taken, as they share one page list. The no-MMU `VM_ONECORE` loop is
    unchanged.
  - `brk`, stack growth and exec without free pages swap the process out
    at its new size and switch (`expand()` in `pmap.c`, adapted from
    2.11BSD's `vm_proc.c` 1.2); it resumes when `sched()` brings it back
    and zeroes the grown ranges, which were not written. exec first
    checks that swap has room (`swapfits`), as it has already let the old
    image go when it swaps. A fork whose copy does not fit writes the
    child straight to swap from the parent's pages (2.11's
    `newproc`), and a vfork child that swapped itself out hands the
    parent its new page list.
  - `swapout` returns `ENOMEM` instead of panicking when swap is full;
    the callers that cannot fail (`sched()`, the fork and exec paths
    after `swapfits`, and the no-MMU kernel) still panic "out of swap
    space".
  - Copied code: `sched()`'s victim selection from 2.11BSD `vm_sched.c`
    1.2 (into `sys/kernel/vm_sched.c`, same notice), and `expand()`'s
    pattern from 2.11BSD `vm_proc.c` 1.2 (notice added in `pmap.c`),
    Copyright (c) 1986 Regents of the University of California, the
    Berkeley licence; the owner agreed. Changed: no text segments, sizes
    in bytes and KB instead of clicks, the swap through the page list.
- **Consequences:** a shortage of pages no longer fails a call, only a
  shortage of swap (E5). Tests: `faulttest`'s `swapfork` (three children
  of a 5 MB process each growing by 2 MB, more than the 15.5 MB pool) and
  `swapexec` (an exec of `swapbig.c`, 7.5 MB of bss, without free pages;
  it checks its own `ru_nswap`) in `fault-a3000-pmmu`, which also checks
  that `vmstat -s` counts swap-ins and swap-outs. `swapbig` links against
  the 8 MB window, a script `run.sh` preprocesses with `PMMU_68030`.
  Left: `ps` and `w` read a swapped-out image's arguments from the wrong
  place (their task); a process whose image is in flight on swap is
  never switched to (D40), so swapping is slow and is measured in M15;
  the residency policy is still 2.11's (the next task, D94).

## D110: The residency policy, and a 100 ms round robin
- **Context:** D94 asked for the scheduler's residency policy to be
  reworked for several images in core: with one resident image, two
  CPU-bound processes take turns on a scale of seconds. D109 gave the
  PMMU kernel 2.11BSD's `sched()`, which swaps only when an image does
  not fit. A new check, `faulttest`'s `resident`, showed CPU-bound
  processes that all fit still waiting 2 s each (three of them): 2.11BSD
  has no time slice, and its only forced switch among processes of equal
  priority is `schedcpu()`'s `++runrun` once a second.
- **Decision:**
  - The PMMU residency policy is D109's: every image that fits stays in
    core, and `sched()` swaps only on a shortage. Nothing further changes
    in `vm_sched.c`.
  - The no-MMU kernels keep the one-image rule and its ages (out 2 s, in
    1 s) unchanged (owner's choice): the 256 KB window holds one image,
    and every turn copies both images and u areas, so the cost is
    measured in M15 before any tuning.
  - `roundrobin()` from 4.4BSD-Lite2 `sys/kern/kern_synch.c` 8.9
    (Copyright 1982-1993 The Regents of the University of California,
    4-clause BSD licence, notice kept in `kern_synch.c`; the owner
    agreed) sets `runrun` every `hz / 10`, 100 ms; `init_main()` starts
    it after `schedcpu()`. Changed: `need_resched()` is `++runrun`. The
    preempted process has the worse priority from the ticks it ran, so
    `swtch()` takes another. Under the no-MMU kernels it changes nothing
    in practice, as `swtch()` runs only processes in core.
- **Consequences:** test `resident` (PMMU only, in `fault-a3000-pmmu`):
  three CPU-bound children for 3 s, none off the CPU for 1.5 s or more.
  Measured worst gap 600 ms with the round robin, 2000 ms without it, and
  2010 ms on the no-MMU kernel (which is why the check is PMMU only). A
  CPU-bound process is preempted ten times a second, each switch
  clearing both caches and the user ATC entries (D99); M15 measures it.
