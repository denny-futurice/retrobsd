# RetroBSD for the Motorola 68030

RetroBSD is [2.11BSD](https://en.wikipedia.org/wiki/History_of_the_Berkeley_Software_Distribution)
ported to small machines without an MMU: a multi-user, multi-tasking Unix with a kernel, shells,
`vi`, man pages and a pile of BSD games. It was written for PIC32 microcontrollers; this fork
(branch `retrobsd-68k`) ports it to the Motorola 68030, running first on the QEMU `virt` machine.
PIC32 support has been removed from this branch.

* **Kernel** — runs without an MMU; processes are swapped whole.
* **Binaries** — classic BSD `a.out`, cross-built with GCC (`m68k-linux-gnu-gcc`, freestanding).
* **FPU** — a 68881/68882 is required; there is no soft float.

The port's plan, backlog and decision record are in [docs/porting/](docs/porting/README.md).
The upstream project's documentation is in the
[RetroBSD wiki](https://github.com/RetroBSD/retrobsd/wiki); much of it is PIC32-specific.

## Quick start

### 1. Install the toolchain

Debian:

```shell
sudo apt install gcc-m68k-linux-gnu binutils-m68k-linux-gnu qemu-system-misc \
    gcc byacc bison flex groff-base
```

See [docs/porting/](docs/porting/README.md) for the verified versions.

### 2. Build and boot

[boot-retrobsd.sh](boot-retrobsd.sh) builds the tools, kernel, userland and `sdcard.img`, checks
the filesystem and boots it in QEMU (`virt`, 68030) on your terminal:

```shell
./boot-retrobsd.sh            # build, then boot
./boot-retrobsd.sh -n         # boot the existing build without rebuilding
./boot-retrobsd.sh -m 32M     # guest RAM (default 16M)
```

Log in as `root` with an empty password; quit QEMU with Ctrl-A x. The script boots a scratch copy
of `sdcard.img`, so changes made in the guest are discarded.

`make` alone builds everything (`-j` is safe) and produces:

| File | What it is |
| --- | --- |
| `sdcard.img` | Disk image: root filesystem, swap and `/u` partitions |
| `sys/m68k/virt/unix.elf` | Kernel for QEMU `virt` |

`make check` runs the smoke tests in [docs/porting/smoke/](docs/porting/smoke/) on QEMU.

## Source roadmap

| Directory | Contents |
| --- | --- |
| `sys/kernel` | Machine-independent kernel: processes, signals, filesystem, tty |
| `sys/m68k` | 68030 support; one subdirectory per machine (`virt`) |
| `src/cmd` | User commands — shell, editors, `vi`, `awk`, and the rest |
| `src/games` | BSD games, from `adventure` to `rogue` and `trek` |
| `src/lib*` | Target libraries: libc, libm, curses, readline, termlib and friends |
| `src/man` | Manual pages |
| `include` | System include files for user programs |
| `etc` | Template files for `/etc` |
| `share` | Shared resources: dictionary, examples, man pages |
| `tools` | Host-side build tools: `kconfig`, `fsutil`, `elf2aout` |
| `docs/porting` | Port assessment, backlog, decisions and smoke tests |

Compiled programs are installed into `bin`, `sbin`, `libexec` and `games` in this tree, and are
then packed into the disk image according to [rootfs.manifest](rootfs.manifest).

The native compiler and binutils sources in `src/cmd` (`cc`, `as`, `ld`, `smlrc`, ...) still
target MIPS and are not built; they are kept until the native compiler work in milestone M17.

## Rebuilding parts

```shell
make -C sys/m68k/virt                 # just the kernel
make -C src/cmd/ls                    # just one utility
make fs                               # just repack sdcard.img
make clean                            # object files
make cleanall                         # also installed binaries and sdcard.img
```

The kernel configuration is described by `sys/m68k/virt/Config`. After editing it, regenerate
the makefile:

```shell
make -C sys/m68k/virt reconfig
```

## License

BSD 2-clause style. See [LICENSE](LICENSE).
