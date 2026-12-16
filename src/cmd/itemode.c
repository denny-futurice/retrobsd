/*
 * itemode - show, list or set the screen console's display mode (D93).
 *
 *      itemode                 the current mode
 *      itemode -l              the modes the screen offers
 *      itemode mode [8|16]     switch to a mode, and a font height
 *
 * It works on the screen open as standard input, so another terminal
 * can change it with "itemode mode </dev/ttye0".  A switch clears the
 * screen.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/iteioctl.h>

static void
show(const char *mark, struct itemodeinfo *mi)
{
    printf("%s%-12s %dx%dx%d 8x%d %dx%d\n", mark, mi->im_name, mi->im_width, mi->im_height, mi->im_depth,
        mi->im_font, mi->im_cols, mi->im_rows);
}

static void
fail(const char *what)
{
    if (errno == ENOTTY || errno == ENODEV)
        fprintf(stderr, "itemode: standard input is not the screen\n");
    else
        perror(what);
    exit(1);
}

static void
usage()
{
    fprintf(stderr, "usage: itemode [-l | mode [8|16]]\n");
    exit(2);
}

int
main(int argc, char **argv)
{
    struct itemodeinfo cur, mi;
    int i;

    memset(&cur, 0, sizeof(cur));
    if (ioctl(0, ITEIOCGMODE, &cur) < 0)
        fail("ITEIOCGMODE");

    if (argc == 1) {
        show("", &cur);
        exit(0);
    }
    if (strcmp(argv[1], "-l") == 0) {
        if (argc != 2)
            usage();
        for (i = 0; ; i++) {
            memset(&mi, 0, sizeof(mi));
            mi.im_index = i;
            if (ioctl(0, ITEIOCGMODES, &mi) < 0)
                break;
            show(i == cur.im_index ? "* " : "  ", &mi);
        }
        exit(0);
    }
    if (argv[1][0] == '-' || argc > 3)
        usage();

    memset(&mi, 0, sizeof(mi));
    if (argc == 3) {
        mi.im_font = atoi(argv[2]);
        if (mi.im_font != 8 && mi.im_font != 16)
            usage();
    }
    for (i = 0; ; i++) {
        struct itemodeinfo e;

        memset(&e, 0, sizeof(e));
        e.im_index = i;
        if (ioctl(0, ITEIOCGMODES, &e) < 0) {
            fprintf(stderr, "itemode: no mode %s; itemode -l lists them\n", argv[1]);
            exit(1);
        }
        if (strcmp(e.im_name, argv[1]) == 0)
            break;
    }
    mi.im_index = i;
    if (ioctl(0, ITEIOCSMODE, &mi) < 0)
        fail("ITEIOCSMODE");
    show("", &mi);
    exit(0);
}
