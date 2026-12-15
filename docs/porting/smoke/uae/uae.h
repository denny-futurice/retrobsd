/* WinUAE tests: see crt.S. */

extern const char *volatile result;
extern volatile unsigned short probe_frame[46];

int probe(void (*fn)(void));
void fail(const char *name, const char *what, unsigned long value);
void serputs(const char *s);

/* Fields of probe_frame, by byte offset as in the MC68030UM table 8-6. */
#define FRAME_FORMAT() (probe_frame[3] >> 12)
#define FRAME_SSW() (probe_frame[0x0a / 2])

static inline unsigned long frame_long(int off)
{
    return (unsigned long)probe_frame[off / 2] << 16 | probe_frame[off / 2 + 1];
}

#define FRAME_PC() frame_long(2)
#define FRAME_FAULT() frame_long(0x10)
#define FRAME_DOB() frame_long(0x18)

/* Special status word bits (MC68030UM figure 8-9). */
#define SSW_FC 0x8000
#define SSW_FB 0x4000
#define SSW_RC 0x2000
#define SSW_RB 0x1000
#define SSW_DF 0x0100
#define SSW_RW 0x0040
#define SSW_SIZE 0x0030
#define SSW_FCMASK 0x0007
