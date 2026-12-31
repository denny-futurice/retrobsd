/*
 * TT0 and TT1 limited to the supervisor function codes (TT_SUPER, D101):
 * a supervisor read of the low 16 MB goes through the transparent block,
 * a user read (moves) of the same address misses it and is translated by
 * the user root, which maps it to another page.  With D99's TT1, which
 * matches every function code, the user read goes through the block too
 * (MC68030UM 9.3, 9.7.3).  The supervisor root maps nothing.
 */
#include "mmu.h"

static u_int low[1024] __attribute__((aligned(4096)));
static u_int other[1024] __attribute__((aligned(4096)));
static struct space sup, usr;

static int check(const char *what, u_int user)
{
    u_int s = *(volatile u_int *)low, u;

    mmu_flushuser();
    u = uread((u_int)low);
    if (s != 0x33333333)
        fail("uae-mmutt", what, s);
    else if (u != user)
        fail("uae-mmutt", what, u);
    return s == 0x33333333 && u == user;
}

void start(void)
{
    low[0] = 0x33333333;
    other[0] = 0x44444444;
    space_init(&sup);
    space_init(&usr);
    space_map(&usr, (u_int)low, (u_int)other, 0);
    mmu_settt0(TT_LOW);
    mmu_setsrp(&sup.rp);
    mmu_setcrp(&usr.rp);
    mmu_settc(TC_TEST);
    if (!check("TT0, supervisor only", 0x44444444))
        goto out;
    mmu_settt1(TT_LOW | TT_CI);
    mmu_settt0(0);
    if (!check("TT1, supervisor only", 0x44444444))
        goto out;
    mmu_settt1(0x00008507);
    if (!check("TT1, any function code", 0x33333333))
        goto out;
    result = "uae-mmutt ok";
out:
    mmu_settc(0);
    mmu_settt0(0);
    mmu_settt1(0);
}
