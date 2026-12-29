/*
 * itekbdmap: keymaps through iteioctl() (D95).  ITEIOCSKMAP loads the
 * Finnish map from the user region: its letters with Caps Lock, the
 * ISO keys, AltGr symbols on Alt and its dead keys.  ITEIOCGKMAP reads
 * the map in use back, a map with a bad key is refused and leaves the
 * US map, and a map outside the user region is EFAULT.
 */
#include <sys/param.h>
#include <sys/conf.h>
#include <sys/tty.h>
#include <sys/errno.h>
#include <sys/iteioctl.h>
#include <sys/systm.h>
#include <machine/machparam.h>
#include "kbdstub.h"

extern const struct kmap kmap_fi;

/* Press "code" with modifier "mod" held. */
static void
with(int mod, int code)
{
    itekbd_key(mod, 0);
    tap(code);
    itekbd_key(mod, 1);
}

int
main()
{
    struct tty *tp = &itettys[0];
    dev_t dev = makedev(ITE_MAJOR, 0);
    struct kmap *umap = (struct kmap *) USER_DATA_START;
    struct kmap *uget = umap + 1;
    caddr_t arg;

    check("attach", ite_attach(&kbd_display, 0, &kbd_font) == 0);
    check("open", iteopen(dev, 0, 0) == 0);
    tp->t_flags |= PASS8;

    bcopy((caddr_t) &kmap_fi, (caddr_t) umap, sizeof(*umap));
    arg = (caddr_t) umap;
    check("load", iteioctl(dev, ITEIOCSKMAP, (caddr_t) &arg, 0) == 0);

    tclear();
    tap(0x1a); tap(0x29); tap(0x2a); with(0x60, 0x1a);
    checkin("letters", "\345\366\344\305");
    tclear();
    itekbd_key(0x62, 0);
    tap(0x29); tap(0x20);
    itekbd_key(0x62, 1);
    checkin("caps", "\326A");
    tclear();
    tap(0x2b); with(0x60, 0x2b); tap(0x30); with(0x60, 0x30);
    tap(0x0b); with(0x60, 0x07); with(0x60, 0x02); tap(0x3a);
    checkin("symbols", "'*<>+/\"-");
    tclear();
    with(0x65, 0x02); with(0x65, 0x08); with(0x65, 0x0a); with(0x65, 0x0b);
    with(0x65, 0x30);
    checkin("altgr", "@[}\\|");
    tclear();
    tap(0x0c); tap(0x12);
    with(0x60, 0x0c); tap(0x20);
    tap(0x1b); tap(0x16);
    with(0x60, 0x1b); tap(0x18);
    with(0x64, 0x1b); tap(0x36);
    checkin("dead", "\351\340\374\364\361");

    /* The map in use, read back. */
    bzero((caddr_t) uget, sizeof(*uget));
    arg = (caddr_t) uget;
    check("get", iteioctl(dev, ITEIOCGKMAP, (caddr_t) &arg, 0) == 0);
    check("get fi", bcmp((caddr_t) uget, (caddr_t) &kmap_fi, sizeof(*uget)) == 0);

    /* A key past the modes, or a terminal key past libvterm's: refused. */
    umap->key[KM_PLAIN][0x1a].mode = KM_FN + 1;
    arg = (caddr_t) umap;
    check("bad mode", iteioctl(dev, ITEIOCSKMAP, (caddr_t) &arg, 0) == EINVAL);
    tclear();
    tap(0x1a);
    checkin("us after bad", "[");
    umap->key[KM_PLAIN][0x1a].mode = KM_KEY;
    umap->key[KM_PLAIN][0x1a].code = 200;
    check("bad key", iteioctl(dev, ITEIOCSKMAP, (caddr_t) &arg, 0) == EINVAL);
    bzero((caddr_t) uget, sizeof(*uget));
    arg = (caddr_t) uget;
    check("get us", iteioctl(dev, ITEIOCGKMAP, (caddr_t) &arg, 0) == 0 &&
        bcmp((caddr_t) uget, (caddr_t) &kmap_us, sizeof(*uget)) == 0);

    /* Kernel addresses are not the caller's. */
    arg = (caddr_t) &kmap_fi;
    check("efault", iteioctl(dev, ITEIOCSKMAP, (caddr_t) &arg, 0) == EFAULT);
    arg = (caddr_t) USER_DATA_END - 16;
    check("efault end", iteioctl(dev, ITEIOCGKMAP, (caddr_t) &arg, 0) == EFAULT);

    report("itekbdmap");
    return 0;
}
