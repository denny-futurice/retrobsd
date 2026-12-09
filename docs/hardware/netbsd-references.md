# NetBSD source references for the hardware

Where the manuals in this directory are missing, incomplete or contradicted by the shipped
hardware, the reference is NetBSD's source (D52). Linux and other GPL sources are not used
(D60). The table maps each part to the NetBSD files that document it, with the revision read
(NetBSD `trunk`, browsable at <https://github.com/NetBSD/src>). Re-check the revision when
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
