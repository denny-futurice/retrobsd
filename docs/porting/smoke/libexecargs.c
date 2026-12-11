/*
 * Exec copies its arguments with copyin and copyinstr (M8): argv, an
 * argument string or envp outside the user region fails with EFAULT and
 * leaves the caller running, instead of being read by plain pointer.
 */
#include "libtest.h"

#define KADDR ((char *) 0x1000)     /* kernel memory, below the window */

int
main(void)
{
    char *argv[] = { "/sbin/init", KADDR, 0 };
    char *envp[] = { KADDR, 0 };
    char *good[] = { "/sbin/init", 0 };

    console();

    errno = 0;
    check(execve("/sbin/init", (char **) KADDR, good) == -1 && errno == EFAULT);
    errno = 0;
    check(execve("/sbin/init", argv, good) == -1 && errno == EFAULT);
    errno = 0;
    check(execve("/sbin/init", good, (char **) KADDR) == -1 && errno == EFAULT);
    errno = 0;
    check(execve("/sbin/init", good, envp) == -1 && errno == EFAULT);

    finish("libexecargs");
    return 0;
}
