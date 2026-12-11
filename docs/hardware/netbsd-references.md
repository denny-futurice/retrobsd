# NetBSD source references for the hardware

Where the manuals in this directory are missing, incomplete or contradicted by the shipped
hardware, the reference is NetBSD's source (D52). Linux and other GPL sources are not used
(D60). The table maps each part to the NetBSD files that document it, with the revision read
(NetBSD `trunk`, browsable at <https://github.com/NetBSD/src>). Files under `sys/arch/amiga` and
`sys/arch/m68k` are also in the `docs/NetBSD` submodule (`netbsd-10` branch, which may be older
than the revisions listed). Re-check the revision when
citing a file; code copied from it follows D52 (keep the notice, name the file, tell the user).

## Amiga

| Part | Manual (this directory) | NetBSD files | Revision | What they give |
|---|---|---|---|---|
| A3000 SCSI DMA (SDMAC) | None | `sys/arch/amiga/dev/ahscreg.h` | 1.4 | The register map: `DAWR`, `WTC`, `CNTR`, `ACR` (offset `0x0C`, Ramsey's DMA counter at `0xDD000C`), the strobes, `ISTR`, and the WD33C93 `SASR`/`SCMD` window; the `CNTR`/`ISTR` bits; `DAWR` value from the A3000T service manual |
| | | `sys/arch/amiga/dev/ahsc.c` | 1.40 | Attachment, DMA setup and interrupt handling for the A3000 |
| A2091/A590 SCSI DMA (DMAC) | None | `sys/arch/amiga/dev/atzscreg.h`, `atzsc.c` | 1.5, 1.45 | The same layout on a Zorro II card |
| WD33C93 with the DMA chips | WD33C93A/B data sheets | `sys/arch/amiga/dev/sbic.c`, `sbicreg.h`, `sbicvar.h` | 1.76, 1.9, 1.27 | The sequence of DMA chip and WD33C93 operations; `sbic.c` is large and historic, read it for the order of operations, not as a template |
| | | `sys/arch/amiga/dev/dmavar.h` | 1.11 | The DMA interface shared by the SCSI drivers |
| | | `sys/dev/ic/wd33c93.c` | 1.38 | Telling the 33C93, A and B apart after reset |
| Battery-backed clock (MSM6242B, A500/A2000) | None | `sys/arch/amiga/dev/a2kbbc.c`, `rtc.h` | 1.26, 1.10 | Register layout and machine detection |
| Battery-backed clock (RP5C01, A3000/A4000) | None | `sys/arch/amiga/dev/a34kbbc.c`, `rtc.h` | 1.25, 1.10 | Register layout and machine detection |
| Gayle IDE (A600/A1200) and A4000 IDE | Gayle specification | `sys/arch/amiga/dev/wdc_amiga.c` | 1.43 | The register map as shipped (`0xDA0002 + 4n`, control at `0xDA101A`; A4000 at `0xDD2020`), interrupt level 2 |
| Gayle registers | Gayle specification (July 1991) | `sys/arch/amiga/amiga/gayle.h`, `gayle.c` | 1.3, 1.8 | Status, interrupt request/enable and config at `0xDA8000`-`0xDAB000`, PCMCIA windows |
| Zorro / AUTOCONFIG (Super Buster) | HRM appendix K | `sys/arch/amiga/dev/zbus.c` | 1.78 | Board enumeration and mapping |
| Machine and chip detection | HRM, Fat Gary, Ramsey | `sys/arch/amiga/amiga/autoconf.c` | 1.123 | How the kernel tells the Amiga models apart |
| Rigid Disk Block | RKM Devices, `hardblocks.h` | `sys/sys/disklabel_rdb.h`, `sys/arch/amiga/amiga/disksubr.c` | 1.5, 1.72 | NetBSD's partition DosTypes (`DOST_NBR`, `DOST_NBS`, `DOST_NBU`) and reading partitions from the RDB |
| Kernel loader (M9) | None (the hunk format constants are in the CD's `dos/doshunks.h`) | `sys/arch/amiga/stand/loadbsd/loadbsd.c` | 1.38 | Loading a kernel from AmigaOS: memory list, machine and CPU detection, taking over the machine, and the boot information passed to the kernel |
| Early start-up and machine detection (M9) | HRM, Fat Gary | `sys/arch/amiga/amiga/locore.s`, `amiga_init.c` | 1.194, 1.143 | What the kernel receives from `loadbsd`, the first CPU set-up, and chip and fast RAM layout |
| Clock tick (M9) | HRM appendix F (8520) | `sys/arch/amiga/dev/clock.c` | 1.60 | The tick from a CIA timer and the E clock (709379 Hz PAL, 715909 Hz NTSC) |
| Serial console (M9, M10) | HRM chapter 8 (Paula UART) | `sys/arch/amiga/dev/ser.c` | 1.88 | Paula's `SERDAT`/`SERDATR`/`SERPER`, the TBE and RBF interrupts |
| Keyboard (M10) | HRM appendix G | `sys/arch/amiga/dev/kbd.c` | 1.62 | The CIA-A serial keyboard protocol and handshake |

## Atari TT030

Paths are under `sys/arch/atari/` unless given in full. NetBSD supports the TT, the Falcon and
the Hades/Milan, not the plain ST; read only the TT paths (`machineid & ATARI_TT`).

| Part | Manual (this directory) | NetBSD files | Revision | What they give |
|---|---|---|---|---|
| Kernel loader (M9) | Pexec Cookbook, Hitchhiker's Guide | `stand/tostools/loadbsd/loadbsd.c` | 1.22 | A TOS program that loads the kernel, enters supervisor mode and jumps to it |
| | | `stand/tostools/libtos/bsdstart.S`, `kparamb.h` | 1.3, 1.8 | The hand-off: d0 TT RAM size, d1 ST RAM size, d2 boot flags (68030 is `1<<3`), d3 `boothowto`, d4 kernel length, d5 TT RAM start, a0 load address, a1 `esym`; IPL 7, MMU and caches off |
| | | `stand/tostools/libtos/sysinfo.c`, `tosdefs.h` | 1.10, 1.4 | Memory sizing from TOS: ST RAM from `phystop` (`0x42E`), TT RAM from `ramtop` (`0x5A4`) when `0x5A8` holds `0x1357BD13`; the cookie jar at `0x5A0` |
| Early start-up and machine detection (M9) | TT HW manual p.21-22 | `atari/locore.s`, `atari/atari_init.c` | 1.148, 1.130 | Relocating the kernel above the ROM image at 0-7, the vector base, the ST RAM pool for DMA, the MFP and SCU set-up, and detecting the TT (the second MFP answers a probe) |
| | | `atari/stalloc.c` | 1.20 | Allocating DMA bounce buffers in ST RAM |
| I/O addresses | TT HW manual p.22-28 | `include/iomap.h`, `mfp.h`, `scu.h`, `acia.h`, `dma.h` | 1.17, 1.7, 1.2, 1.4, 1.12 | The register layouts; `mfp.h` defines two second-MFP bits twice |
| Interrupts and vectors | TT HW manual p.29-30, MC68901 | `atari/intr.c`, `include/intr.h`, `atari/vectors.s` | 1.36, 1.27, 1.26 | MFP vector bases `0x40` and `0x50`, the SCC at `0x60`, autovectored levels, automatic end-of-interrupt mode |
| Clock tick and RTC (M9, M10) | MC68901, MC146818 | `dev/clock.c`, `dev/clockreg.h` | 1.67, 1.7 | The tick from Timer A of the first MFP (prescaler 200, 12288 Hz, `hz` 48, 64 or 96), `delay()` from Timer B; the MC146818 in binary 24-hour mode |
| Serial console (M9, M10) | MC68901 section 6 | `dev/ser.c`, `dev/serreg.h` | 1.60, 1.3 | The first MFP's USART, clocked by Timer D |
| | Z85C30 | `dev/zs.c` | 1.82 | The SCC with PCLK 8053976 Hz; RTxC from the second MFP's Timer C |
| Keyboard (M10) | MC6850, ikbd protocol | `dev/kbd.c`, `dev/kbdreg.h` | 1.59, 1.6 | The ACIA at `0xFFFC00` and the ikbd |
| SCSI (M10) | NCR 5380, TT HW manual p.9-11, 25 | `dev/atari5380.c`, `dev/ncr5380.c`, `dev/ncr5380reg.h` | 1.67, 1.79, 1.24 | The 5380 with the TT's SCSI DMA. DMA into TT RAM is unreliable on some boards (the `NO_TTRAM_DMA` option); odd lengths fall back to programmed I/O; up to 3 residue bytes after reads |
| Floppy and ACSI DMA | WD1772, ST HW spec p.20-23 | `dev/fd.c`, `dev/fdreg.h`, `dev/dma.c` | 1.102, 1.3, 1.29 | The WD1772 through the ST DMA. NetBSD has no ACSI disk driver |
| NVRAM | MC146818 | `dev/nvram.c` | 1.23 | The 50 RAM bytes of the RTC and their checksum |
| AHDI partitions (M10) | AHDI 3.00 release notes | `atari/disksubr.c`, `include/ahdilabel.h` | 1.45, 1.4 | Reading the root sector and the `XGM` extended partition chain, and a BSD label behind an `NBDA` or `AHDI` magic |
| Bus-error probing | TT HW manual p.9 | `sys/arch/m68k/m68k/m68k_trap.c` | 1.15 | `badaddr` and `badbaddr` through `nofault` |
| TT kernel configuration | None | `conf/ATARITT`, `conf/files.atari` | 1.129, 1.139 | Which drivers a TT kernel uses |
