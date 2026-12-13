/*
 * The console the A3000 kernel will use: Paula's serial port, which WinUAE
 * writes to a file (serial_port=<file>).  Sends "uae-serial ok" at 9600
 * baud, polling TBE in SERDATR, then waits for TSRE and a few scan lines:
 * WinUAE writes its serial output out once per line (host_serial_hsync in
 * od-unix/serial.cpp) and not when it quits, and GDB stops the emulation
 * at done.  The harness compares the file, not result.
 */
#include "uae.h"

#define CUSTOM(off) (*(volatile unsigned short *)(0xdff000 + (off)))
#define VHPOSR 0x006
#define SERDATR 0x018
#define SERDAT 0x030
#define SERPER 0x032

#define SERDATR_TBE 0x2000
#define SERDATR_TSRE 0x1000

/* 9600 baud: SERPER = colour clock / baud - 1, PAL colour clock 3546895 Hz. */
#define SERPER_9600 368

static void serput(int c)
{
    while (!(CUSTOM(SERDATR) & SERDATR_TBE))
        ;
    CUSTOM(SERDAT) = 0x100 | (c & 0xff); /* 8 data bits and a stop bit */
}

void start(void)
{
    const char *s = "uae-serial ok\n";
    unsigned line, now;
    int lines;

    CUSTOM(SERPER) = SERPER_9600;
    while (*s)
        serput(*s++);
    while (!(CUSTOM(SERDATR) & SERDATR_TSRE))
        ;
    line = CUSTOM(VHPOSR) >> 8;
    for (lines = 0; lines < 4;) {
        now = CUSTOM(VHPOSR) >> 8;
        if (now != line) {
            line = now;
            lines++;
        }
    }
    result = "sent";
}
