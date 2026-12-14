# RetroBSD for the Motorola 68030

**AI disclosure:** First thing first: this port is being built with Claude.
It exists as a self-learning vehicle for LLM-driven development.

With that out of the way:

RetroBSD is [2.11BSD](https://en.wikipedia.org/wiki/History_of_the_Berkeley_Software_Distribution)
ported to small machines without an MMU: a multi-user, multi-tasking Unix with a kernel, shells,
`vi`, man pages and a pile of BSD games. It was originally written for PIC32 microcontrollers.

This repository is a fork (main branch `retrobsd-68k`) that ports it to the Motorola 68k platform.

The current porting baseline is the Motorola 68030. The port does not use its MMU yet, as it
still inherits RetroBSD's memory and process management limitations.

Future work will include real hardware support and reintegrating upstream 2.11BSD features.

## Current state

* **Kernel** — runs without an MMU; processes are swapped whole.
* **Binaries** — classic BSD `a.out`, cross-built with GCC (`m68k-linux-gnu-gcc`, freestanding).
* **FPU** — a 68881/68882 is required; there is no soft float.
* **Hardware support** — the QEMU `virt` machine boots to multi-user mode.

## Development process

The port's plan, backlog and decision record are in [docs/porting/](docs/porting/README.md).

## Quick start

### 1. Install the toolchain

Debian:

```shell
sudo apt install gcc-m68k-linux-gnu binutils-m68k-linux-gnu qemu-system-misc \
    gcc make byacc bison flex groff-base vim-tiny
```

`vim-tiny` provides `ex`, used by the `awk` build.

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

Or build and boot in a container instead (Debian stable, see [Dockerfile](Dockerfile)):

```shell
docker build -t retrobsd .
docker run --rm -it retrobsd
```

The container builds everything when it starts, which takes a few minutes, then boots to the
login prompt.

A runtime image without sources or compilers builds the system once, at image build time, and
only carries QEMU, the kernel and the disk image (see
[docker/Dockerfile.runtime](docker/Dockerfile.runtime)):

```shell
docker build -f docker/Dockerfile.runtime -t retrobsd-runtime .
docker run --rm -it retrobsd-runtime            # or: ... retrobsd-runtime -m 32M
```

Each run boots a fresh copy of the disk image.

The runtime image builds for amd64 and arm64 at once; the m68k build stage runs only once, on
the build host. This needs a `docker-container` buildx builder and, on an amd64 host, arm64
emulation (for example `docker run --privileged --rm tonistiigi/binfmt --install arm64`):

```shell
docker buildx create --name multi --driver docker-container --use
docker buildx build --platform linux/amd64,linux/arm64 \
    -f docker/Dockerfile.runtime -t <registry>/retrobsd-runtime --push .
```

`make` alone builds everything (`-j` is safe) and produces:

| File | What it is |
| --- | --- |
| `sdcard.img` | Disk image: root filesystem, swap and `/u` partitions |
| `sys/m68k/virt-nommu/unix.elf` | Kernel for QEMU `virt` |

`make check` runs the smoke tests in [docs/porting/smoke/](docs/porting/smoke/) on QEMU.

#### Amiga 3000 (early testing, WinUAE)

The A3000 kernel carries its root filesystem: there is no disk driver yet, so the root is a
RAM disk inside the kernel image, and AmigaOS starts the kernel with NetBSD's `loadbsd`. You
need, besides the toolchain above:

- `rsync`, and `xdftool` from [amitools](https://github.com/cnvogelg/amitools)
  (`pip install amitools`);
- an AmigaOS boot disk whose `S:Startup-Sequence` runs `C:LoadBSD sys:kernel.img`, at
  `docs/disks/loadbsd_template.hdf` (not in git);
- to run it, [WinUAE](https://github.com/tonioni/WinUAE) and the A3000 Kickstart 3.1 ROM.

Build the A3000 userland, its root image and the kernel, then put the kernel on a copy of the
template disk:

```shell
make -j$(nproc) a3000
tools/mkbootdisk.sh sys/m68k/a3000-nommu/kernel.img a3000.hdf
```

`make a3000` builds a second userland, linked for the A3000's memory map, in `build/a3000`, and
an 8 MB root image from it (`build/a3000/root.img`, without the manual pages, games and
headers). It then builds `sys/m68k/a3000-nommu/kernel.img` with the image inside. The template
disk itself is never changed. Running it again rebuilds only the userland that changed, then
remakes the root image and relinks the kernel.

Boot `a3000.hdf` as an A3000 with a 68030, a 68881, 16 MB of motherboard fast RAM
(`a3000mem_size=16`, not `mbresmem_size`) and the A3000 Kickstart. The kernel's console is the
serial port, at 9600 baud. [docs/porting/smoke/uae/a3000-boot.uae](docs/porting/smoke/uae/a3000-boot.uae)
is such a configuration: fill in `@ROM@`, `@HDF@` and `@PORT@`, start WinUAE with it, and
connect to the serial port, which WinUAE waits for before it starts:

```shell
sed -e "s|@ROM@|$PWD/kick31-a3000.rom|" -e "s|@HDF@|$PWD/a3000.hdf|" -e "s|@PORT@|5555|" \
    docs/porting/smoke/uae/a3000-boot.uae >a3000.uae
TZ=UTC winuae -f a3000.uae &
socat -,raw,echo=0,escape=0x1d tcp:127.0.0.1:5555
```

`socat` passes each key as you type it, without echoing it locally: the kernel echoes input
itself. Ctrl-] quits `socat`. `nc 127.0.0.1 5555` also works, but sends a line at a time. Avoid
`telnet`: the port is a plain socket, not a telnet server, so telnet echoes every character a
second time and sends its option negotiation to the guest as input.

Keep WinUAE's CPU emulation speed at "Approximate A500/A1200 or cycle-exact" (`cpu_speed=real`,
the default). With "Fastest possible" (`cpu_speed=max`), emulated time runs faster than real
time while the CPU is idle, so the kernel's clock gains time and `sleep` returns early. The
kernel reads the battery-backed clock at boot as UTC; WinUAE's clock gives the host's local time,
so start WinUAE with `TZ=UTC` (as `boot-a3000` does) for `date` to match.

The system boots to the login prompt; log in as `root` with an empty password and halt with
`sync; halt`. Changes made in the guest are lost, because the root filesystem is in memory.
`make check` runs the same boot as its `boot-a3000` test when WinUAE, `xdftool`, the ROM
(in `docs/roms`) and the template are present.

## Source roadmap

| Directory | Contents |
| --- | --- |
| `sys/kernel` | Machine-independent kernel: processes, signals, filesystem, tty |
| `sys/m68k` | 68030 support; a source directory per board (`virt`, `a3000`) and a build directory per configuration (`virt-nommu`, `virt-pmmu`, `a3000-nommu`, `a3000-030`) |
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
make -C sys/m68k/virt-nommu           # just the kernel
make -C src/cmd/ls                    # just one utility
make fs                               # just repack sdcard.img
make clean                            # object files
make cleanall                         # also installed binaries and sdcard.img
```

The kernel configuration is described by `sys/m68k/virt-nommu/Config`. After editing it, regenerate
the makefile:

```shell
make -C sys/m68k/virt-nommu reconfig
```

## Adding your own application

1. Put the sources and a Makefile in `src/cmd/<yourapp>/`. Copy an existing one, such as
   [src/cmd/ls/Makefile](src/cmd/ls/Makefile): it includes `target.mk`, links the program
   and converts it to a.out, and its `install` target copies it into `bin/` (or `sbin/`, ...).
2. Register the directory in `SUBDIR` in [src/cmd/Makefile](src/cmd/Makefile), so that `make`
   builds and installs it.
3. Add every installed file to [rootfs.manifest](rootfs.manifest), for example
   `file /bin/<yourapp>`: only files listed there are packed into `sdcard.img`.

`make` then rebuilds the image with your program on it.

## License

BSD 2-clause style. See [LICENSE](LICENSE).
