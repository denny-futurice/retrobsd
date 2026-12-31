/*
 * The PMMU primitives of mmu030.S (M12): TC, SRP and CRP loads turn
 * translation on with separate supervisor and user roots (D67), each root
 * maps VA to its own page, and the ATC keeps a translation after its
 * descriptor changes until pflush by address, by function code, of the
 * user function codes, or of all entries drops it (MC68030UM 9.4, 9.7.2).
 */
#include "mmu.h"

static u_int page1[1024] __attribute__((aligned(4096)));
static u_int page2[1024] __attribute__((aligned(4096)));
static struct space sup, usr;

static int expect(const char *what, u_int want)
{
    u_int v = uread(VA);

    if (v != want)
        fail("uae-mmu", what, v);
    return v == want;
}

void start(void)
{
    const char *n = "uae-mmu";
    u_int *upte;

    page1[0] = 0x11111111;
    page2[0] = 0x22222222;
    space_init(&sup);
    space_init(&usr);
    space_map(&sup, VA, (u_int)page2, 0);
    upte = space_pte(&usr, VA);
    *upte = (u_int)page1 | DT_PAGE;
    mmu_settt0(TT_LOW);
    mmu_setsrp(&sup.rp);
    mmu_setcrp(&usr.rp);
    mmu_settc(TC_TEST);
    if (mmu_gettc() != TC_TEST) {
        fail(n, "TC", mmu_gettc());
        goto out;
    }
    if (*(volatile u_int *)VA != 0x22222222) {
        fail(n, "supervisor read", *(volatile u_int *)VA);
        goto out;
    }
    if (!expect("user read", 0x11111111))
        goto out;

    /* The ATC keeps the old translation until it is flushed. */
    *upte = (u_int)page2 | DT_PAGE;
    if (!expect("ATC entry not kept", 0x11111111))
        goto out;
    mmu_flushfc(FC_SDATA);
    if (!expect("pflush of another function code", 0x11111111))
        goto out;
    mmu_flushva(FC_UDATA, VA + 0x2000);
    if (!expect("pflush of another address", 0x11111111))
        goto out;
    mmu_flushva(FC_UDATA, VA);
    if (!expect("pflush by address", 0x22222222))
        goto out;
    *upte = (u_int)page1 | DT_PAGE;
    mmu_flushuser();
    if (!expect("pflush of the user function codes", 0x11111111))
        goto out;
    *upte = (u_int)page2 | DT_PAGE;
    mmu_flushfc(FC_UDATA);
    if (!expect("pflush by function code", 0x22222222))
        goto out;
    *upte = (u_int)page1 | DT_PAGE;
    mmu_flushall();
    if (!expect("pflusha", 0x11111111))
        goto out;
    result = "uae-mmu ok";
out:
    mmu_settc(0);
    mmu_settt0(0);
}
