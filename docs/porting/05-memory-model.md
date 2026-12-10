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

### Window layout and limits

| Where | What it assumes |
|---|---|
| `sys/m68k/machparam.h:72-96` | `KERNEL_DATA_*`, `USER_DATA_START/END/SIZE`, `MAXMEM = USER_DATA_SIZE`, `stacktop`/`stackbas` at `USER_DATA_END` |
| `sys/m68k/virt/kernel.ld:22-30, 81` | The same constants again for the linker; `u` and `u0` at fixed addresses just below `KERNEL_DATA_END` |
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
