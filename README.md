# RetroBSD for the Motorola 68030

**AI disclosure:** First thing first: this port is being built with Claude.
It exists as a self-learning vehicle for LLM-driven development.

With that out of the way:

RetroBSD is [2.11BSD](https://en.wikipedia.org/wiki/History_of_the_Berkeley_Software_Distribution)
ported to small machines without an MMU: a multi-user, multi-tasking Unix with a kernel, shells,
`vi`, man pages and a pile of BSD games. It was originally written for PIC32 microcontrollers.

This repository is a fork (main branch `retrobsd-68k`) that ports it to the Motorola 68k platform.

The current porting baseline is the Motorola 68030, on QEMU's `virt` machine and on an Amiga 3000
emulated by WinUAE. The port does not use the MMU yet, as it still inherits RetroBSD's memory and
process management limitations; 68030 PMMU support is planned.

Future work will include testing on real hardware, more boards and reintegrating upstream 2.11BSD
features.

## Current state

* **Kernel** — runs without an MMU; processes are swapped whole. Configurations for the 68030
  PMMU build, but their memory management is a stub.
* **Binaries** — classic BSD `a.out`, cross-built with GCC (`m68k-linux-gnu-gcc`, freestanding).
* **FPU** — a 68881/68882 is required; there is no soft float.
* **QEMU `virt`** — boots to multi-user mode from a virtio disk, with the console on the
  Goldfish serial port.
* **Amiga 3000 (WinUAE)** — boots from AmigaOS with `loadbsd` to multi-user mode, with the root
  on a SCSI disk (WD33C93), the console on the screen (16 colours, VT100/xterm-style terminal) and
  the Amiga keyboard, a second login on the serial port, and the battery-backed clock. Not yet
  tried on a real A3000.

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

The Amiga 3000 has its own target, `make a3000` (below).

`make check` runs the smoke tests in [docs/porting/smoke/](docs/porting/smoke/) on QEMU, and the
WinUAE tests (68030 behaviour QEMU lacks, and the A3000 boot) when `winuae` is installed; see
[docs/porting/](docs/porting/README.md) for what they need.

#### Amiga 3000 (early testing, WinUAE)

The A3000 boots from two disks: AmigaOS starts the kernel with NetBSD's `loadbsd` from an
AmigaOS boot disk, and the kernel takes its root filesystem from a second disk on the built-in
WD33C93 SCSI controller. The console is the screen and the Amiga keyboard; the serial port has a
second login. You need, besides the toolchain above:

- `rsync`, and `xdftool` from [amitools](https://github.com/cnvogelg/amitools)
  (`pip install amitools`);
- an AmigaOS boot disk whose `S:Startup-Sequence` runs `C:LoadBSD sys:kernel.img`, at
  `docs/disks/loadbsd_template.hdf` (not in git);
- to run it, [WinUAE](https://github.com/tonioni/WinUAE) and the A3000 Kickstart 3.1 ROM.

##### Building the kernel and the root disk

```shell
make -j$(nproc) a3000
```

builds three things:

| File | What it is |
| --- | --- |
| `build/a3000` | A second userland, linked for the A3000's memory map (a board tree, `tools/boardtree.sh`); the A3000's own `/etc` files come from `sys/m68k/a3000/root/` |
| `build/a3000/disk.img` | The root disk: an MBR image partitioned as `sdcard.img` (100 MB root, 2 MB swap, 100 MB `/u`), with the whole board tree on partition 1 |
| `sys/m68k/a3000-nommu/kernel.img` | The boot image for `loadbsd`, about 110 KB (the ELF is `unix.elf` next to it) |

Running it again rebuilds only the userland that changed, then remakes `disk.img` from scratch,
so copy `disk.img` before booting it if you want to keep what the guest writes. The 68030 PMMU
build `make -C sys/m68k/a3000-030` builds, but its memory management is a stub until M12.

##### Making the boot disk

Put the kernel on a copy of the template; the template itself is never changed:

```shell
tools/mkbootdisk.sh -l -v sys/m68k/a3000-nommu/kernel.img a3000-boot.hdf
```

`-l` sets `loadbsd`'s flags in the copy's `S:Startup-Sequence`. With `-v` the kernel also copies
its console output, the boot messages included, to the serial port; without it nothing appears
on the serial port until its login starts, and `dmesg` shows the boot messages instead. Rerun
`mkbootdisk.sh` after each kernel build.

##### Configuring WinUAE

[docs/porting/smoke/uae/a3000-boot.uae](docs/porting/smoke/uae/a3000-boot.uae) is a complete
configuration; fill in `@ROM@` (the Kickstart), `@HDF@` (the boot disk), `@SCSI@` (the root disk)
and `@PORT@` (a TCP port for the serial line):

```shell
cp build/a3000/disk.img a3000-root.img
sed -e "s|@ROM@|$PWD/kick31-a3000.rom|" -e "s|@HDF@|$PWD/a3000-boot.hdf|" \
    -e "s|@SCSI@|$PWD/a3000-root.img|" -e "s|@PORT@|5555|" \
    docs/porting/smoke/uae/a3000-boot.uae >a3000.uae
sed -i 's/^use_gui=no/use_gui=yes/' a3000.uae      # optional: WinUAE's settings window first
TZ=UTC winuae -f a3000.uae &
socat -,raw,echo=0,escape=0x1d tcp:127.0.0.1:5555
```

What matters in it, if you set up WinUAE by hand:

- **ROM:** the A3000 Kickstart 3.1.
- **CPU:** 68030 with a 68881 FPU, 32-bit addressing (`cpu_24bit_addressing=false`), not JIT,
  not the threaded CPU. The MMU setting does not matter to the no-MMU kernel.
- **Chipset:** ECS with the A3000 chipset extras (`chipset_compatible=A3000`, which gives Fat
  Gary, Ramsey and the SDMAC); 2 MB of chip RAM.
- **RAM:** 16 MB of motherboard fast RAM (`a3000mem_size=16`, at `0x07000000` where the kernel
  is linked), no Zorro fast RAM. Processor slot RAM (`mbresmem_size`) is at `0x08000000`
  instead, and the kernel stops at its first instruction.
- **Disks:** the boot disk as a bootable hardfile on the UAE controller (`DH0`, `uae0`); the root
  disk as a hardfile on the A3000 SCSI controller, ID 1 (`scsi1_a3000`), with geometry 0/0/0 so
  that WinUAE passes it through without adding a virtual RDB, and boot priority -128 so that
  AmigaOS ignores it. The kernel takes as root partition 1 of the first SCSI disk whose MBR marks
  it as a 2.11BSD filesystem. Disks are numbered in probe order, so if another disk sits on a
  lower SCSI ID the root is `sd1a`: change `/dev/sd0a` to `/dev/sd1a` in the image's `/etc/fstab`
  (`sys/m68k/a3000/root/etc/fstab` before building).
- **Serial:** a TCP socket on 127.0.0.1 (`unix.serial_port=TCP://127.0.0.1:port/wait`). With
  `/wait`, WinUAE waits for a connection before it starts the machine; drop it to start at once.
- **Speed:** "Approximate A500/A1200 or cycle-exact" (`cpu_speed=real`, the default). With
  "Fastest possible" (`cpu_speed=max`), emulated time runs ahead of real time while the CPU is
  idle, so the kernel's clock gains time and `sleep` returns early.
- **Clock:** the kernel reads the battery-backed clock as UTC, and WinUAE's gives the host's
  local time, so start WinUAE with `TZ=UTC` for `date` to be right.

`socat` passes each key as you type it, without echoing it locally: the kernel echoes input
itself. Ctrl-] quits `socat`. `nc 127.0.0.1 5555` also works, but sends a line at a time. Avoid
`telnet`: the port is a plain socket, not a telnet server, so telnet echoes every character a
second time and sends its option negotiation to the guest as input.

##### Using it

AmigaOS boots from the boot disk and runs `loadbsd`, and the kernel boots to multi-user on the
screen (640x512 interlaced, 16 colours, TERM `amigaterm-color`) with a second login on the
serial port (9600 baud). Log in as `root` with an empty password on either, and halt with
`sync; halt`. Turn the serial login off in `/etc/ttys` to leave the port free.

The root disk keeps what the guest writes; check it from the host with
`tools/fsutil/fsutil --check --partition=1 a3000-root.img`. Swap is the fast RAM above the user
programs, not the disk's swap partition, and the `/u` partition is not made by the build.

A kernel can also carry a small root image in memory, without the SCSI disk: `make a3000-mdroot`
builds an 8 MB `build/a3000/root.img` without the manual pages, games and headers, which the
kernel links in with `options "MD_ROOT"` and `device md1` in its `Config` (regenerate the
`Makefile` with `make reconfig` there). Changes to that root are lost at halt.

`make check` runs the same boot as its `boot-a3000` test when WinUAE, `xdftool`, the ROM (in
`docs/roms`) and the template are present.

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
| `tools` | Host-side build tools: `kconfig`, `fsutil`, `elf2aout`, `boardtree.sh`, `mkbootdisk.sh` |
| `docs/porting` | Port assessment, backlog, decisions and smoke tests |
| `docs/hardware` | Index of the CPU, FPU and Amiga hardware manuals the port uses (fetched by `fetch.sh`, not in git) |
| `build` | Board trees, such as `build/a3000`: a userland build per board (build output) |

Compiled programs are installed into `bin`, `sbin`, `libexec` and `games` in this tree, and are
then packed into the disk image according to [rootfs.manifest](rootfs.manifest).

The native compiler and binutils sources in `src/cmd` (`cc`, `as`, `ld`, `smlrc`, ...) still
target MIPS and are not built; they are kept until the native compiler work in milestone M17.

## Rebuilding parts

```shell
make -C sys/m68k/virt-nommu           # just the QEMU kernel
make -C sys/m68k/a3000-nommu          # just the A3000 kernel
make -C src/cmd/ls                    # just one utility
make fs                               # just repack sdcard.img
make clean                            # object files
make cleanall                         # also installed binaries, sdcard.img and build/
```

Each kernel configuration (`virt-nommu`, `virt-pmmu`, `a3000-nommu`, `a3000-030`) is described by
the `Config` file in its directory under `sys/m68k/`. The generated `Makefile` next to it is
committed; after editing the `Config` or a `files.kconf`, regenerate it:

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
   `file /bin/<yourapp>`: only files listed there are packed into `sdcard.img` and the A3000's
   `disk.img`.

`make` then rebuilds the image with your program on it, and `make a3000` builds it again for the
A3000.

## License

BSD 2-clause style. See [LICENSE](LICENSE).
