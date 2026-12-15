/* WinUAE tests: the result string, sent to the serial port at the end. */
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

const char *volatile result;

static char buf[96];

/* result = "<name>: <what> 0x<value>" */
void fail(const char *name, const char *what, unsigned long value)
{
    char *p = buf;
    int i;

    while (*name)
        *p++ = *name++;
    *p++ = ':';
    *p++ = ' ';
    while (*what && p < buf + sizeof buf - 12)
        *p++ = *what++;
    *p++ = ' ';
    *p++ = '0';
    *p++ = 'x';
    for (i = 28; i >= 0; i -= 4)
        *p++ = "0123456789abcdef"[(value >> i) & 15];
    *p = 0;
    result = buf;
}

static void serput(int c)
{
    while (!(CUSTOM(SERDATR) & SERDATR_TBE))
        ;
    CUSTOM(SERDAT) = 0x100 | (c & 0xff); /* 8 data bits and a stop bit */
}

/* Send s now, for tests that report as they go. */
void serputs(const char *s)
{
    CUSTOM(SERPER) = SERPER_9600;
    while (*s)
        serput(*s++);
}

/*
 * Send result and a newline, and wait until the last bit is out and a few
 * scan lines more: WinUAE writes serial output to its file once per line
 * (host_serial_hsync in od-unix/serial.cpp) and not when it quits.
 */
void report(void)
{
    const char *s = result ? result : "no result";
    unsigned line, now;
    int lines;

    CUSTOM(SERPER) = SERPER_9600;
    while (*s)
        serput(*s++);
    serput('\n');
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
}
