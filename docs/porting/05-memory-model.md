# M8: what assumes the current memory model

Inventory for the first M8 task: every place in the kernel, the
userland and the tools that relies on today's memory model (D5, D41,
D46), with file and line as of commit `085ae01`. The next M8 tasks use
it to choose the interface between the kernel and a memory model.

## The current model

- One user process is in core at a time, in the fixed window
  `USER_DATA_START`-`USER_DATA_END` (`0x80000`-`0xC0000` on `virt`, 256
  KB). Every program is linked at `USER_DATA_START`, text, data and bss
  in one block, and its stack grows down from `USER_DATA_END`.
- There is no MMU. User and kernel share one physical address space, and
  the kernel reads and writes user memory by plain pointer.
- Two u areas are in core: `u` (the running process) and `u0` (process 0
  or a swap buffer), at fixed addresses below `KERNEL_DATA_END`. A
  context switch exchanges their contents.
- Processes are swapped whole: data, stack and u area go to swap
  (`md0`, the RAM above the window, D41), and `fork` makes the child by
  swapping out a copy of the parent.

## Inventory

Line numbers are those of the original inventory. The section "The
current model behind the interface" at the end of this document lists
which rows have since been routed through the interface.

### Window layout and limits

| Where | What it assumes |
|---|---|
| `sys/m68k/machparam.h:72-96` | `KERNEL_DATA_*`, `USER_DATA_START/END/SIZE`, `MAXMEM = USER_DATA_SIZE`, `stacktop`/`stackbas` at `USER_DATA_END` |
| `sys/m68k/virt/kernel.ld:22-30, 81` | The same constants again for the linker; `u` and `u0` at fixed addresses just below `KERNEL_DATA_END` (since D73 taken from `machparam.h` through cpp, per board) |
| `src/elf32-m68k.ld:14-15, 25, 61` | Every program is linked at `0x80000` and must end below `0xC0000` |
| `sys/m68k/machdep.c:135` | Without bootinfo, RAM ends at `USER_DATA_END` |
| `sys/m68k/md.c:4-18, 99-101` | The swap memory disk is the RAM from `USER_DATA_END` to `physmem` |
| `sys/kernel/init_main.c:174` | Prints `MAXMEM` as the user memory |
| `sys/kernel/kern_mman.c:21-37` | `brk` limits text + data + stack to `MAXMEM` and zeroes new heap by plain pointer at `p_daddr + u_dsize` |

### Process 1 and exec

| Where | What it assumes |
|---|---|
| `sys/kernel/init_main.c:116, 202-210` | Process 0's u area is `u`; `icode` is copied to `USER_DATA_START`, the stack ends 1 KB below `USER_DATA_END` |
| `sys/m68k/startup.S:54-64` | Process 1 starts at `USER_DATA_START` with `sp` at `USER_DATA_END` |
| `sys/kernel/exec_aout.c:57-67, 80-82` | Data at `USER_DATA_START`, stack below `USER_DATA_END`; text and data are read straight into the window (`rdwri` to the user address) |
| `sys/kernel/exec_elf.c:141-146, 192` | The same for ELF: the stack at `USER_DATA_END`, segments read into their `p_vaddr` |
| `sys/kernel/exec_subr.c:102-130` | Arguments and environment are written by plain pointer at the top of the window |
| `sys/kernel/exec_subr.c:212-227` | Exec refuses any layout but data at `USER_DATA_START` and the stack at `USER_DATA_END`, and anything over `MAXMEM` |
| `sys/kernel/exec_subr.c:240-242, 353-357, 372-373` | `p_dsize`/`p_ssize` describe the one data and one stack block; bss, heap and stack are cleared by plain pointer |

### User addresses and copies

| Where | What it assumes |
|---|---|
| `sys/m68k/machdep.c:415-435` | `baduaddr`/`baduarange`: a user address is valid if it lies in the window, whatever the process's real size |
| `sys/m68k/machdep.c:444-461` | `badkaddr`: kernel addresses are those below the window |
| `sys/m68k/machdep.c:380-390, 654-668` | `copyinstr`, `copyin` and `copyout` are a range check plus `bcopy` |
| `sys/kernel/kern_subr.c:32-35, 108-114` | `uiomove` and `uiofmove` `bcopy` to and from `iov_base` and ignore `uio_segflg`, so user and kernel buffers are the same to them |
| `sys/kernel/sys_generic.c:39, 186-215` | `readv`/`writev` check `iov_base` with `baduarange`; `ioctl` checks the argument's range and then passes the **user** pointer to the driver, which reads and writes it directly (for example `sys_generic.c:203-209`, `tty.c:421-612`, `tty_pty.c:449-467`, `subr_log.c:239-248`, `sys/m68k/vd.c:319`) |
| `sys/kernel/ufs_namei.c:212-221` | Path names are copied with `copyinstr` or `copystr`, chosen by whether the pointer is in the window or below it: user and kernel addresses must not overlap |
| `sys/kernel/ufs_syscalls.c:307-318` | `symlink` reads the user's target string byte by byte by plain pointer, checking each byte with `baduaddr` |
| `sys/kernel/vm_swp.c:105-132` | Raw I/O (`physio`) points the buffer at the user's `iov_base`, so the driver transfers into user memory directly |
| `sys/m68k/mem.c:42-47` | `/dev/mem` and `/dev/kmem` accept kernel or window addresses and copy with `uiomove`; an offset in the window reads the process in core |

### Stack growth and signals

| Where | What it assumes |
|---|---|
| `sys/m68k/trap.c:189-201` | `growstack` sizes the stack as `USER_DATA_END - sp` and fails if `sp` is below the data end |
| `sys/m68k/signal.c:55-63, 81, 135` | `sendsig` grows the stack in the same way and checks the frame against the data end; the frame is written with `copyout` |
| `sys/kernel/kern_sig.c:590-600` | A core dump writes `u`, then the data from `USER_DATA_START` and the stack ending at `USER_DATA_END` |

### Swapping, fork and the context switch

| Where | What it assumes |
|---|---|
| `sys/include/proc.h:75-79` | `p_addr`, `p_daddr`, `p_saddr` mean a core address while `SLOAD` is set and a swap block when it is clear |
| `sys/kernel/vm_swap.c:22-44` | `swapin` reads data to `USER_DATA_START`, the stack to `USER_DATA_END - p_ssize`, the u area to `u0` |
| `sys/kernel/vm_swap.c:62-101` | `swapout` writes the data, stack and u area and frees their core |
| `sys/kernel/vm_swp.c:19-43` | `swap` moves core to and from the swap device; `u0` may be the source or destination |
| `sys/kernel/vm_sched.c:51-53, 86-95` | `sched` swaps one process out before swapping the next in: "There may be only one non-system loaded process" |
| `sys/kernel/kern_fork.c:146-166, 182` | The child is made by swapping out the parent's image (`swapout` with `X_DONTFREE`), not by copying it in core; `vfork` passes the image back |
| `sys/kernel/kern_synch.c:247, 411-417, 456, 481-483` | `swtch` runs a process by `longjmp(p_addr)`; only process 0 and one user process are in core |
| `sys/m68k/locore.S:209-235` | `longjmp` to a u area that is not `u` exchanges `u` and `u0` word by word, saving and loading the FPU state |
| `sys/kernel/kern_exit.c:37-38` | Exit frees the image by setting the sizes to 0 |
| `sys/kernel/sys_process.c:82-104, 112` | `ptrace` reads and writes the traced child's memory by plain pointer (the child is in core when it serves the request) and its u area at `u` |

### Userland and tools

| Where | What it assumes |
|---|---|
| `src/cmd/ps.c:243, 294-302, 339-347` | Reads `p_addr`/`p_daddr`/`p_saddr` as core addresses or swap blocks by `SLOAD`, and finds the arguments relative to `USER_DATA_END` |
| `src/cmd/w.c:366, 412-420` | The same, through `/dev/mem` and `/dev/swap` |
| `src/cmd/pstat/pstat.c:294-296` | Prints the three addresses |
| `src/libc/m68k/sys/sbrk.c:8-9` | The break starts at `_end`; no assumption beyond `brk`'s |
| `tools/elf2aout` | None found: it converts what the linker script produced |
| `docs/porting/smoke/` | `useraddr.c`, `execstack.c`, `execclear.c`, `sigframe.c`, `sigfault.c`, `swtch.c`, `fpswtch.c`, `kstring.c` and `ttest.[ch]` use the window or `u0` addresses |

## Findings for the next M8 tasks

1. **The kernel uses user pointers as kernel pointers.** Besides
   `copyin`/`copyout`, `uiomove`, `ioctl` (the driver gets the user
   pointer), `symlink`, exec, raw I/O and `ptrace` all do this, and path
   name lookup tells user from kernel pointers by address. It works
   only while user memory is visible at the same address in supervisor
   mode. The 68030 can do that with one root pointer for both modes; a
   separate supervisor space would need all of these to change. Choosing
   between the two is for the reference study (NetBSD's
   `pmap_motorola.c`).
2. **Raw I/O and drivers that DMA need physical addresses.** `physio`
   gives the driver a user virtual address; with the PMMU that is not the
   physical address a DMA controller needs (virtio now, the SDMAC on the
   A3000).
3. **The three address fields of `proc` have two meanings.** A model with
   more than one process in core, or page tables, needs a per-process
   address space handle instead.
4. **`u` lives at one fixed address and is copied on every switch.** With
   the PMMU the u area could be mapped instead of copied; with several
   processes in core each needs its own u area or a copy as today.
5. **`fork` goes through swap.** A model with several processes in core
   could copy in core; one with the PMMU could copy on write later.
6. **The window is fixed in three places** (`machparam.h`, `kernel.ld`,
   `src/elf32-m68k.ld`), and exec rejects anything else. Process slots
   without an MMU would need relocation at load or one link address per
   slot; the PMMU keeps one link address for all.
7. **`ps`, `w` and `pstat` read kernel structures** and depend on the
   `proc` fields and the window; they change with any new model.

## Reference study

Second M8 task: how the references split the machine-independent kernel
from the memory model. Sources: 2.11BSD in `docs/BSD2.11` (patch level
500); 4.4BSD-Lite2 from the `sergev/4.4BSD-Lite2` mirror
(`usr/src/sys`); NetBSD `trunk` from `NetBSD/src`, with
`pmap_motorola.c` at revision 1.115. Line numbers are as read and may move
on NetBSD trunk.

### 2.11BSD: segmentation inside the "machine-independent" kernel

The split is incomplete: the PDP-11 segment set-up lives in
`sys/sys/kern_mman.c`, next to `brk`.

| Routine | Purpose | Where (`docs/BSD2.11/src/sys/`) |
|---|---|---|
| `estabur` | Check text, data and stack against the segment limits and `maxmem`, build the segment prototypes, call `sureg` | `sys/kern_mman.c:93-120, 156-212` |
| `sureg` | Relocate the prototypes to the process's core addresses and load the user segment registers | `sys/kern_mman.c:216-246` |
| `copyin`, `copyout`, `fubyte`, `subyte` | User access through machine code (`mfpd`/`mtpd`), not plain pointers | `pdp/mch_copy.s:27-59, 180-213` |
| `mapin`, `mapout` | Map a buffer outside the kernel's address space for a moment | `pdp/mch_xxx.s:341-351, 375-425` |
| `xalloc` | Shared text: allocate, share, swap | `sys/vm_text.c:139-216, 256-267` |
| `swapin`, `swapout`, `swap` | Whole-process swapping of text, data, stack and u area | `sys/vm_swap.c:26-76, 94-148` |
| `expand` | Grow data or stack, moving the image in core or through swap | `sys/vm_proc.c:29-108` |
| `malloc`, `malloc3`, `mfree` on `coremap` | Allocate physical memory in extents | `sys/subr_rmap.c:48-104`, `sys/vm_swap.c:33-50` |
| `newproc` | Copy the image in core if there is room, otherwise by swapping out a copy | `sys/kern_fork.c:225-273` |
| `resume` with `KDSA6` | Map the next process's u area at the fixed u address (a register load, not a copy) | `pdp/mch_xxx.s:143-153` |

RetroBSD kept the swapping, `newproc`'s swap path and the fixed u
address, but dropped the segment registers, `coremap`, `expand`,
`xalloc` and the in-core fork, and replaced `KDSA6` with copying `u`
and `u0`. Its `copyin`/`copyout` are a range check and `bcopy`.

### 4.4BSD: the `pmap` interface

`vm/pmap.h:89-118` declares the whole machine-dependent interface:

| Group | Functions |
|---|---|
| Start-up | `pmap_bootstrap`, `pmap_bootstrap_alloc`, `pmap_init` |
| Lifecycle | `pmap_create`, `pmap_pinit`, `pmap_reference`, `pmap_release`, `pmap_destroy` |
| Mappings | `pmap_enter`, `pmap_remove`, `pmap_extract`, `pmap_protect`, `pmap_page_protect`, `pmap_change_wiring`, `pmap_pageable`, `pmap_copy` |
| Physical pages | `pmap_copy_page`, `pmap_zero_page`, `pmap_clear_modify`, `pmap_clear_reference`, `pmap_is_modified`, `pmap_is_referenced` |
| Kernel | `pmap_map`, `pmap_phys_address`, `pmap_collect`, `pmap_update` |

Above it the machine-independent VM (`vm_map`, `vm_object`, `vm_fault`,
pagers) does all policy. The machine-dependent rest, on the hp300 (the
68030 example):
- **fork:** `vm_fork` calls `vmspace_fork`, wires a new u area and calls
  `cpu_fork`, which copies the kernel stack and PCB (`vm/vm_glue.c:180-221`,
  `hp300/hp300/vm_machdep.c:60-105`). The u area is wired and mapped at a
  fixed address; swapping out makes it pageable (`vm_glue.c:353-368,
  478-516`).
- **switch:** `cpu_switch` loads the new user root pointer if the pmap
  changed (`hp300/locore.s:1707-1724`, `pmap_activate`, `pmap.c:1538-1546`).
- **user access:** `copyin`/`copyout` use `moves` with a fault recovery
  handler (`hp300/locore.s:1360-1454`).
- **raw I/O:** `vslock`/`vsunlock` wire the user range; `vmapbuf` maps
  its physical pages into kernel space and `vunmapbuf` removes them
  (`vm_glue.c:159-176`, `hp300/vm_machdep.c:250-305`). A kernel mapping
  is not a DMA address.

### NetBSD: one `pmap` for the 68851, 68030, 68040 and 68060

- **Separate address spaces.** On the 68030 `TC.SRE` is set: the kernel
  runs on SRP and processes on CRP; on the 68040 the kernel uses SRP and
  processes URP (`m68k/include/pmap_motorola.h:117-167`,
  `m68k/m68k/mmu_enable.s:58-116`, `m68k/m68k/mmu_subr.s:117-153`). A
  supervisor dereference of a user address is therefore not a user access:
  `copyin`/`copyout` use `moves` with SFC/DFC set to user data and a fault
  handler (`m68k/m68k/copy.s:80-118`), and the trap code tells user-map
  faults during a copy from kernel faults (`m68k/m68k/m68k_trap.c:982-1025`).
- **Tables.** The 68851/68030 use two levels (4 KB pages: 10/10/12 bits;
  8 KB: 8/11/13); the 68040/68060 use three hardware levels (4 KB:
  7/7/6/12; 8 KB: 7/7/5/13) under the same two-level software structure.
  Both families can use either page size (`pmap_motorola.h:133-155`,
  `pte_motorola.h:76-92`).
- **PTE bits.** Valid, write-protect, used and modified agree; the 68040
  adds cache modes (copyback, write-through, non-cacheable) and
  supervisor-only. `pmap_enter` picks the 68030 cache-inhibit bit or the
  68040 mode (`pte_motorola.h:94-116`, `pmap_motorola.c:1382-1429`).
- **Where the MMU type is tested** in `pmap_motorola.c`: the table index
  macros (`:178-194`); bootstrap and init (`:421, 606-697`, which also
  choose the root loader); `pmap_pinit` (`:751`); protection and entry
  (`:1109, 1392-1418, 1502-1508`); page zero and copy (`:1894, 1953`);
  removal and bit changes (`:2167, 2319, 2364, 2522`); page-table pages
  (`:2582-2777`); cache attributes (`:2933, 2959`); static mappings
  (`:3173, 3230`). All are table layout or cache handling.
- **Root, TLB and cache.** `pmap_activate` calls `pmap_load_urp`: on the
  68030 a user ATC flush and `pmove` to CRP, on the 68040 `pflusha` and
  `movec` to URP (`pmap_motorola.c:830-854`, `mmu_subr.s:117-153`).
  `TBIA`, `TBIS`, `TBIAS`, `TBIAU`, `ICIA`, `DCIA` and `DCIS` dispatch by
  CPU (`m68k/m68k/cacheops.c`): `pflush` with function codes and CACR
  on the 68030 (`include/cacheops_30.h:34-71`), other `pflush` forms,
  `cinv` and `cpush` on the 68040 (`include/cacheops_40.h`).
- **Faults.** 68030 formats A and B: the data fault address, or the PC
  or stage B address for instruction faults, then `ptestr` to tell MMU
  from bus faults (`m68k/m68k/buserr_2030.s:66-195`). 68040 format 7:
  fault address and SSW, with a page-crossing adjustment and pending
  writebacks (`buserr_4060.s:72-130`, `m68k_trap.c:296-335, 617-634`).
  The 68040 `ptest` form was not checked.

### Interface sketch for the next tasks

A proposal for the "decide" task, not a decision: an opaque per-process
address space handle with a small set of operations, without 4.4BSD's
`vm_object`, pagers, reverse mappings, demand paging or copy-on-write,
which do not fit a 512 KB kernel region. Everything 68030 or 68040
specific (root pointers, descriptor layout, cache bits, `pmove` or
`movec`, `pflush` forms, fault frame decoding) stays inside the PMMU model.

| Operation | Current model | PMMU model |
|---|---|---|
| Create, commit at exec, destroy | Check the window, clear it, free swap | Allocate tables, map text, data and stack with protection, switch to the new image |
| Duplicate at fork | `swapout(..., X_DONTFREE)` as today | Copy the pages at once; copy-on-write later. `vfork` hands the image over explicitly |
| Resize (`brk`, stack growth) | Window and overlap checks, zero new memory | Map or unmap pages, zero them, keep the checks |
| Activate at switch | The `u`/`u0` exchange and one process in core | Load the user root, flush the user ATC, switch the u area |
| User access (`copyin`, `copyout`, `copyinstr`, `fu*`/`su*`, `uiomove` with `uio_segflg`) | Range check and `bcopy` | `moves` with a fault handler; a range check does not replace it |
| Swap in and out | Whole-process swap as today | Whole-process swap at first; paging stays inside the model |
| Pin a user buffer for I/O | Check and pin the one image; return physical spans or bounce | Fault in and wire the pages, return physical spans or bounce, keep the caches coherent |
| u area | Fixed `u`/`u0`, copied | One wired u area per process, mapped at the fixed address at switch |
| `/dev/mem` | Identity access with bounds | Map physical pages for a moment; `/dev/kmem` stays kernel addresses |

Machine-independent code that has to change to go through it: the
direct user pointer uses in the inventory (`uiomove`, `ioctl` arguments
copied into a kernel buffer as 4.4BSD does, `symlink`, `ptrace`, exec
argument copying, `namei`'s address test), raw I/O, the `proc` address
fields and `sched`'s one-process rule, `fork`'s use of swap, exec, `brk`,
stack growth and core dumps, and `ps`, `w` and `pstat`.

## Several processes in memory

Third M8 task: assessment section 6 lists two ways to keep more than one
user process in core. Since then M7 chose the A3000 under WinUAE (D63),
which has a full 68030 with its PMMU, and the `uae-pmmu` test shows
WinUAE raising a format B frame for a PMMU fault (`04-emulators.md`).

### Why

With swap on `md0` (D41) a switch between two user processes copies both
images: up to 256 KB out and 256 KB in. On a 25 MHz 68030 a `bcopy` of
that is in the order of 10-30 ms per switch, so pipelines and a shell
waiting on a child pay it on every context switch. A process that stays
in core costs only the register switch. Protection matters too: today a
user program can write the kernel and the vector table.

### Options

| | Slots without an MMU (6a) | PMMU, one table set per process (6b) |
|---|---|---|
| Link address | One per slot: relocate at load (`--emit-relocs`, relocations kept by `elf2aout`, applied in `exec`) | Unchanged, every process at `USER_DATA_START` |
| `fork` | Child shares the parent's slot and they swap against each other; only `exec` takes a free slot | Plain copy into new pages |
| Growth (`brk`, stack) | Capped by the slot, memory fragments | Pages anywhere |
| Protection | None | Between processes, and of the kernel |
| Swapping | Must swap back in to the same slot | Anywhere; whole-process swap can stay at first |
| Kernel user access | Range check plus `bcopy` per slot | `moves` with fault recovery, or a shared root (below) |
| Testing | QEMU and WinUAE | WinUAE only (QEMU's 68030 has no PMMU, D25); QEMU's 68040 has an MMU of another format |
| Hardware | Every 68030, including the 68EC030 | Full 68030 (the A3000) |
| Toolchain and userland | `elf2aout`, a.out relocations, exec loader | No change |
| Later virtual memory | A dead end: replaced, not extended | The first step of M12 |

### An intermediate PMMU model

The PMMU option can start small and grow into M12 without the slot
model's costs:
1. Give each process its own physical memory (one block of the window's
   size at first) and its own tables mapping it at `USER_DATA_START`.
   A switch loads the CPU root pointer and flushes the user ATC entries;
   `fork` copies the image; whole-process swapping stays for when memory
   runs out. Binaries, `elf2aout` and the libc do not change.
2. Then mappings per page: growth without a fixed block, protection of
   text, then the M12 tasks (page faults, demand paging, page swapping).

The kernel's own address space:
- **Kernel access to user memory (D67): separate roots.** As in NetBSD,
  `TC.SRE` is set: the kernel runs on the supervisor root pointer (SRP)
  and each process on the CPU root pointer (CRP). The kernel reaches user
  memory only with `moves` (SFC/DFC set to user data) and fault
  recovery, which demand paging needs anyway. The rejected alternative
  was a shared root (`SRE` clear, the kernel mapped into every process's
  tables), a smaller first step but one that M12 would replace.
- **The kernel mapping (D68).** With separate
  roots the user window can stay at `0x80000`: a supervisor access
  never reaches a user mapping. What is left is how the supervisor
  space is mapped:
  - The transparent translation registers (TT0, TT1) can be limited to
    supervisor accesses (FC BASE and FC MASK, `MC68030UM.txt` around line
    16777), but they never translate (logical address is physical), work
    on 16 MB blocks and have one cache-inhibit bit per block. The first
    16 MB of an Amiga holds chip RAM, the CIAs and the custom chips, so
    it must be uncached; a kernel there would run uncached.
  - The supervisor tables can map the kernel at a fixed virtual address
    onto the fastest RAM of the machine (fast RAM regions differ in speed:
    accelerator, motherboard, Zorro III) with caching per page, and
    leave one TT register for the uncached chip, CIA and custom block.
    The costs: kernel pages share the 22-entry ATC with user pages
    (TT accesses use none), the start-up code must run at its physical
    address until translation is on (check NetBSD Amiga's `locore`), and
    the no-MMU build, which runs at a physical address, may then use a
    different kernel link address.
  - NetBSD/amiga (`docs/NetBSD`, `netbsd-10`) links the kernel at
    virtual 0 (`amiga/include/param.h` `KERNBASE`, `TEXTADDR` in
    `amiga/conf/Makefile.amiga`). `loadbsd` puts it anywhere in fast
    RAM; the start-up code runs PC-relative, with `%a5` as the load
    base (`amiga/amiga/locore.s` `RELOC`, `start`). `start_c` builds
    the supervisor tables and maps chip RAM, the CIAs, the custom chips
    and Zorro II space through them (`amiga/amiga/amiga_init.c`
    `CHIPMEMADDR`, `CIAADDR`, `CUSTOMADDR`, `ZTWOROMADDR`). TT registers
    are used only on the DraCo. The 68030 `TC` is `0x82d08b00`: `SRE`,
    8 KB pages, 8-bit A and 11-bit B levels. The code that turns the MMU
    on is copied to chip RAM at its link address, so it runs at the same
    address before and after (`LMMUenable_start`).
  - Decided: as NetBSD/amiga. The PMMU kernel stays linked at 0 and is
    mapped by the supervisor tables onto the RAM the loader chose,
    cached; chip RAM and devices are mapped through the tables,
    cache-inhibited; TT0 and TT1 are not used. Superseded by D70: TT0
    maps the kernel's fast RAM block, and the kernel is linked at its
    physical address.

### Assessment (D66)

- **Slots without an MMU are discarded.** Without protection they would
  do the job, but the cost is too high for the gain: relocatable a.out
  files, a new exec loader and `fork` semantics unlike 2.11BSD's, all
  thrown away by M12. Their only extra reach is the 68EC030.
- **The PMMU model is implemented** to keep several processes in memory,
  in the intermediate form above, as the start of M12 rather than a
  separate model. Its tests run on WinUAE.
- **The current model stays as the no-MMU build**: one process in core,
  whole-process swapping. It is the configuration for QEMU `virt` (no
  PMMU on its 68030) and `make check`, and a supported build for physical
  hardware without a usable MMU (68EC030 boards and accelerators) or where
  the PMMU is not wanted. This is the case for the configuration-time
  selection in the next task.

## The current model behind the interface

Fifth M8 task (D68): the no-MMU model is unchanged, but the
machine-independent kernel now reaches user memory and the address space
only through the access routines and the `vm_` operations.

### User access

| Change | Inventory rows it addresses |
|---|---|
| `uio_segflg` tags every `uio`; `uiomove` and `uiofmove` use `copyin`/`copyout` for user space and `bcopy` for kernel space; `rdwri` takes the segment | `kern_subr.c` |
| `fubyte`, `subyte` and `suword` in `machdep.c` | exec stack setup, `symlink`, process 1 |
| `ioctl` copies the argument into a 256-byte buffer on the kernel stack and back out, as 2.11BSD and 4.4BSD do; drivers never see the user pointer | `sys_generic.c` `ioctl` and the drivers it names |
| `nameidata.ni_segflg` (4.4BSD's `NDINIT`) picks `copyinstr` or `copystr`, instead of the address | `ufs_namei.c` |
| `symlink` reads the target with `fubyte` | `ufs_syscalls.c` |
| `ptrace` `PT_READ_D`/`PT_WRITE_D` use `copyin`/`copyout` | `sys_process.c` (the u area access stays) |
| exec copies `argv`/`envp` with `copyin`, `fubyte` and `copyinstr` and fails with `EFAULT` on a bad pointer; the stack is written with `suword`/`copyout` | `exec_subr.c:102-130` |

### Address space operations

Declared in `sys/include/vmmodel.h`, the only file that will choose the
model. The no-MMU model is `sys/m68k/vm_nommu.h` and `vm_nommu.c`.

| Operation | Caller | No-MMU implementation |
|---|---|---|
| `vm_exec` | `exec_estab` | Commit the sizes and addresses, clear bss, heap and stack (moved from `exec_clear`) |
| `vm_resize` | `brk`, `growstack`, `sendsig` | `MAXMEM` check, clear data growth |
| `vm_fork`, `vm_vforkreturn` | `fork` | `swapout(X_DONTFREE)` and the `vfork` hand-over, moved from `kern_fork.c` |
| `vm_init1` | `main` (process 1) | Sizes and addresses; `icode` goes in with `copyout`, `-s` with `subyte` |
| `vslock`, `vsunlock` | `physio` | Macros: `baduarange` check, nothing to unlock |

D68 proposed macros or inline functions. Only `vslock`/`vsunlock` are
macros: the others are functions, because inline versions would need
`proc.h`, `user.h` (which has no include guard) and `exec.h` in the
model header.

Not yet behind the interface: the switch (`u`/`u0` exchange in
`locore.S`), `swapin`/`swapout` and `sched`'s one-process rule (to be
`VM_ONECORE`, M12), the `proc` address fields, core dumps, `/dev/mem`
(per model, M12), and `ps`, `w` and `pstat`.

### Size

`virt` kernel, `m68k-linux-gnu-size unix.elf`. Data (1352) and bss
(24748) did not change.

| Step | Commit | Text | Growth |
|---|---|---|---|
| Before | `7ab937b` | 90341 | |
| `uio_segflg`, `fubyte`/`subyte` | `d87c413` | 90645 | +304 |
| `ioctl` buffer | `97fb93a` | 90753 | +108 |
| `namei` tag | `b962258` | 90845 | +92 |
| exec, `symlink`, `ptrace` | `01185b9` | 91269 | +424 |
| `vm_` operations | `59ec74b` | 91465 | +196 |
| Total | | | +1124 (1.2%) |

The growth is checking and copying that the window model skipped:
`copyin`/`copyout` calls in place of `bcopy` in `uiomove`, the copy in
and out around `ioctl`, and above all exec's argument copying, where
`exec_save_args` (586 bytes), `exec_copyarg` (174) and `exec_countargs`
(78) now check every pointer. `vm_nommu.o` is 440 bytes, nearly all of
it code moved from its callers; the call overhead is the rest of its
step. The `ioctl` buffer adds 256 bytes of kernel stack during an
`ioctl`; `struct user` uses 1330 of the 4096-byte `USIZE`.
