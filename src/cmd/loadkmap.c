/*
 * loadkmap - load the screen console's keymap (D95).
 *
 *      loadkmap map            load /share/keymaps/map.kmap, or the file
 *                              map if it has a '/'
 *      loadkmap -s file        save the keymap in use to file
 *
 * It works on the screen open as standard input, like itemode, so
 * another terminal can change it with "loadkmap fi </dev/ttye0".
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/param.h>
#include <sys/iteioctl.h>

#define KMAPDIR "/share/keymaps/"

static struct kmap map;

static void
fail(const char *what)
{
    if (errno == ENOTTY || errno == ENODEV)
        fprintf(stderr, "loadkmap: standard input is not the screen\n");
    else if (errno == EINVAL)
        fprintf(stderr, "loadkmap: %s: not a valid keymap\n", what);
    else
        perror(what);
    exit(1);
}

static void
usage()
{
    fprintf(stderr, "usage: loadkmap map | -s file\n");
    exit(2);
}

int
main(int argc, char **argv)
{
    struct kmap *p = &map;
    char path[MAXPATHLEN];
    char extra;
    int fd, n;

    if (argc == 3 && strcmp(argv[1], "-s") == 0) {
        if (ioctl(0, ITEIOCGKMAP, &p) < 0)
            fail("ITEIOCGKMAP");
        fd = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0 || write(fd, &map, sizeof(map)) != sizeof(map) || close(fd) < 0) {
            perror(argv[2]);
            exit(1);
        }
        exit(0);
    }
    if (argc != 2 || argv[1][0] == '-' || argv[1][0] == '\0')
        usage();

    if (strchr(argv[1], '/'))
        snprintf(path, sizeof(path), "%s", argv[1]);
    else
        snprintf(path, sizeof(path), "%s%s.kmap", KMAPDIR, argv[1]);
    fd = open(path, O_RDONLY);
    if (fd < 0) {
        perror(path);
        exit(1);
    }
    n = read(fd, &map, sizeof(map));
    if (n != sizeof(map) || read(fd, &extra, 1) != 0) {
        fprintf(stderr, "loadkmap: %s: not a keymap of %u bytes\n", path, (unsigned) sizeof(map));
        exit(1);
    }
    close(fd);
    if (ioctl(0, ITEIOCSKMAP, &p) < 0)
        fail(path);
    exit(0);
}
