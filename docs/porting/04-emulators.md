# M7 emulator evaluation

Results of the M7 evaluation of bring-up emulators against the requirements
in `02-backlog.md` (D49). Only stock WinUAE is evaluated; Hatari (and with
it the Atari TT030), the WinUAE forks, FS-UAE and ARAnyM are not (D61).

## Candidates

| Emulator | Version | Linux | Debugger | Status |
|---|---|---|---|---|
| WinUAE | 6.1.1 (`91fade10`, 2026-12-09), built from source | Native | GDB remote stub on `127.0.0.1` | Evaluated below |
| Hatari | - | - | - | Deferred: its CPU core is being rebased onto WinUAE 6.1.1 (D61) |
| WinUAE forks, FS-UAE | - | - | - | Not evaluated: stock WinUAE runs natively on Linux (D61) |
| ARAnyM | - | - | - | Not evaluated: the TT030 is deferred with Hatari (D61) |

## WinUAE

Set-up: `winuae <config>.uae` with `debugging_features=gdbserver` and
`gdb_port=2345`; `cpu_threaded=false` is needed for the stub. The serial
port can be a TCP socket (`unix.serial_port=TCP://0.0.0.0:1234/wait` waits
for a client before starting). The debugger is Debian's `gdb-multiarch`
(18.1) with `set architecture m68k:68030` and `set endian big`; without
the latter registers and memory read byte-swapped.

Debugger: registers (the 18 integer ones; no FPU or 68030 control
registers), physical memory reads and RAM writes, `stepi`, breakpoints
(hardware breakpoints in ROM), watchpoints and detach work. `monitor`
commands reply in JSON: `exception-mask <hex>` stops after a selected
vector's frame is built, and `exception` reports the vector, the
instruction PC, the registers before the frame, VBR, USP/ISP/MSP and the
fault address, access, size, function code and SSW. Use
`handle SIGBUS SIGILL SIGFPE nopass` so that `continue` works after such
a stop.

Probes: hand-assembled code loaded at `0x100000` through GDB and run in
supervisor mode at IPL 7, with the 68030 PMMU and a 68881 configured.

| Behaviour (D25) | A1200 chip set | A3000 chip set | Result |
|---|---|---|---|
| Address error (odd `jmp`) | Format B frame, vector 3; SSW without the RC/RB rerun bits | - | Emulated, SSW partly |
| FPU exception (DZ enabled, `fdiv` by zero, next FP instruction) | Format 0 frame, vector 50, taken at the next FP instruction | - | Emulated with `fpu_softfloat=true` only |
| Illegal instruction | Format 0 frame, vector 4 | - | Emulated |
| `fsave`/`frestore` | Null frame `$00180000` (size undefined in the manual), 68881 idle frame (`$1F18`, 28 bytes), restored | - | Emulated |
| PMMU fault (TC enabled, invalid descriptor, TT0 over the low 16 MB) | Format B frame, vector 2, SSW `$0345` | - | Emulated |
| Access to nothing | Read returns data, no exception | Read: format B, write: format A, vector 2, once Fat Gary's `0xDE0001` bit 7 is set; none when clear | A3000 only |
| `rte` format error (format `$F`) | Format 0 frame, vector 14, PC of the `rte` | - | Emulated |
| SDMAC and WD33C93 SCSI | - | WD33C93 own ID register (SASR `0xDD0041`, SCMD `0xDD0043`) written `$05` and read back | Emulated (`a2091.cpp`, SDMAC with DMA) |
| Gayle IDE | Gayle ID at `0xDE1000` shifts in `$D1` (A1200), with `chipset_compatible=A1200` | - | Emulated (`gayle.cpp`, `IDE_A600A1200`) |
| Headless scripted run | Runs with no display and the AROS ROM, GDB loads and runs a test, exits on `SIGINT` | - | Works: `make check` (D62) |

The A1200 behaviour for an access to nothing follows from the source
(`memory.cpp`, `gary_nonrange`): bus errors come only from the Fat Gary
emulation, so a kernel on the A600/A1200 configuration cannot rely on them
for probing.

Headless: WinUAE is built against SDL3 and Qt, not for a null display,
but its own smoke test (`tools/unix-smoke-a1200.sh`) runs it with
`SDL_VIDEODRIVER=dummy` and `SDL_AUDIODRIVER=dummy`. With those set and
`DISPLAY` and `WAYLAND_DISPLAY` unset it starts with no window, its GDB
stub accepts a client, and `SIGINT` shuts it down. With
`QT_QPA_PLATFORM=offscreen` it also starts with no Qt platform, and with
`kickstart_rom_file=:AROS` it needs no Kickstart file.

These probes are the `uae-*` tests in `make check` (D62,
`docs/porting/smoke/uae/`). The address error SSW comes from WinUAE's
68020/030 odd PC address error, marked "partially implemented" in
`newcpu.cpp`: it fills in a data read SSW instead of the rerun bits.
