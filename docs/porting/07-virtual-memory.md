# M12 virtual memory: architecture plan

The architecture plan for M12, the 68030 PMMU memory model (`02-backlog.md`), before
implementation starts. Status: agreed (2026-12-31), recorded as D101. Part A holds
the requirements, part B the impact on the inherited 2.11 kernel, part C how the
no-MMU and PMMU builds are kept apart, part D the architecture diagrams, part E the
resolved questions and part F the pieces and tests. The tasks are the M12 section
of `02-backlog.md`.

The plan builds on the M8 study (`05-memory-model.md`) and the decisions behind it:
D66 (several processes in memory with the PMMU, keep a no-MMU build), D67 (separate
supervisor and user roots), D68 and D69 (one codebase, the model chosen at
configuration time, a build directory per board, CPU and model) and D70 (kernel
through TT0, 4 KB pages, copying fork). Later decisions that touch it: D78 (per-board
userland), D94 (scheduler residency, `swap()`'s count), D98 (fault validation),
D99 (caches, TT1 on the A3000) and D100 (interrupt levels, kernel stack depth).

## A. Agreed requirements

Requirements marked *new* were added by this plan and agreed with part E (D101).

### R1 Two memory models from one tree (D66, D68, D69)
- `MMU_NONE`, today's model: one user image in core at a fixed window, swapped
  whole. It stays the build for QEMU `virt`, `make check`, the 68EC030 and any
  machine where the PMMU is not wanted, and keeps passing `make check`.
- `PMMU_68030`: several processes in memory, each in its own pages, mapped by its
  own translation tables at the same user addresses.
- The model is a kconfig option; `sys/include/vmmodel.h` is the only file that
  tests it. Model files are selected in `files.kconf`.
- The first PMMU board is the A3000 (`sys/m68k/a3000-030`), tested on WinUAE, which
  emulates the 68030 MMU (22-entry ATC, TT0/TT1, `ptest`, `pflush` by function
  code; `docs/winuae/cpummu30.cpp`). QEMU's 68030 has no PMMU (D25).

### R2 Separate supervisor and user spaces (D67)
- `TC.SRE` set: the kernel runs on SRP, each process on CRP.
- The kernel reaches user memory only through the user access routines
  (`copyin`, `copyout`, `copyinstr`, `fu*`/`su*`, `uiomove` by `uio_segflg`), with
  `moves` and fault recovery. The M8 work already routes every kernel user access
  through them (05, "The current model behind the interface").

### R3 The kernel's own mapping (D70, D99)
- TT0 maps the 16 MB fast RAM block holding the kernel, supervisor only, cached.
  The kernel stays linked at its physical address (`KERNEL_DATA_START`,
  `0x07000000` on the A3000), as in the no-MMU build of the board.
- Every page the page allocator hands out is reachable by the kernel at its
  physical address: zeroing, the fork copy, swap I/O and DMA need no temporary
  kernel mappings.
- *New:* fast RAM beyond the 16 MB TT0 block. A TT register maps one
  power-of-two block by its address mask, so it cannot follow an arbitrary RAM
  layout (A3000 motherboard RAM at `0x07000000`, CPU card RAM from `0x08000000`,
  Zorro III RAM from `0x10000000` or `0x40000000`). Each further fast RAM block
  is instead mapped one to one, cached, supervisor-only, in the SRP tables with
  early termination page descriptors (MC68030UM 9.5.3.1): one level A
  descriptor per 16 MB, level B descriptors (256 KB) for a partial block. The
  kernel still reaches every pool page at its physical address, so nothing
  above changes; such accesses take ATC entries that TT0 accesses do not,
  measured in M15. The page pool takes a list of RAM blocks from the board, not
  one block, and `/dev/mem` covers these blocks too. Zorro II RAM lies in TT1's
  cache-inhibited low 16 MB and stays out of the pool until M18. Implemented and
  tested in M13 (WinUAE Zorro III fast RAM); the kernel takes the list from
  loadbsd in M18 (D70).
- *New:* TT1 keeps the low 16 MB (chip RAM, CIAs, custom chips, ROM)
  cache-inhibited as D99 set it, but for supervisor accesses only in the PMMU
  build (see E2). The supervisor tables then map only the u area.

### R4 Pages and tables (D70)
- 4 KB pages, short-format three-level tables, TC widths 8/6/6/12 with the CRP
  limit trimming the root. The page size is a build-time constant so 8 KB pages
  (7/6/6/13) can be measured in M15.
- The PMMU user window is 8 MB (E3); tables are built only for the pages in use,
  so a small process (one level B table, a level C table for text and data and one
  for the stack) needs about 1 KB of tables. Tables are
  carved from pages by a small table allocator, not one page per table.
- The process's level C tables are its page list: swapping, fork and exit walk
  them. No per-page metadata (`vm_page`) and no reverse mappings.

### R5 Physical pages (D70)
- Free lists threaded through the free pages; fast RAM before chip RAM.
- The pool is the fast RAM above the kernel's `_end`. In M13 the chip RAM below
  what `chipmem_alloc` has taken at boot joins it, last (the console allocates its
  largest bitmap at `amifb` init; E6). Page tables and u areas come from the pool, not from the
  kernel region.

### R6 Processes (D66, D70)
- `fork` copies the image at once; `vfork` hands the address space to the child
  and back. Copy-on-write is optional, after the M15 measurements.
- One u area page per process, mapped by the supervisor tables at the fixed `u`
  address at each switch, replacing the `u`/`u0` exchange. Its kernel stack moves
  with it, as on the PDP-11.
- Context switch: load CRP, flush the user ATC entries, clear both caches (the
  68030 caches are logical, D99), map the u area.
- *New:* growth (`brk`, stack) that finds no free pages swaps the process out
  at its new size and lets `sched` bring it back, as 2.11's `expand()` does, so a
  shortage of memory never fails a call, only a shortage of swap (see E5).
  Until then a shortage fails the call with `ENOMEM` (D106).

### R7 Swapping (D70, D94)
- Whole-process swapping through the page list, when memory runs out, to the
  disk's swap partition `sd0b` (E4).
- `sched()` loses the one-process rule in the PMMU model; it becomes the no-MMU
  model's `VM_ONECORE` (D68). Its residency policy is reworked for several
  resident images (D94), and `swap()` counts the bytes actually moved before a
  transfer is split (D94, D40).

### R8 Faults and user access
- Page faults arrive as bus error frames (formats A and B, validated in M11, D98).
  `ptestr` on the fault address tells an invalid page from a write-protected one
  and from a bus error with the page valid.
- A fault below the stack within the window grows the stack; any other user fault
  is `SIGSEGV` (invalid, protected) or `SIGBUS` (bus error), as today.
- A fault inside a user access routine returns `EFAULT` through a recovery
  pointer in the u area (`u_onfault`, only for user data space, FC 1); any other
  kernel fault panics (D105).

### R9 Same userland for both A3000 builds (D78)
- *New:* the A3000 board tree's binaries, linked at the board's window
  (`0x07080000`), run unchanged under both A3000 kernels (see E1). No new a.out
  format: text stays `OMAGIC`, all user pages are read-write. Shared text needs
  `NMAGIC` and is optional (backlog).

### R10 Raw I/O and devices
- `physio` splits transfers at page boundaries and gives the driver physical
  addresses (the A3000 SDMAC); bounce buffers for controllers that cannot reach
  the page (moved from M10).
- `/dev/mem` has a PMMU implementation, identity access within the TT blocks
  (E7); `/dev/kmem` stays kernel addresses.

### R11 Validation and measurement
- Every piece has a single-purpose test (D62): WinUAE ROM tests for the MMU
  primitives and fault decoding, the A3000 PMMU kernel booted to a root shell on
  WinUAE, and hand-built frames on QEMU where the code runs without an MMU.
- M15 compares context switch and fork cost and kernel size against the no-MMU
  build; the hardware check is in M18 (D97).

## B. Impact on the inherited 2.11 kernel architecture

2.11BSD on the PDP-11 had an MMU: segmentation registers loaded by `sureg()` from
`estabur()`, a core map (`malloc(coremap, ...)` in 64-byte clicks), shared text
(`vm_text.c`, `xalloc`), and `expand()` (`vm_proc.c`) swapping a process out to grow
it. RetroBSD
stripped that for PIC32. The PMMU model brings back the same shape (whole processes,
the u area at a fixed address, swap when memory runs out) with pages instead of
segments. `docs/BSD2.11` is the reference; code may be copied from it, asked case by case
(E10).

| Area | Files | Today (no-MMU) | PMMU model |
|---|---|---|---|
| Address fields | `proc.h` | `p_addr`, `p_daddr`, `p_saddr` hold a memory address when loaded and a swap block when not | A handle `p_vm` (the process's tables and page list) and a separate swap address; `p_daddr`/`p_saddr` become the fixed user addresses or go |
| u area | `user.h`, `kernel.ld`, `locore.S` | Fixed `u`, the running process; `u0` the swapped-in one; exchanged by copying | One page per process, mapped at `u` by SRP; `u0` goes; `p_addr` is the u page's physical (kernel) address |
| Switch | `kern_synch.c` `swtch`, `locore.S` `setjmp`/`longjmp` | `longjmp(p_addr, ...)` with the `u`/`u0` exchange | A model operation: save, map the new u page, load CRP, flush ATC and caches, resume |
| Scheduler | `vm_sched.c` | One non-system process in core | Several, as memory allows; rule kept as `VM_ONECORE` for no-MMU; residency policy (D94) |
| Swap | `vm_swap.c`, `vm_swp.c` | One contiguous transfer each for data, stack and u | Through the page list, in runs of contiguous pages; byte count fixed (D94) |
| Fork, exec, brk | `kern_fork.c`, `exec_*.c`, `kern_mman.c` | Already behind `vm_fork`, `vm_exec`, `vm_resize`, `vm_init1` (M8) | Allocate, map, zero and copy pages; `obreak` stops using `p_daddr` |
| Exit | `kern_exit.c` | Nothing to free | New operation `vm_exit`: free pages and tables; the u page is freed when the zombie is reaped |
| Faults | `trap.c` | Stack growth by an explicit `sp` check; user bus error is `SIGBUS` | Page fault decoding, stack growth on fault, `EFAULT` recovery for user access |
| Signals | `signal.c` `sendsig` | Checks the frame against `p_daddr + u_dsize` | The same check against the fixed data start; frame written with `copyout` |
| Core dumps | `kern_sig.c` `core` | Writes `u` and the window through `rdwri` (user space) | Unchanged: `rdwri` with `UIO_USERSPACE` goes through the user access routines |
| `ps` | `kern_sysctl.c` `fill_from_u` | Reads `u` at `p_addr` when loaded, else from swap at `p_addr` | Through the handle: the u page when loaded, the swap address when not |
| `ptrace` | `sys_process.c` | Runs in the traced process; `copyin`/`copyout` | Unchanged |
| Raw I/O | `vm_swp.c` `physio`, `vslock` | Range check, the window is physical | Wire pages, split at page boundaries, physical addresses, bounce |
| `/dev/mem` | `sys/m68k/mem.c` | Identity access with bounds | Identity access within the TT blocks (E7) |
| Start-up | `startup.S`, `machdep.c`, board | Caches, TT1, `physmem` from loadbsd | TT0, TT1, SRP and TC on; page pool from the board's memory map |

What does not change: the a.out loader's checks of the layout, `namei`, `uiomove`
(it already takes the segment), the buffer cache, the file system, the drivers that
do not DMA user buffers, the tty code, and the FPU handling.

## C. Build type separation: no-MMU against MMU builds

- **Configurations.** Each board, CPU and model pair has its own build directory
  (D69): `a3000-nommu` (`MMU_NONE`, the bring-up and `boot-a3000` kernel) and
  `a3000-030` (`PMMU_68030`, build-only today), `virt-nommu` (QEMU, `make check`)
  and `virt-pmmu` (build-only, removed once `a3000-030` is real, E8).
- **Selection.** `files.kconf` picks `vm_nommu.c` or the PMMU files by option;
  `vmmodel.h` includes `vm_nommu.h` or `pmap.h` and declares the operations. Kernel
  `.c` files, model headers and `machparam.h` test no model (D68).
- **The interface grows** by the operations M8 left out (05, "Not yet behind the
  interface"): the switch, `swapin`/`swapout`, `vm_exit`, the fault entry, the
  residency test for `sched`, `fill_from_u`'s u access and `/dev/mem`. The no-MMU
  model implements each as today's code, moved; its kernel size is compared before
  and after, as in M8.
- **Linker script.** The PMMU kernel places `u` outside the TT0 block and has no
  `u0`. `kernel.ld` gets the `u` address from the model header, so the model
  conditional stays in `vmmodel.h` (cpp already runs over `kernel.ld`, D73).
- **Userland.** One board tree per board (D78), shared by its builds (R9). The
  window constants stay in `machparam.h`; `MAXMEM` and `USER_DATA_END` differ by
  model (256 KB no-MMU, 8 MB PMMU, E3).
- **Make targets.** `make a3000` builds the board tree and both A3000 kernels;
  `mkbootdisk.sh` takes either `kernel.img`.
- **Tests.** `make check` keeps the no-MMU tests on QEMU; `kernel-a3000-pmmu`
  becomes a boot test on WinUAE (part F).

## D. Architecture diagrams

How each access is translated on the A3000 PMMU build. Supervisor accesses (function
codes 5 and 6, and `moves` with them) meet TT0 and TT1 first; user accesses (1 and 2,
and `moves` with SFC/DFC set to user data) never match them.

```mermaid
flowchart LR
    subgraph CPU["68030, TC.SRE = 1"]
        S["Supervisor access<br/>FC 5/6"]
        U["User access<br/>FC 1/2, or moves"]
    end
    S --> TT0{"TT0<br/>0x07xxxxxx, FC 4-7"}
    S --> TT1{"TT1<br/>0x00xxxxxx, FC 4-7, CI"}
    S --> SRP["SRP tables<br/>u page only"]
    U --> CRP["CRP tables<br/>this process<br/>8/6/6/12"]
    TT0 --> FAST["Fast RAM 16 MB<br/>kernel, page pool, u pages, tables"]
    TT1 --> CHIP["Chip RAM, CIAs,<br/>custom chips, ROM"]
    SRP --> FAST
    CRP --> FAST
    CRP --> CHIPP["Chip RAM pages<br/>(pool, last, M13), CI"]
    CHIPP -.-> CHIP
```

How the kernel reaches the model. Only `vmmodel.h` chooses; the 68030 specifics stay
below `pmap`.

```mermaid
flowchart TD
    MI["Machine-independent kernel<br/>exec, fork, exit, brk, sched, swap,<br/>physio, sysctl, trap"]
    UA["User access routines<br/>copyin, copyout, fu*, su*"]
    VMH["sys/include/vmmodel.h<br/>vm_* operations"]
    MI --> VMH
    MI --> UA
    VMH -->|MMU_NONE| NOMMU["vm_nommu.h / .c<br/>window, u/u0, one in core"]
    VMH -->|PMMU_68030| PMAP["pmap.h / pmap.c<br/>address spaces, page pool,<br/>switch, faults, swap lists"]
    UA -->|MMU_NONE| BC["bcopy with range checks"]
    UA -->|PMMU_68030| MOVES["copy030.S<br/>moves, fault recovery"]
    PMAP --> MMU["mmu030.S<br/>TC, CRP, SRP, TT0/1,<br/>pflush, ptestr"]
    PMAP --> PAGES["Page pool<br/>free lists, fast RAM<br/>(chip RAM in M13)"]
    PMAP --> BOARD["Board memory map<br/>machparam.h, board.c"]
```

## E. Resolved questions

The owner's answers (2026-12-31), recorded in D101:

1. **The user address on the A3000: `0x07080000` in both A3000 builds.** One board
   tree, the same binaries under both kernels. D67 assumed `0x80000`; D78 linked the
   A3000 userland at the board's window. TT0 and TT1 match only supervisor
   accesses (E2), so a user window at addresses inside the TT0 block does not clash.
2. **TT1 is supervisor-only in the PMMU build** (FC base 4, mask 3: `0x00008543`
   instead of D99's `0x00008507`, which matches every function code and would let
   user programs reach chip RAM, the CIAs and the custom chips). The supervisor
   tables need no chip or I/O mappings, only the u page (amends D70). Chip RAM
   pages given to a process are mapped CI in its tables.
3. **The PMMU user window is 8 MB now**, `0x07080000`-`0x07880000`; a per-model
   `MAXMEM` and `USER_DATA_END` in `machparam.h`, the no-MMU window stays 256 KB.
   Binaries do not embed the stack top (the kernel sets `sp` at exec), so the same
   binaries run in both. Tables are built only for pages in use: a small process
   needs one level B and two level C tables whatever the window size. The
   A3000 disk's swap partition must grow to hold at least one full-size
   process and the u areas: 32 MB, `A3000_SWAP_MBYTES` (D107).
4. **Swap is on the disk's partition 2 (`sd0b`)** in the PMMU build, no `md0`: the
   fast RAM above the kernel is the page pool.
5. **Growth without free pages swaps the process out at its new size**, as 2.11's
   `expand()` does; `sched` swaps it back in when memory frees. Calls fail only
   when swap is full.
6. **The pool is fast RAM only at first**; chip RAM joins it in M13. Fewer cases
   to test first, and WinUAE ignores TT CI (D99), so chip RAM caching cannot be
   checked there anyway.
7. **`/dev/mem` gives identity access within the two TT blocks** and the
   further RAM blocks (R3), `EFAULT` elsewhere; BASIC's `INP`/`OUT` keep working. No temporary mappings (amends
   D68's plan).
8. **`virt-pmmu` is removed once `a3000-030` builds the real model**; `a3000-030`
   is then the PMMU build check. QEMU cannot run it and its virt memory map would
   never be tested.
9. **The fixed `u` address is the last page below `0xFF000000`**
   (`0xFEFFF000`), outside both TT blocks and mapped by SRP with one level A and
   one level B table in the supervisor tables.
10. **Code may be copied from 2.11BSD** (`docs/BSD2.11/src/sys/sys`: `expand()` in
    `vm_proc.c`, `sched()`, `swapin`/`swapout`) with its notice, asked case by
    case as CLAUDE.md requires.

## F. Pieces and where they live

| Piece | Files | kconfig | Shared or board |
|---|---|---|---|
| Model choice and operations | `sys/include/vmmodel.h` (grows: switch, swap, `vm_exit`, fault, residency, u access) | | shared |
| No-MMU model | `sys/m68k/vm_nommu.h`, `vm_nommu.c` (today's code, moved) | `MMU_NONE` | shared |
| MMU primitives: `TC`, `CRP`, `SRP`, `TT0`/`TT1`, `pflush` (all, FC, address), `ptestr`, `pmove` wrappers | `sys/m68k/mmu030.S`, `mmu030.h` | `PMMU_68030` | 68030 |
| Descriptors, tables, table allocator | `sys/m68k/pte030.h`, `pte030.c` (D103) | `PMMU_68030` | 68030 |
| Page pool | `sys/m68k/vm_page.c`, `vm_page.h` (D103) | `PMMU_68030` | shared m68k |
| Address spaces: create, destroy, map, unmap, protect, switch, fork copy, swap list | `sys/m68k/pmap.h`, `pmap.c`; the switch in `locore.S` `longjmp` (D104) | `PMMU_68030` | 68030 |
| User access with `moves` and fault recovery | `sys/m68k/copy030.S` | `PMMU_68030` | 68030 |
| Fault decoding (formats A and B, SSW, `ptestr`) and stack growth | `sys/m68k/trap.c`, `pmap.c` (`pmap_fault`) | | shared; model part in `pmap.c` |
| Start-up with translation on | `sys/m68k/startup.S`, `pmap.c` (`vm_bootstrap`: TT0, TT1, SRP tables with the u page and further RAM blocks, TC; D102) | | shared; TT values from the board |
| Board memory map: the list of RAM blocks (`board_ramblocks`, D103), chip RAM, TT values | `sys/m68k/machparam.h` (the board's part), `a3000/board.c` | | board |
| Kernel layout: `u` outside TT0, no `u0` | `sys/m68k/a3000/kernel.ld` (from the model header) | | board |
| Scheduler, swap | `sys/kernel/vm_sched.c`, `vm_swap.c`, `vm_swp.c` | | shared |
| Raw I/O, bounce buffers | `sys/kernel/vm_swp.c` (`physio`), `sys/m68k/pmap.c` (`vslock`) | | shared |
| `/dev/mem` | `sys/m68k/mem.c` (per model) | | shared |
| `proc` fields, `ps`, `w`, `pstat` | `sys/include/proc.h`, `kern_sysctl.c`, `src/cmd/{ps,w,pstat}` | | shared |

### Tests (D62, single-purpose)

| Test | Where | Checks |
|---|---|---|
| `uae-mmu` | WinUAE ROM | `TC`/`SRP`/`CRP` load, translation on, a mapped page reads through, `pflush` by FC and by address |
| `uae-mmutt` | WinUAE ROM | TT0 and TT1 limited to supervisor FCs: user accesses miss them (E2) |
| `uae-mmufault` | WinUAE ROM | Invalid and write-protected pages give format A/B frames; `ptestr` tells them apart; data and instruction faults |
| `uae-moves` | WinUAE ROM | `copyin`/`copyout` through `moves` and the `EFAULT` recovery (exists, D105) |
| `konfault`, `ksfault` | QEMU, hand-built frames | `trap.c` resumes a kernel FC 1 fault at `u_onfault`; an FC 5 fault still panics (exist, D105) |
| `pagepool` | QEMU, no MMU needed | The page pool: allocation order, free, exhaustion (exists) |
| `ptebuild` | QEMU, no MMU needed | Tables built for a given layout match hand-computed descriptors (exists) |
| `ptefree` | QEMU, no MMU needed | Unmapping a page and freeing a root's tables (exists, D104) |
| `kernel-a3000-pmmu` | build | `a3000-030` builds (exists) |
| `boot-a3000-pmmu` | WinUAE | The PMMU kernel boots to multi-user and runs `boot-a3000.cmds` (exists, D102) |
| `fault-a3000-pmmu` | WinUAE | `faulttest` on the PMMU kernel: `SIGSEGV`, stack growth and overflow, several forked images in core, `vfork`, `brk` (exists, D106) |
