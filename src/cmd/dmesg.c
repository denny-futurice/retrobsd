/*
 * dmesg - print the kernel messages that have not been read yet.
 *
 * Reads /dev/klog until it is empty; the log driver discards what it
 * returns, so a second dmesg prints only newer messages.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char buf[512];
    int fd, n;

    fd = open("/dev/klog", O_RDONLY | O_NDELAY);
    if (fd < 0) {
        perror("/dev/klog");
        exit(1);
    }
    while ((n = read(fd, buf, sizeof buf)) > 0)
        if (write(1, buf, n) != n) {
            perror("write");
            exit(1);
        }
    if (n < 0 && errno != EWOULDBLOCK) {
        perror("/dev/klog");
        exit(1);
    }
    exit(0);
}
