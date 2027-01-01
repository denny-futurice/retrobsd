# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Current work: 68030 port (branch `retrobsd-68k`)

This fork is porting RetroBSD to the Motorola 68030, first on QEMU `virt`. Read
[docs/porting/](docs/porting/README.md) first: the assessment, the milestone backlog
(`02-backlog.md`) and the decision record (`03-decisions.md`) are the source of truth.

- **PIC32 is abandoned** (D11) and its code, build and docs were removed in milestone M6 (D54).
  The native compiler and binutils sources in `src/cmd` still target MIPS and are kept, unbuilt,
  until M17 (D55). Do not add code for more than one target.
- **Toolchain:** vanilla GCC from Debian, `m68k-linux-gnu-gcc`, used freestanding (no libc for the
  kernel, RetroBSD's own libc for userland). Flags verified in D10:
  `-mcpu=68030 -m68881 -ffreestanding -nostdlib -nostdinc -fno-pic -fno-pie
  -fno-stack-protector -std=gnu99`. Hardware FPU is mandatory (D12): no soft float. Only the
  64-bit integer helpers come from `src/libc/runtime/`.
- **Memory models (D66):** the current no-MMU model (fixed user region, whole-process swapping as
  on PIC32) stays as the no-MMU build for QEMU and MMU-less hardware; several processes in memory
  come with the 68030 PMMU (M12, tested on WinUAE), with separate supervisor and user roots (D67).
  The model is a kconfig option, `MMU_NONE` or `PMMU_68030` (D68); a board can have several
  build configurations, one directory per board, CPU and model (D69). Target is big-endian.
- **Bring-up platform (D63):** WinUAE, first board the Amiga 3000 (Fat Gary, Ramsey, SDMAC and
  WD33C93 SCSI, RF5C01 clock); an A1200 with a full 68030 and Gayle IDE is a later second board.
  The Atari TT030 is deferred with Hatari (D61). Keep board code per-board in `sys/m68k/<board>/`
  so later boards fit (D64).
- **Out of scope:** board hardware beyond the A3000 until M18 (D64), and native on-target
  compilers/tools (`as`, `ld`, `cc`, `adb`, `aout`, `ccom`, `lcc`, `smlrc`, ...) until the M17
  native compiler tasks (D55).
- **QEMU limits (D25):** QEMU's 68030 has no bus/address errors, FPU exceptions, `fsave`/`frestore`
  or PMMU. Write that code against the Motorola manuals and test it with hand-built frames; real
  validation is M11 on WinUAE's A3000 (D63); checks on physical hardware wait in M18's
  first section until the owner's hardware is reachable (D97). Only stock WinUAE is evaluated
  (D61, results in `docs/porting/04-emulators.md`); Hatari and the TT030 are deferred. Debug it with
  `gdb-multiarch` (`set architecture m68k:68030`, `set endian big`) on its GDB stub. Its CPU
  tests are in `make check` (D62); do not integrate other emulators.
- **Test:** `make check` (runs `sh docs/porting/smoke/run.sh`) runs the single-purpose smoke tests
  (toolchain/boot, FPU, the kernel `startup.S`, `machdep.c`, trap handling, the clock, system calls and
  a whole-kernel build and boot, builds of the PMMU configuration `virt-pmmu` and the A3000 configurations `a3000-nommu` and `a3000-030`, the SCSI layer and disk driver on a fake adapter, the PMMU model's page pool and tables, the swap transfer loop, the screen console's terminal layer `ite` over libvterm on a fake display and its keyboard layer `itekbd` with loadable keymaps, a boot from an `fsutil` root image, the libc machine layer, the full userland and root image build, an end-to-end userland test at a root shell, and BASIC `INP`/`OUT` through `/dev/mem`) on QEMU, plus host tests of `tools/fsutil`'s big-endian output, the console fonts (`fontgen`, `font`) and the CPU bitplane renderer `planar`
  (`qemu-system-m68k -M virt -cpu m68030`; the package is `qemu-system-misc`). The `uae-*` tests
  check the 68030 behaviour QEMU lacks, the console's blitter code (`uae-blit`) and the Amiga keyboard driver with keys typed through the GDB stub (`uae-kbd`, and its reset warning `uae-kbdreset`, both needing `gdb-multiarch`) and the caches with WinUAE's data cache emulation (`uae-cache`; `uae-ttci` shows WinUAE ignoring TT CI as SKIP, `docs/porting/winuae-ttci-bug.md`, D99), on a headless WinUAE, each test built as the Kickstart ROM,
  reporting on the serial port and quitting through uaelib `ExitEmu` (the cache tests are stopped
  once they report); they are skipped without
  `winuae` (D62, D71). `UAE_DEBUG=1` runs one under WinUAE's GDB stub. `boot-a3000` runs
  `make a3000` and boots the A3000 kernel through AmigaOS and loadbsd on WinUAE (D75) to
  multi-user with root on the SCSI disk `sd0a` (D85) (`boot-a3000-pmmu` does the same on the PMMU kernel `a3000-030`, D102), then runs commands at a root shell over
  WinUAE's TCP serial port (D78), including a write through the WD33C93 driver (D84), and logs
  in on the screen console with keys typed through the GDB stub (D92); it also
  needs `xdftool`, `python3` and the local A3000 Kickstart and template disk in `docs/roms` and
  `docs/disks`. `fault-a3000` boots the same way and runs `smoke/faulttest.c`'s user fault and
  FPU checks at the root shell (D98), except `fpe`: WinUAE starts the FPU exception handler at
  its second word (`docs/porting/winuae-fpu-exception-bug.md`); `uae-fpuentry` shows that as
  SKIP until WinUAE is fixed. Both run with WinUAE's data cache on. `fault-a3000-pmmu` runs them
  on the PMMU kernel, where unmapped addresses post `SIGSEGV` (D106), and swaps images larger
  than the page pool through their page lists (D109) and checks the 100 ms round robin (D110).
- **Editor/clangd:** `sys/`, `src/` and `include/compile_flags.txt` plus the top `.clangd` make
  clangd parse for m68k against the tree's headers only (see docs/porting/README.md). Keep them in
  step with the build flags.
- **Hardware manuals:** [docs/hardware/](docs/hardware/README.md) indexes the CPU and FPU
  manuals (MC68030UM, MC68000UM, M68000PRM, MC68881UM), the Amiga Hardware Reference Manual,
  Rigid Disk Block documents, WD33C93 SCSI data sheets, the Gayle, Fat Gary and Ramsey
  specifications, the Atari TT030 manuals and chip data sheets (in `pdf/atari/`), and what the
  port uses from each; `netbsd-references.md` maps the undocumented parts to NetBSD sources. They may not be redistributed (D57-D59): run
  `docs/hardware/fetch.sh` once (with `AMIGA_DEVCD` set to a mounted Amiga Developer CD for the
  HRM and RDB documents; non-public manuals are placed in `docs/hardware/pdf/` by hand), then read
  or grep `docs/hardware/pdf/<name>.txt` or `docs/hardware/amiga-*/`, and cite them by name and
  section in code that QEMU cannot test.
- **QEMU source:** `docs/qemu` is a shallow submodule at the QEMU version `make check` runs
  (`v11.1.2`, D29), for checking emulator behaviour; read it instead of fetching QEMU sources.
- **WinUAE source:** `docs/winuae` is a shallow submodule of https://github.com/tonioni/WinUAE pinned
  at `91fade1`, the build the `uae-*` tests run; read it for configuration keys and emulator
  behaviour. Local ROMs and disk images are in `docs/roms/` and `docs/disks/` (gitignored, never
  committed), next to the tracked manual-testing helpers `docs/disks/a1200.{sh,uae}`.
- Do not push to a remote unless asked.
- **BSD 2.11 source:** `docs/BSD2.11` is a submodule containing the upstream pdp11 BSD2.11 /usr/src/ tree. It can be used as a reference and copying code from it is permissable after confirming with the user. Never touch this tree itself.
- **NetBSD source:** `docs/NetBSD` is a shallow, sparse submodule of NetBSD's `netbsd-10` branch
  with only `sys/arch/amiga` and `sys/arch/m68k` (setup in docs/porting/README.md). Read it
  instead of fetching NetBSD sources; copying follows D52. Never touch this tree itself.
- **4.4BSD source:** `docs/4.4BSD` is a shallow, sparse submodule of 4.4BSD-Lite2 (unix-history-repo
  tag `BSD-4_4_Lite2`) with only `usr/src/sys` (setup in docs/porting/README.md). Read it instead
  of fetching 4.4BSD sources; copying follows D52 and D82. Never touch this tree itself.

### Working rules

- **Branches (D15):** commit locally on `retrobsd-68k`. Never push, and do not touch `master` or
  merge/rebase from `upstream`; the owner pushes. Upstream patches are cherry-picked by hand only.
- **Code layout (D13, D14, D54):** m68k code goes in `sys/m68k/`, `sys/m68k/<machine>/` and
  `src/libc/m68k/`. The MIPS native tools kept for M17 (`src/cmd/{as,ld,cc,smlrc,...}`,
  `include/smallc`, `share/examples/{smallc,asm}`) are left alone until then.
- **Reference and copied code (D52, D82):** 4.4BSD (hp300, luna68k) and NetBSD are valid
  references; NetBSD and 4.4BSD-Lite2 code may be copied to fill in an implementation, keeping its copyright notice and naming
  the source file. Always tell the user when implementation code is transferred: source, file,
  version, what was changed and the licence.
- **No Linux sources (D60):** for hardware and drivers, use NetBSD (and 4.4BSD) as the reference,
  never Linux, EmuTOS or other GPL code, so that no GPL code ends up in the tree by accident. Emulator
  source (QEMU, WinUAE, Hatari, ...) may be read to check emulator behaviour, not as a driver
  reference, and nothing is copied from it.
- **Record decisions:** a change of direction or a new technical choice gets a new numbered entry in
  `docs/porting/03-decisions.md`. Do not rewrite old entries; mark them superseded by the new one.
- **Keep the backlog honest:** tick a task in `docs/porting/02-backlog.md` only when the work exists
  (files created, test passing), not when it is merely decided.
- **Update docs with the change:** if a flag, toolchain assumption or workflow changes, update
  `docs/porting/` and this file in the same series of commits (see **Commits** for the split).
- **Verify before claiming:** run `make check` after touching the toolchain, flags or smoke tests,
  and check tool names and flags against the installed tools rather than from memory.
- **Tests do one thing each:** prefer several small single-purpose tests (see
  `docs/porting/smoke/`) over one combined test.
- **Byte order:** the target is big-endian, the original code was written for little-endian MIPS.
  Watch for byte-order assumptions in `tools/fsutil`, `tools/elf2aout` and on-disk formats.
- **Commits:** small and focused, with the trailer
  `Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>`. Split each piece of
  work so that any part can be reverted on its own:
  - implementation (`sys/`, `src/`, `tools/`, build files) in one commit;
  - documentation and tests (`docs/porting/`, smoke tests, this file) in a separate commit;
  - code removals (PIC32 code, dead features) in their own commit, never mixed with new code;
  - stub removals go in the same commit as the implementation that replaces them, so that
    every commit links.
  - every implementation commit builds and passes `make check` on its own (D94): a helper,
    its declaration and its first caller go in the same commit, and a split that would
    strand one of them is not made. The code/docs split comes second to this.
- `target.mk` and the kernel template `sys/m68k/Makefile.kconf` are
  converted to m68k GCC (D14). `tools/kconfig` accepts
  `architecture "m68k"` and reads `sys/m68k/{files,devices,Makefile}.kconf`, then the board's
  `sys/m68k/<board>/files.kconf` (D72). The common code reaches the board through
  `sys/m68k/board.h` (D72). The linker scripts
  are `src/elf32-m68k.ld` (userland, linked at `USER_DATA_START`) and `sys/m68k/virt/kernel.ld`
  (vectors at `KERNEL_DATA_START`, `u0` and the u page `u_pa` at the top of the kernel region,
  `u` at the model's `UADDR`, which is `u_pa` without an MMU); both go through
  cpp (to `src/elf32-m68k.lds`, with `-DA3000` in an A3000 board tree, and to `kernel.lds`) and take the per-board memory map from `machparam.h` (D73). The `Config` `cpu` line sets
  `-mcpu` (through `CPU` in `Makefile.kconf`) and the memory model is an option, `MMU_NONE` or
  `PMMU_68030`, checked in `sys/include/vmmodel.h` (D68, D69); `sys/m68k/virt-pmmu/` is a
  build-only PMMU configuration; the PMMU kernel `a3000-030` turns translation on at start-up
  (`vm_bootstrap` in `pmap.c`) over the no-MMU window operations until M12 replaces them (D102). The kernel builds and boots
  (`make -C sys/m68k/virt-nommu`), with root on `vd0a` and swap on the memory disk `md0` (D41);
  the A3000 builds also write `kernel.img` (vaddr 0), which loadbsd starts from a copy of the
  template disk made by `tools/mkbootdisk.sh`, never the template itself (D75); their console
  is the screen (`/dev/ttye0`, TERM `amigaterm-color`), and loadbsd `-v` (`mkbootdisk.sh -l -v`)
  copies it to Paula serial (D92);
  `elf2aout` converts big-endian m68k ELF (D39); `src/crt0.o`, `src/libc.a` and `src/libm.a` build
  (D42, the string routines are NetBSD's; FP fixes in D44, where `double` results may keep
  the 68881's extended precision, so tests store them to `volatile`). The top-level `make` builds the
  tools, kernel, userland and `sdcard.img` (D45), which boots to multi-user in QEMU; a root shell runs the core commands (D47). User programs start with `sp` at `argc` (D30).

## What this is

RetroBSD is 2.11BSD ported to small machines without an MMU — a full Unix (kernel + userland +
libc + man pages). It was written for PIC32 (128 KB of RAM); this branch runs it on the 68030.
Consequences that shape the whole tree: user programs are BSD **a.out**, not ELF; processes are
swapped whole (no demand paging); and almost every source file is historic BSD C that has been
kept working rather than modernized.

A build produces `sdcard.img` (disk image) at the top level and the kernel `unix.elf` in
`sys/m68k/virt-nommu/`.

## Build

```shell
make              # everything: tools, kernel, userland, sdcard.img — `-j` is safe
make check        # the smoke tests in docs/porting/smoke/ on QEMU
make clean        # object files in tools, src and the sys/m68k build directories
make cleanall     # also removes installed binaries in bin/ sbin/ libexec/ games/ and sdcard.img
```

Host tools: `m68k-linux-gnu-gcc`, `qemu-system-misc`, a host `gcc`, `byacc`, `bison`, `flex` and
`groff` (see docs/porting/README.md). Local overrides go in `Makefile.user` (gitignored,
`-include`d by the top Makefile) — e.g. `SDCARD` for `make installfs`.

[boot-retrobsd.sh](boot-retrobsd.sh) builds and boots `sdcard.img` in QEMU on the terminal.

### Build order (top-level Makefile)

`tools` → `kernel` (`sys/m68k/virt-nommu`) → `src` (libs then commands) → `make -C src install` → `fs`.

The install step is unusual: `DESTDIR` defaults to `TOPSRC`, so cross-compiled target binaries are
installed **back into the working tree** (`bin/`, `sbin/`, `libexec/`, `games/`, `share/`). `fsutil`
then packs those paths into `sdcard.img` according to [rootfs.manifest](rootfs.manifest). A new
program is not on the image until it is both installed and listed in the manifest.

### Build configurations

| File | Used by | Compiler |
|---|---|---|
| [target.mk](target.mk) | `src/` — userland libs and commands | `m68k-linux-gnu-gcc`, freestanding, `-Werror` |
| [sys/m68k/Makefile.kconf](sys/m68k/Makefile.kconf) | kernel | same, plus `-DKERNEL -fno-builtin -Wall -Werror` |
| [cross.mk](cross.mk) | host builds of some `src/cmd` tools | host `gcc -DCROSS` |

`-Werror` is on for both target and kernel builds, so any new warning breaks the build.

Target link recipe (repeated in nearly every `src/cmd/*/Makefile`): link against
the generated `src/elf32-m68k.lds` + `crt0.o` to `prog.elf`, dump disassembly to `prog.dis`,
then `tools/elf2aout` converts the ELF to an a.out named `prog` and the `.elf` is deleted.

## Kernel configuration (kconfig)

A board's sources live in `sys/m68k/<board>/` (currently `virt` and `a3000`), with its own
`files.kconf`; each build of it has a directory `sys/m68k/<board>-<variant>/` (`virt-nommu`,
`virt-pmmu`, `a3000-nommu`, `a3000-030`, D69, D72) with a `Config` file declaring the board, CPU, options and devices.
[tools/kconfig](tools/kconfig) reads `Config` together with
[sys/m68k/files.kconf](sys/m68k/files.kconf), the board's `files.kconf`,
[sys/m68k/devices.kconf](sys/m68k/devices.kconf) and the `Makefile.kconf` template, and generates
the build's `Makefile`, `ioconf.c` and `swapunix.c`.

**The generated `Makefile` is committed to git.** After editing a `Config`, `files.kconf` or
`devices.kconf`, regenerate it:

```shell
make -C sys/m68k/virt-nommu reconfig
```

Adding a kernel source file means adding it to `files.kconf` and regenerating — the object lists in
the machine Makefile are generated output, not hand-edited.

Kernel build products in the build directory, e.g. `sys/m68k/virt-nommu/`: `unix.elf`, `unix.bin`, `unix.dis` (annotated
disassembly), `unix.nm` (sorted symbols).

## Source layout

- `sys/kernel/` — machine-independent kernel: 2.11BSD-style `kern_*`, `ufs_*`, `vm_*`, `sys_*`,
  `tty*`, `exec_*`. `sys/include/` are the kernel headers.
- `sys/m68k/` — machine-dependent layer (`machdep.c`, `startup.S`, `trap.c`, memory disk `md.c`,
  ...) and the board interface `board.h`; `sys/m68k/virt/` holds the QEMU `virt` board
  (`board.c`, `clock.c`, Goldfish tty `gftty.c`, virtio disk `vd.c`, `kernel.ld`), and
  `sys/m68k/virt-nommu/` and `virt-pmmu/` its `Config`s and generated `Makefile`s;
  `sys/m68k/a3000/` holds the Amiga 3000 board (`board.c`, the CIA `clock.c`, Paula serial
  `ser.c`, `a3000.h`, `kernel.ld`, the SDMAC SCSI glue `ahsc.c` over the WD33C93 driver in
  `sys/m68k/scsi/`), built in `a3000-nommu/` and `a3000-030/` (D74). Its
  userland is a second build in the board tree `build/a3000` (`make a3000`,
  `tools/boardtree.sh`, D78), and its disk image `build/a3000/disk.img` is a SCSI disk whose
  partition 1 the `sdroot` service makes the root (D85); swap is on `md0` in `a3000-nommu` and on
  the disk's partition 2, `sd0b`, in `a3000-030`, whose fast RAM above the window is the page pool
  (`vm_page.c`, tables in `pte030.c`, D103) and each process has its own u page and user root
  (D104). Option `MD_ROOT`
  (`make a3000-mdroot`) can still embed an 8 MB root image as `md1`.
- `src/` — everything that runs on the target: `libc/`, `libm/`, `libcurses/`, `libtermlib/`,
  `libutil/`, `libvmf/`, `libreadline/`, plus `cmd/`, `games/`, `man/`.
- `include/` — target userland headers (`machine` is a symlink). Distinct from `sys/include/`.
- `tools/` — host programs: `kconfig`, `fsutil` (filesystem image builder/checker), `elf2aout`.
- `bin/ sbin/ libexec/ games/ etc/ share/ var/` — install destinations, largely build output.
- `docs/porting/` — the port's assessment, backlog, decisions and smoke tests.

## Adding a userland program

1. Either a single `.c` in `src/cmd/` added to the `STD` list in [src/cmd/Makefile](src/cmd/Makefile),
   or a subdirectory with its own Makefile added to `SUBDIR` there. Subdirectory Makefiles compute
   `TOPSRC = $(shell cd ../../..; pwd)` and `include $(TOPSRC)/target.mk`. Copy an existing one
   ([src/cmd/ls/Makefile](src/cmd/ls/Makefile) is a minimal example) — the elf → dis → a.out recipe
   must be repeated.
2. Add the installed path to [rootfs.manifest](rootfs.manifest), which also encodes owner, group,
   mode, and setuid bits (`fsutil --scan dir` regenerates a manifest from a directory).

Rebuild one utility without a full build: `make -C src/cmd/ls` (target libraries under `src/` must
already be built).

## Filesystem images

`tools/fsutil/fsutil` manipulates the RetroBSD (2.11BSD-style) filesystem from the host:
`--check [--fix]`, `--new --manifest=...`, `--add`, `--extract`, `--repartition=...`, `--scan`,
all with `--partition=N`. Layout in the top Makefile: partition 1 = root (`FS_MBYTES`),
2 = swap (`SWAP_MBYTES`; `A3000_SWAP_MBYTES` for the A3000 `disk.img`, D107), 3 = `/u` (`U_MBYTES`).

## Style

[.clang-format](.clang-format) — Google base, 4-space indent, 100 columns, WebKit brace style,
pointers bound right (`int *a`). Most of the tree predates it and is K&R-era BSD code; match the
surrounding file rather than reformatting it, and keep diffs to the lines being changed.
