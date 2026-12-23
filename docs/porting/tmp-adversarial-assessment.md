# RetroBSD on the 68030 | Port quality assessment

**The port has reached a credible interactive UNIX system on an emulated A3000. The current roadmap can deliver a better RetroBSD, but it does not yet describe a full 2.11BSD restoration.** The most consequential issue for users is the combination of one resident user image and synchronous display output at IPL 7. The most consequential issue for distribution is the mismatch between the advertised license and the components actually selected for the image.

| Goal | Assessment at the reviewed revision |
|---|---|
| Full 2.11BSD functionality | Partial. Beyond the known network and compiler work, PL500 has session, accounting, quota, recovery, terminal and application facilities without a corresponding deliverable. |
| Interactive on period hardware | Plausible for light single-process work. No defensible latency claim for a busy physical 68030. The scheduler itself can defer runnable work even with infinitely fast RAM. |
| License compliance | Good provenance in several new imports. Distribution readiness remains unproven, especially for inherited userland and binary notices. |
| Coherent AI-assisted development | Strong architecture records, narrow probes and many paired changes. A demonstrably broken intermediate revision and undocumented local practices limit reproducibility. |
| Developer experience | Good subsystem boundaries and unusually useful explanations of machine constraints. Multiple conflicting bring-up instructions and dormant interfaces raise the cost of entry. |
| Development history | Strong primary evidence in the numbered decisions. The blog needs technical corrections and dates tied to commits. |
| Emulator and hardware workflow | Substantial, repeatable emulator integration given the required local assets. Physical deployment and feedback remain open under M15. |

**Priority order.** Before distributing an image, reconcile license statements and ship the applicable materials. Before expanding VM or networking, settle the PL500 scope, the scheduler’s residency assumptions and the maximum work allowed with interrupts masked. Correct the developer entry points and blog now, while each change can still be attributed to a specific revision.

## 1. Evidence and limits

**This is a static assessment of the requested trees and their history.** I accepted the reported human end-to-end results. I did not build, boot, execute project code, fetch hardware manuals or inspect register values for correctness. “Implemented” means that a source path, its selection and its consumer are identifiable. A recorded pass is historical evidence only. A risk below is not a claim that someone observed a failure.

- [RetroBSD at d61ba3c](https://github.com/denny-futurice/retrobsd/tree/d61ba3c1415246a9f2ee2c47026f2009b7a75af0), branch `retrobsd-68k`, tip dated 16 December 2026. Paths without a prefix refer to this tree. History range is `a95be95..d61ba3c`, from the merge base with the fork's master.
- [PDP-11 reference at c2e21f4](https://github.com/denny-futurice/BSD2.11/tree/c2e21f47cb1412804dd30af4516a3164310eee17/src), identified by its README as the PL500 demonstration image extraction. Below, `P/` means `docs/BSD2.11/src/`. This establishes a reproducible baseline without assuming it is the latest distribution or that every optional source was installed.
- [Blog at b9af2cb](https://github.com/denny-futurice/locutus.fi/tree/b9af2cb731802c1b4cd9984fc617b1148b17f11b/content/posts), master. All nine RetroBSD posts are drafts dated 20 December. Personal recollections, uncommitted experiments and model attribution cannot be independently established from either tree.
- The review follows [the backlog](https://github.com/denny-futurice/retrobsd/blob/d61ba3c/docs/porting/02-backlog.md), [the decisions](https://github.com/denny-futurice/retrobsd/blob/d61ba3c/docs/porting/03-decisions.md), configuration and Makefile selection, call paths, image manifests, smoke sources and commit diffs. The crosswalk groups related tasks. It is not a proof of every driver path, an exhaustive import-origin analysis or legal certification.

## 2. Backlog and decision audit

**M0–M8 have substantial implementation evidence. M9 understates the boot work, M10 is appropriately still open, and the PMMU is intentionally nonfunctional.** A checked box often records what was true at a specific milestone. Treating every such sentence as a current specification creates false discrepancies.

| Milestone and decisions | Evidence and verdict |
|---|---|
| M0–M1 · D1–D19 | Branch, smoke harness, `target.mk`, `sys/m68k/Makefile.kconf`, `include/machine` symlink, kconfig and both linker scripts exist. GCC GNU99, freestanding code, hard FP and default alignment are real choices. Host installation and original sizing numbers are recorded results. D9 and D16 still say proposed despite D37, D46 and D73 implementing or refining them. |
| M2 · D20–D21 | The stubbed kernel and intentional stop were intermediate deliverables (`68699d2`, `e8adbea`). Their replacement by real trap and startup code explains the missing stub file. Goldfish polled I/O precedes the receive interrupt. |
| M3 · D22–D35 | `frame.h`, `locore.S`, `trap.c`, `signal.c`, `startup.S`, `virt/clock.c` and `virt/gftty.c` support the ABI, user entry, context switch, signal and clock claims. `FPU_NO_FSAVE` in virt is deliberate. Synthetic frames and isolated WinUAE probes do not close M11. D34's old M6 reference maps to M11 via D49–D51. |
| M4 · D36–D41 | `virt/vd.c`, `disklabel.c`, `md.c`, `tools/fsutil` and `tools/elf2aout` implement the storage split. Target filesystem and a.out fields are big-endian, MBR fields explicitly little-endian. D40 changes D38's sleep behavior. The default has moved from disk swap to RAM. No claim of byte compatibility with a PDP-11 disk follows. |
| M5 · D42–D48 | `src/startup-m68k`, `src/libc/m68k/{sys,gen,string}`, runtime helpers, reduced command lists and root manifest support a shell and ordinary tools. D42 explicitly substitutes fork for libc vfork. D45 is a reduced image. M14 still owns target-format data. BASIC's later device path in `963ff23` supersedes the earlier no-op stage. |
| M6 · D11, D54–D55 | Separate removal commits `edfdff2`, `3b7c332`, `80b63d9`. The annotated baseline resolves to `3e27164`. Disabled MIPS development tools are a recorded exception. M1's commented-out PIC32 program list is historical. |
| M7 · D49–D53, D56–D65 | The emulator comparison, hardware index, references and WinUAE probes exist. D61 narrows the original comparison to stock WinUAE and defers Hatari. This closes a platform choice, not a head-to-head implementation or TT030 validation. D65 explains why no new agent skill was required. |
| M8 · D66–D70 | `05-memory-model.md`, `sys/include/vmmodel.h`, `vm_nommu.c`, board Configs and `pmap.c` provide the study, model selection and build skeleton. Every substantive PMMU operation still panics. Separate roots, page allocation and copying fork are design commitments. |
| M9 · D71–D78 | Board interface, load address guard, loader register capture, CIA timing and initial embedded root are traceable. The first open task at lines 862–869 still specifies a ROM stub and kernel ExitEmu. D75 and `smoke/run.sh:853–956` instead boot AmigaOS/loadbsd and stop the emulator from the host. Split out remaining WinUAE installation guidance and retire the obsolete acceptance wording. |
| M10 storage · D79–D85 | Paula, RTC, generic SCSI, WD33C93, SDMAC and root selection are wired into the board. The checked D81 subtask at line 972 describes the earlier `sdcard.img` copy. D85 and the current harness use `build/a3000/disk.img`. Raw character disks remain deferred by D83, with no explicit delivery task. RDB and DMA bounce buffers are separately tracked. |
| M10 console · D86–D93 | Renderer, fonts, libvterm state, US keyboard, screen login, logging and mode control are connected. `ite_modeioctl` updates via reattachment and signals the foreground group on a row or column change. M10 correctly leaves reset warning and loadable national maps open. D90 moves the drawing comparison to M15. |
| M11–M13 | Fault integration, cache enablement, usable translation and table sizing remain open. A WinUAE CPU model with an MMU and a kernel that uses translation are different things. M12 must also change the scheduler’s single-resident policy. |
| M14–M15 | Data conversions, direct ELF execution, relocatable a.out and physical performance work remain open. The existence of `exec_elf.c` does not establish a selected loader. M14's heading overstates the breadth of its tasks. |
| M16–M18 | M16 ends in an estimate and go/no-go decision. M17 covers a native C path and packaging. M18 covers later hardware, including memory-map flexibility, RDB and other boards. None guarantees PL500 parity. |

**Specific documentation fixes.** The porting index still ends at D69, while D93 exists. `sys/m68k/README` points into `virt/` for Config and Makefile and describes flat drivers. `sys/m68k/a3000/README` still says the default embeds md1. `a3000-030/Config` gives the obsolete M9 reason for build-only status at the top and the correct M12 reason below. `machparam.h:81–84` names `mbresmem_size` where `smoke/uae/a3000-boot.uae:3–5` explicitly distinguishes the required `a3000mem_size`. The porting README near line 288 omits `@SCSI@` from the substitutions. The top-level README at lines 157–165 has the complete recipe. Make that the canonical manual path and annotate superseded decisions without rewriting the historical findings.

## 3. Machine-dependent code and interactive performance

**The new 68k work is well structured for bring-up. Its strongest parts are the explicit ABI contracts, board separation and independently readable driver layers. Its weakest parts are long critical sections, implicit I/O contracts and the gap between VM abstraction and scheduling policy.** I would retain the architecture and address those boundaries before further generalization.

### 3.1 Where the machine boundary holds

```mermaid
sequenceDiagram
    participant L as libc m68k stub
    participant A as locore.S
    participant T as trap.c
    participant K as sysent handler
    L->>A: trap #0, d0 number, arguments above user return PC
    A->>T: saved registers and hardware frame
    T->>T: copyin from saved USP plus 4
    T->>K: dispatch through sy_call
    K-->>T: u_error and u_rval
    alt ordinary return
        T-->>A: d0 result or errno, carry indicates failure
    else ERESTART
        T-->>A: back PC up two bytes
    else EJUSTRETURN
        T-->>A: retain restored frame
    end
    A-->>L: rte to selected user PC
```

The correspondence between `src/libc/m68k/sys/SYS.h`, `sys/m68k/locore.S` and `trap.c:196–240` is easy to review. `trap.c:22–29` checks offsets including SP, SR, the variable frame and saved FP registers. This catches layout drift at compile time. `signal.c` snapshots the FPU, enters a handler with reset FP state and filters the restored SR. The format-specific frame adjustment has one named operation, `trimframe`. Keep that discipline when M12 introduces recoverable faults. The current D26 user bus-error path deliberately discards restart information.

`board.h` and per-board `files.kconf` isolate the Goldfish and Amiga implementations. The shared display contract uses character cells and leaves bitplanes to the backend. The SCSI code similarly separates unit, bus, protocol engine and DMA glue. These are useful abstractions because the callers and alternate implementations already exist. In contrast, the VM interface still exposes fixed-address assumptions through `USER_DATA_END` in signal delivery, `p_daddr` arithmetic in `kern_mman.c` and the victim policy below.

### 3.2 The scheduler can dominate the cost of switching

```mermaid
flowchart LR
    R[Runnable process outside RAM] --> S{vm_sched.c selects victim}
    S -->|Resident still protected by policy| W[Sleep on runin]
    W --> S
    S -->|Eligible| O[swapout data, stack and u]
    O --> M[md0 copies in RAM]
    M --> I[swapin into fixed addresses]
    I --> U[Resume incoming process]
    S -->|Window empty| I
```

- **Policy.** `sys/kernel/vm_sched.c:58–126` selects the longest-out runnable process with a nice adjustment, then looks for just one loaded non-system process. A stopped or interruptibly sleeping victim can leave quickly. For a runnable victim at nice zero, the ordinary path requires the incoming age to reach two and resident age one. `kern_synch.c:schedcpu` increments these once per second and `vm_swap.c` resets them. Two competing CPU-bound users can therefore see delays on a seconds scale. This is a conditional consequence of the code, not a measured input latency or a fixed delay on each switch.
- **Copy cost.** For a full replacement, payload is outgoing data + stack + incoming data + stack + two 4 KiB u areas. At 64 KiB of data plus stack per process that is 136 KiB copied, roughly 272 KiB of reads and writes before other overhead. `md.c:85–87` avoids a physical disk but still does the copies. An ordinary kernel register switch need not do this. `vm_nommu.c:vm_fork` also materializes the child on swap while retaining the parent.
- **Capacity and failure.** `machparam.h` defaults to 512 KiB kernel space, 256 KiB user space, 25 processes and 10 buffers. More board RAM principally enlarges the RAM backing store. `vm_swap.c:70–72` panics if it cannot allocate the three swap extents. A future native compiler must fit the user window independently of free swap. M13 should distinguish a per-image limit from total process capacity.
- **Inherited maintenance trap.** `vm_swp.c:swap` submits the entire count, then does `count -= count` and advances both cursors by zero. This also exists in the base revision. It works as a one-shot transfer today. M12 page splitting would be incorrect if a maintainer simply shortened the submitted length. Represent the actual transferred count explicitly. Preserve D40’s prohibition on switching while the u area itself is in flight.

### 3.3 The display makes interrupt latency a whole-system issue

```mermaid
flowchart TD
    T[TTY output queue] --> S[itestart raises IPL to 7]
    S --> B[Drain in chunks of up to 64 bytes]
    B --> V[ite_output and libvterm state callbacks]
    V --> A[amifb]
    A --> G[Wait and launch blit per plane]
    A --> P[Wait then CPU planar fallback]
    A --> C[Ring scroll and Copper list update]
    G --> F[Cursor and display sync]
    P --> F
    C --> F
    F -->|More output| B
    F -->|Empty| X[ttyowake and restore IPL]
```

**High priority.** `machparam.h:169–172` maps tty, bio and clock priorities to the same high IPL. `cons/ite.c:731–747` drains the whole queue before restoring it. The 64-byte buffer bounds stack use, not masked time. `amiga/amiblit.c:42–47,71–96` spins on busy before issuing work. A normal four-plane glyph can require four launches. `amifb.c:fb_sync` waits again. The Copper avoids copying most of the viewport, but does not remove these waits. This can delay the CIA clock, serial receive and SCSI completions together. At the configured 200 Hz, one tick is 5 ms. Whether a particular drain exceeds that interval is unknown.

Bound the work performed under IPL 7 and separate queue ownership from display completion. Retain a synchronous early/panic console. A faster single-glyph primitive under D90 alone cannot bound the queue drain. The same issue applies to mode changes, which rebuild display and terminal state under `spltty()`.

**Failure behavior.** The 2 KiB arena in `ite.c:64–95` is deterministic and cheap. It panics on exhaustion, and `arena_free` is empty. Reattachment resets the arena. There is no evidence here of a normal escape sequence exhausting it. The separate 128-byte reentrant output queue silently drops excess bytes (`ite_output:413–416`), particularly unfortunate for nested diagnostics. Preserve a minimal fallback or at least expose truncation. The 16-byte polled keyboard queue also shifts overlapping bytes via `bcopy` at line 772. The current forward copy works in that direction, but `machdep.c:424–430` explicitly disclaims overlap. Use an operation with defined overlap semantics or a ring index.

### 3.4 Disk drivers agree, including on their edge cases

```mermaid
flowchart LR
    L[AmigaOS loadbsd] --> K[startup.S and board_startup]
    K --> H[ahsc and WD33C93 probe]
    H --> D[sdattach and capacity]
    D --> R[sdrootattach reads MBR partition 1]
    R --> M[Mount selected rootdev]
    M --> I[init and rc]
    I --> F[fsck reads static fstab]
```

- **Root identity.** `scsi/sd.c:sdrootattach` checks the partition type after opening it. This is a type-based search, not superblock validation. The first matching entry wins, with the configured fallback otherwise. D85 explicitly notes that `a3000/root/etc/fstab:3` remains `sd0a`. If root resolves to `sd1a`, `etc/rc` still calls `fsck -p` and `src/cmd/fsck/main.c:352` uses the listed device. The result can be a failed check or inspection of a different volume. Carry the selected root identity into userland or require an explicit root choice for ambiguous layouts. This is a documented operational limitation, not a missing SCSI driver.
- **Partition bounds.** `scsi/sd.c:414–423` and `virt/vd.c:183–192` read the partition size before rejecting invalid partition numbers. Their three-bit selectors represent more entries than the arrays. Normal opens reject unsupported partitions first. Move validation before lookup in both strategies. `disklabel.c:mbr_parse` also decodes start and length without knowing total media capacity. Check the extent against the whole disk when accepting a label.
- **Short transfers.** Both strategies shorten `b_bcount` at the partition end and report zero residual on success (`sddone`, `vdintr`). `vm_swp.c:physio` saves the original count and subtracts only the residual. For a 2 KiB request with 1 KiB left, that contract would credit 2 KiB. This is a latent raw-I/O integration problem. Today's block-only disk selection limits its exposure. Both tail paths also zero-pad partial sector writes, reasonable for swap-owned space but unsuitable for arbitrary updates that must preserve neighboring bytes. Resolve the common contract before enabling raw devices.
- **Scope of reuse.** The near-identical range handling in sd and vd warrants a shared calculation once corrected. Keep bus-specific completion and retry policy separate. `wd33c93.c` has explicit polling, interrupt and watchdog paths, a useful contrast with the unbounded display wait.

### 3.5 Period BSD style

**Recognizably BSD, with deliberate GNU99 dependencies.** Function definitions such as `sdattach` and `vm_resize` use a separate return-type line, leading local declarations, explicit error returns and familiar kernel vocabulary. Fixed-size storage and comments explaining frame shapes are particularly effective. The build explicitly selects GNU99. Strict C89 would be a different acceptance criterion.

| Example | Judgment |
|---|---|
| `cons/kmap_us.c:45ff` indexed initializers and `cons/ite.c:357–363` named callbacks | C99. The correspondence to scancodes and callback slots is worth keeping as a documented exception. |
| `sys/kernel/init_main.c:149–151` declares the service iterator after statements | Straightforward C89 style deviation in shared code. Move the declaration to the block head when next editing it. |
| `cons/planar.c` uses `__may_alias__`, `virt/vd.c` uses explicit alignment, `trap.c` uses inline assembly | Compiler extensions with a concrete aliasing, DMA or CPU reason. Keep them localized. |
| `cons.c` mixes `cnopen(...)` and `cnclose (...)`, inherited compressed conditionals and one-line signatures. `ite.c` mixes empty argument lists and prototypes. | Low-cost consistency improvements in touched code. Prefer explicit `(void)` for new no-argument interfaces. Avoid reformatting imported BSD or libvterm files. |
| `vm_swap.c:81–89` discusses a PDP-11 mapping register and stack removal around a counter increment | Obsolete inherited explanation. Document why the live u area belongs to the intended process instead. |

## 4. PL500 features missing from the roadmap

**The largest planning gap is the lack of a defined compatibility target.** M14 restores selected data files and addresses executable formats. M16 assesses TCP/IP and M17 targets a C development loop. Even if all three succeed, a user could still have no process accounting, quotas, native dump/restore, functioning login-name API or full-screen BSD ex environment.

I compared the PL500 kernel source families and syscall table, the command directories and their Makefiles against `sys/kernel`, `sys/m68k/devsw.c`, the board Configs, `src/cmd/Makefile`, `src/games/Makefile` and executable entries in `rootfs.manifest`. A directory, header, man page or device node alone is insufficient. The table identifies concrete omissions and partial implementations. It excludes CPU-specific equivalents such as PDP-11 overlays and does not treat the optional `new/` and `local/` collections as mandatory.

### 4.1 Kernel and userland must agree

| Priority and capability | PL500 evidence | Current behavior and missing scope |
|---|---|---|
| High · login name | `P/sys/sys/kern_prot.c:167–211` copies the name from or into `u.u_login`. Syscall slots 39 and 43 are live. | `sys/kernel/init_sysent.c:78,82` selects `nosys`. Built `src/libc/gen/getlogin.c:36–45` returns null for get and success for set. `src/cmd/login/login.c:418` therefore sees success. Restore the name inherited by processes, or explicitly expose unsupported semantics. PL500 itself notes that it lacks modern sessions. |
| High · process accounting | `P/sys/sys/kern_exit.c:78`, `kern_acct.c`, `P/sys/h/acct.h`, `P/libexec/acctd`, `P/usr.sbin/{accton,sa}`, `P/ucb/lastcomm.c` | No equivalent exit-record pipeline. CPU usage, process listings, utmp and kernel messages answer different questions. Specify the new binary record layout and the producer, daemon and readers together. |
| High · PTYs | `P/sys/sys/tty_pty.c`, `P/ucb/{script.c,window}` | `sys/kernel/tty_pty.c` exists and the manifest creates master/slave nodes at majors 8 and 9. `files.kconf:36` makes it optional and `devsw.c:199–209` substitutes empty entries without PTY_ENABLED. Neither shipping no-MMU Config selects it. Enable the facility and decide on session recording and multiplexing. M1 only established compilation. |
| High · quota enforcement | `P/sys/sys/quota_{kern,subr,sys,ufs}.c`, calls 148/149, `P/sbin/quotacheck`, `P/usr.sbin/{edquota,quotaon,repquota}`, `P/ucb/quota.c` | Both slots are `nosys` at lines 192–193. No matching kernel modules or installed administration suite. This entails allocation, ownership changes and mount lifecycle, beyond a command port. |
| High · recovery and backup | `P/sbin/{dump,restor,savecore,newfs,clri,icheck,dcheck,ncheck}`, `P/bin/disklabel` | Existing mkfs, fsck, disktool, fdisk, tar and host fsutil cover parts. Incremental filesystem backup, restore semantics and crash extraction need explicit targets. D83's raw device deferral matters. M18 RDB addresses partition discovery only. |
| Medium · local logging and IPC | `P/usr.sbin/syslogd`, `P/ucb/logger.c`, `P/sys/sys/uipc_usrreq.c` | `src/libc/gen/syslog.c` opens `_PATH_MESSAGES` for direct append. D92 adds klog/dmesg. Neither supplies daemon routing. M16 names sockets, but its minimal INET option need not include local-domain IPC or socketpair. Specify these separately. |
| Medium · vfork | `P/lib/libc/pdp/sys/vfork.s` calls the actual vfork service. | Kernel slot 66 and `kern_fork.c:vfork` exist. `include/syscall.h:77` maps libc to 2. D42 acknowledges this. M12 describes handing off the image but lacks an explicit libc transition. A number change alone would ignore the shared-stack return convention. |
| Optional historical facilities | `P/sys/sys/ingreslock.c`, `P/sys/pdp/conf.c` major 25, `P/sys/sys/tty_tb.c`, `P/sys/{netns,netimp}` | Explicitly retain or retire the Ingres lock device, tablet discipline and non-IP protocol families. Do not infer a complete DBMS from a lock driver. Their historical purpose differs from the primary interactive goal. |

### 4.2 Applications that fall between milestones

| Area | Concrete delta |
|---|---|
| Shell and editing | `P/bin/Makefile` selects csh and tcsh. The port carries `src/cmd/csh` but installs sh. PL500 `P/ucb/ex` supplies the ex/vi family. The installed `viless/vi.c` lists true undo and an ex line mode as unfinished. A familiar executable name overstates parity. |
| Development environment | M17 names compiler, assembler, linker and headers. Decide explicitly on debugger and object tools (adb, ar, nm, ranlib, size, strip), plus gcore, prof, ctags, patch, diff3, indent, mkdep and lorder. `src/cmd/{lex,m4}` are present but outside the active list, while yacc and make are selected. `P/usr.bin/Makefile` includes f77, efl and ratfor, and `P/ucb/Makefile` includes pascal. A C-only goal should state those exclusions. |
| Workstation services | PL500 at, the lpr spooler family, Berkeley Mail, biff/comsat, msgs and vacation have no matching complete installation. Cron, mail, rmail and UUCP already exist. Distinguish deferred one-shot jobs from recurring jobs and local mail from network transport. M16's examples do not commit to sendmail, named or time synchronization. |
| Document production | `P/usr.bin/{roff,tbl,eqn,neqn,refer,spell,diction}` and `P/share/{tmac,me,ms}` describe an authoring environment. Shipping formatted manual pages only solves reading. Even uninstalled commands such as csh, at, lastcomm and lpr have manual entries in `rootfs.manifest:957–1034`. |
| Games and data | M14 covers adventure, fortune, monop and RetroForth. `P/games/Makefile` also selects battlestar, rogue and sail (only a TODO in `src/games/Makefile`), plus hack, hunt, phantasia and warp. Decide on these separately. The games Makefile still says M6 for data restoration. |

**Suggested scope decision.** Track each user-visible facility as working, reduced, disabled, missing or intentionally excluded, with one upstream path and one target consumer. Prioritize login semantics, PTYs, recovery and accounting because they affect ordinary use and several later features. Distinguish guest capabilities from host substitutes. This would make “full 2.11BSD” a claim the project can substantiate.

## 5. License policy and distribution

**The source-transfer rules are much better than the release packaging. I would withhold an unconditional compliance claim.** The strongest concrete issue is that a local development image can include materials the project explicitly keeps out of Git. The review found no evidence that a specific published image contains them. This is a source and packaging assessment, not a legal opinion.

### 5.1 Distribution boundaries

1. **Development container.** The root `Dockerfile` copies the entire build context, deliberately including Git history. `.dockerignore` excludes `.git/modules`, QEMU, BSD2.11, sdcard.img and Makefile.user. It does not exclude `docs/roms`, `docs/disks/*.hdf`, `docs/hardware/pdf`, WinUAE, NetBSD or 4.4BSD. Git ignore rules are separate. A local context prepared for A3000 development can therefore put Kickstart, an AmigaOS template, local manuals and reference code into the development image's COPY layer. Cleaning later does not remove that layer. Prefer an allowlist of build inputs and pass version metadata separately. The multi-stage runtime image has a different boundary. [Docker build context rules](https://docs.docker.com/build/concepts/context/#dockerignore-files).
2. **Binary image.** `docker/Dockerfile.runtime` labels the image BSD-3-Clause and copies the kernel and compressed disk from the build stage alongside a packaged QEMU runtime. The guest manifest does not install a consolidated license bundle. `README.md:279` says BSD 2-clause, whereas `LICENSE` includes a non-endorsement clause and an unresolved `{organization}` placeholder. Correct the project-level summary with the rights holder and describe the separately licensed components. An OCI source link to a moving repository is weak evidence of a matching source distribution.
3. **Inherited GPL programs actually selected.** `src/cmd/viless/vi.c`, `pdc/pdc.y` and `virus/virus.c` declare GPL v2 or later. Their directories are selected and `rootfs.manifest:342,401–402` installs the executables. D43 discusses sre, which is currently a TODO in the command list. Record the chosen terms and provide the license and corresponding source, including applicable build inputs, through a distribution method appropriate to each release. Review the emulator package separately. Inclusion of separate executables is not itself proof of a GPL-derived kernel. See [GPLv2 sections 2–3](https://spdx.org/licenses/GPL-2.0-only.html).
4. **Notices for linked code.** Spleen and the BSD assembly have binary notice conditions. libvterm's MIT text requires retention with copies or substantial portions. Provide the notices with downloadable kernels, disks and containers, including materials outside the guest where appropriate. Source-tree preservation alone cannot show what accompanied earlier downloads. See [BSD-2-Clause](https://spdx.org/licenses/BSD-2-Clause.html) and [MIT](https://spdx.org/licenses/MIT.html).

### 5.2 Import evidence

| Source and rule | Findings |
|---|---|
| 4.4BSD-Lite2 · D52/D82 | Compared the pinned `usr/src/sys/dev/scsi` headers and `scsi_subr.c`. Original notices remain and the port names the static-probe adaptations. Include `disk.h` in the inventory as well as scsi.h and scsivar.h. The files contain separate LBL wording above the numbered Berkeley conditions. Document how the [1999 Berkeley rescission](https://www.freebsd.org/copyright/license/) applies to each text before relying on D82's blanket summary. |
| NetBSD · D42/D52 | The m68k string sources retain revision markers and notices. The documented sparse checkout omits their `common/lib/libc/arch/m68k/string` origin. `sys/m68k/asm.h` calls itself a subset of NetBSD's header but has no corresponding notice. The pinned upstream header does have one. The macro interfaces are similar and the bodies adapted. Clarify independent shim versus copied expression and preserve the original notice if transferred. This is an unresolved provenance question. |
| libvterm and fonts · D86–D87 | Version, origin, checksums or revision, local shims, generated files and conversion steps are unusually clear in `vterm/README` and `cons/fonts/README`. Keep that pattern. State explicitly that libvterm excludes screen.c and mouse.c. |
| LLVM compiler-rt · D43 | `src/libc/runtime/LICENSE.txt` and the selected helper list distinguish the runtime from imported Linux libraries. Keep the exception analysis specific to those objects. It does not settle the licensing of the rest of each executable. |
| Other references · D57–D60 and CLAUDE.md | Emulator code is for understanding behavior only. Linux and EmuTOS are excluded as driver sources. PDP-11 copying requires owner confirmation. Git can show source attribution, but cannot establish approval conversations or prove absence of all uncredited copying. Reference-only checkout and redistribution in a container are distinct actions. |

The most useful release record would tie each artifact digest to its commit, selected third-party code, applicable notices and matching source location. Include a field for the approval or independent-implementation decision when the policy requires it.

## 6. Git history, developer experience and the AI workflow

**The project has a coherent working method. The evidence is strongest when one can follow a technical choice through implementation, an observable emulator result and an explicit amendment. It is weakest at handoff and release boundaries.** The history shows how work was packaged. It cannot prove who chose each algorithm, which model produced it or how much manual review took place.

### 6.1 What the commits establish

Across the 234 commits from the fork point through the reviewed tip, 223 carry the Copilot co-author line specified by `CLAUDE.md`. There are no merge commits in that range. The trailer is a convention, not a measure of AI contribution. Human-authored exceptions are plausible. The instruction does not distinguish them.

| Evidence | Assessment |
|---|---|
| 20 October, `cf6a29e`, `50fdae8`, `522881a`, `018f5d2` | Early choices were corrected, including rejection of soft float and reopening decisions that had been counted as completed work. This is a useful record of human steering. |
| 10–12 November, `eb341f4`, `de35e77`, `68699d2`, `e8adbea` | Handover notes and a deliberately incomplete first kernel preserve development intent. The signal fix mixes source, decisions and backlog despite the later preferred split. Its commit message explains the actual compiler diagnostic. |
| 24 November to 8 December, `5ae985f`, `81243b0`, `edfdff2` through `3e27164` | A shell milestone followed by separately reviewable architecture removal and a tagged baseline. Good recovery point and separation of concerns. |
| 14–15 December, `0d6ab2e` → `8e9d0c4`, `06118df` → `cd2f27c`, `7e82396` → `3529afc` | Loader, SCSI adapter contract and controller changes each have a corresponding evidence commit. `8f13bf8` also explains the fresh-tree parallel-build ordering defect and its dependency fix. |
| 16 December, [f990d0a](https://github.com/denny-futurice/retrobsd/commit/f990d0a) → [482facc](https://github.com/denny-futurice/retrobsd/commit/482facc) → [5e2f4b7](https://github.com/denny-futurice/retrobsd/commit/5e2f4b7) | **Concrete bisectability defect.** The first changes only `sys/kernel/sys_inode.c` and calls `cndev()`. At that revision the call is its only occurrence under sys. The following itemode commit supplies the prototype in `systm.h` and definition in `cons.c`. The middle change cannot be independently reverted without stranding the call. HEAD has both. Keep a helper, declaration and first caller together even when separating documentation. |

The most valuable rule is that each implementation revision stands alone. The code/docs split is secondary. A small decision footer linking the implementation and evidence commits would help reconstruct a milestone without reading unrelated changes. Avoid inferring model performance from commit counts or assigning an external co-author based only on the tool named in a draft.

### 6.2 What an emulator result means

```mermaid
flowchart TD
    Q[QEMU virt] --> A[Freestanding ABI and synthetic frames]
    Q --> B[Kernel and userland on vd]
    W[WinUAE] --> C[Standalone ROM probes]
    W --> D[Kickstart and AmigaOS loadbsd]
    C --> E[Serial result and ExitEmu]
    D --> F[Serial login and GDB keyboard input]
    F --> G[Guest output and host disk comparison]
    P[PMMU Config builds] --> H[Stub presence only]
    R[Physical A3000] -. M15 open .-> I[Board timing and operator feedback]
```

- D25/D28 are grounded in the pinned QEMU source. `docs/qemu/target/m68k/translate.c:5359–5387` gates FSAVE/FRESTORE on the 68040 feature and otherwise dispatches undefined. The port's virt register-only path is justified. The WinUAE monitor actually implements `exception-mask` (`docs/winuae/gdb_monitor.cpp:369`). The use of existing GDB and serial interfaces makes faults inspectable by humans and agents alike.
- `smoke/run.sh:333–380` checks for the PMMU stub's panic text in build products. A green result here positively identifies a placeholder. `uae-pmmu` exercises the emulated CPU separately. When M12 replaces that stub, the old success condition must leave with it.
- `run.sh:764–770,859–866` permits successful skips for missing executables or local assets. `uae-kbd` uses gdb-multiarch, whereas the full boot uses `uae/serial.py` for GDB packets. The boot command file reads screen output indirectly through files and checks that the shell survives a mode change. This supports a real integration claim while leaving visual fidelity and physical responsiveness to the human evidence.
- The hardware feedback path has yet to reach the same maturity. A reusable loader input, serial interaction and guest commands exist. Emulator-specific GDB injection, ExitEmu and host hardfile inspection do not transfer directly to a board. M15 explicitly leaves the physical transfer, capture and operator boundary open. Record which environment produced each result and distinguish skipped, build-only, synthetic, emulated and physical observations.

### 6.3 Fresh checkout and documentation

All five direct references resolved to the requested gitlinks, including QEMU `4fc49f4`, WinUAE `91fade1`, NetBSD `4de396a` and 4.4BSD `bbae9de`. The recursive checkout completed. The blog had no submodules. Three practical issues surfaced.

- The public PL500 submodule uses an SSH URL, unlike the HTTPS references. An HTTPS checkout worked at the same pin. The sparse paths for the two large BSD references are local configuration. The setup section should make clear when to choose sparse checkout before starting a recursive clone.
- Case-insensitive storage cannot faithfully materialize every historical name. PL500 includes both `sendmail.MX/src/Version.c` and `version.c` and case-paired fonts. 4.4BSD also reports collisions in hp300 and tahoe. Git objects retain both spellings. The comparisons above do not depend on the colliding files. Prefer a case-sensitive checkout for historical imports.
- D4 describes Debian Testing. Both Dockerfiles use floating stable tags. A pinned emulator reference documents the intended behavior but does not select the installed executable. Keep the published demo's build provenance separate from the verified D10 environment. `06-graphics-console.md` still calls the fake-renderer case `vterm` near line 695, while the actual selector is `itevterm`. A developer following the design document should reach the same entry point as an agent.

## 7. Blog fact check

**The milestone sequence is credible. The most important corrections concern the actual QEMU devices, the distinction between CPU and kernel MMU support, and the synchronous parts of the graphics path.** Preserve first-person experience as such. Replace relative dates with milestone dates or commit links. The common draft date compresses nearly two months into one evening.

| Draft | Findings and suggested correction |
|---|---|
| [Intro](https://github.com/denny-futurice/locutus.fi/blob/b9af2cb/content/posts/retrobsd-intro.md) | The lineage through RetroBSD and the motivation for GCC are supported. Lines 95–107 describe patched tools and a virtio UART. D1/D10 record stock Debian tools and Goldfish TTY. Virtio is the disk. The first tracked `99a69ec:docs/porting/smoke/t.c` prints a greeting, a digit and newline. Label a newline-only run or patched setup as an earlier private experiment. Treat the LLVM limitation and 512 KiB development claim as configuration-specific recollections unless independently sourced. |
| [1 · Compiler flags](https://github.com/denny-futurice/locutus.fi/blob/b9af2cb/content/posts/retrobsd-1.md) | Substantially supported. The first `crt.S` sets SP and calls C. The division probe and split smoke programs substantiate the approach. Distinguish the raw freestanding payload from the later linked kernel and user a.out. The result establishes selected toolchain behavior, not general compiler correctness. |
| [2 · Initial backlog](https://github.com/denny-futurice/locutus.fi/blob/b9af2cb/content/posts/retrobsd-2.md) | Replace the FIXME and moving URL with [the last backlog revision before 20 October 18:09 at UTC+3](https://github.com/denny-futurice/retrobsd/blob/018f5d2a29eb8a43c3a3c70ecc9184d865054e2f/docs/porting/02-backlog.md), committed at 18:01:37. `50fdae8` supports the hard-FPU pivot. D28 qualifies context saving by board. Avoid generalizing one target's FPU requirement to all 68k systems. |
| [3 · First two weeks](https://github.com/denny-futurice/locutus.fi/blob/b9af2cb/content/posts/retrobsd-3.md) | M1 records 45 of 48 standard kernel files compiling, consistent with the rough kernel estimate. It explicitly excludes user programs. Source the 92% userland figure separately. The bug is real but in **libc**. PL500 and the base use `*set & ~sigmask(signo)`, while `de35e77` removes the complement. The draft shows the corrected expression and the equivalent macro, hiding the defect. PL500 alone does not date it to 35 years. `subr_log.c:271,327–328` shows validation and initialization, not evidence that a specific core-memory configuration caused that design. |
| [4 · Early first boot](https://github.com/denny-futurice/locutus.fi/blob/b9af2cb/content/posts/retrobsd-4.md) | Accurate as M2 when dated to 12 November, `e8adbea`. Explain that the expected panic was the chosen stopping point. Replace “virtio tty” with polled Goldfish TTY. |
| [5 · Userland](https://github.com/denny-futurice/locutus.fi/blob/b9af2cb/content/posts/retrobsd-5.md) | At the 24 November shell milestone `5ae985f:sys/m68k/virt/Config` already has root on vd0a and swap on md0. Embedded A3000 root came later on md1. The no-MMU kernel does not install identity page tables. Whole-image exchange applies to replacing the resident user, not every context switch. Qualify “process accounting” as resource counters unless referring to the absent PL500 exit stream. Date the NetBSD-only policy as an intermediate rule in light of D43, D52, D82 and D86. |
| [6 · Workflow and compiler](https://github.com/denny-futurice/locutus.fi/blob/b9af2cb/content/posts/retrobsd-6.md) | The [public tag listing](https://hub.docker.com/v2/repositories/dennyfuturice/retrobsd-68k/tags/) confirmed all four advertised names and architectures, updated 9 December, before the later A3000 commits. Build-on-start and prebuilt variants match the Dockerfiles. The 40 seconds is a personal timing. Correct `llc` to `lcc`. `trap.c:growstack` and `vm_nommu.c:vm_resize` grow the saved stack extent inside a fixed window. The A1200/AROS/GDB injection account may describe an earlier prototype. The tracked workflow is ROM probes plus A3000/loadbsd. No versioned equivalence hook, setup instructions for one or evidence that the whole QEMU suite moved to UAE was found. Distinguish private automation from reproducible project features. |
| [7 · Halfway MMU](https://github.com/denny-futurice/locutus.fi/blob/b9af2cb/content/posts/retrobsd-7.md) | Replace the first technical sentence with “The kernel boots on an emulated A3000 at its linked physical address. It reads RAM sizes from loadbsd, disables translation and clears and disables both caches.” `startup.S:50–82` stops on a wrong load address. `a3000/board.c:85–105` consumes sizes. Per-region cache policy and general placement remain future work. |
| [8 · Graphics](https://github.com/denny-futurice/locutus.fi/blob/b9af2cb/content/posts/retrobsd-8.md) | Hardware acceleration, ring scrolling, Copper lists and CPU fallbacks are supported. The concurrency, allocator and terminal claims need the corrections below. “Second to last” does not describe full PL500 scope. The reported new lcc backend is not present in the reviewed branch. Link it as separate work if available. |

### Corrections to the graphics explanation

- **Terminal state.** The build omits libvterm's screen layer. State callbacks drive drawing directly. The fixed arena is reset on attach, including mode change. Exhaustion panics. Remove the unsupported escape-driven recovery claim.
- **Device and process order.** The screen is a character device on major 7. The configured chain is init → getty → login → shell. Reverse the draft's shell-to-getty arrows if they represent execution. Its diagram's `/bin/sh` agrees with the image, its prose's `/bin/csh` does not.
- **Dispatch.** A struct of function pointers is dynamic dispatch in C. The backend is stored at attachment. No generated-code evidence establishes that all indirect calls disappear.
- **Rendering.** `amifb.c:fb_init` calls `amiblit_cache`, which loops over all 256 glyphs immediately. The API exposes glyph, copy and erase operations. There is no general drawing queue or line-drawing interface in `amiblit.h`. `itedisp.h` specifies bit 7 as the leftmost glyph pixel. The CPU builds Copper lists and the Copper executes them.
- **Timing.** Replace the absolute nonblocking claim with “The blitter can run while the CPU does other work. The driver waits before reusing it and synchronizes at the end of output. Ring scrolling reduces the amount of bitmap data moved.” This preserves the engineering achievement without claiming a measured interrupt bound.

**Overall verdict.** Keep the board split, ABI checks, decision history and emulator interfaces. The next quality gain comes from aligning the release contents with the license policy, defining what counts as PL500 parity, and making the cost of resident-process replacement and masked console work explicit. Those three decisions affect users more than a broad C89 cleanup.

