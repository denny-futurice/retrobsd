#include <sys/param.h>
#include <sys/systm.h>
#include <sys/map.h>
#include <sys/inode.h>
#include <sys/types.h>
#include <sys/user.h>
#include <machine/frame.h>
#include <sys/proc.h>
#include <sys/buf.h>
#include <sys/namei.h>
#include <sys/fs.h>
#include <sys/mount.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/exec.h>
#include <sys/dir.h>
#include <sys/uio.h>
#include <machine/debug.h>

/*
 * How memory is set up.
 *
 * var a:
 * USER_DATA_END: !----------!
 *                ! +P_ssize ! stack
 * p_saddr ->     ¡----------!
 *
 *                !----------!
 *                ! +P_dsize ! .data + .bss + heap
 * P_daddr ->     !----------!
 *
 * var b:
 *
 * USER_DATA_END: !--------!
 *                ! +ssize ! stack
 * saddr ->       ¡--------!
 *                ! +hsize ! heap
 * haddr ->       !--------!
 *                ! +dsize ! .data + .bss
 * daddr ->       !--------!
 *                ! +tsize ! .text
 * taddr ->       !--------!
 * paddr -> +psize
 *
 * var c:
 *                !--------!
 *                ! +tsize ! .text (read only section)
 * taddr ->       !--------!
 *                ! +ssize ! stack
 * saddr ->       ¡--------!
 *                ! +hsize ! heap
 * haddr ->       !--------!
 *                ! +dsize ! .data + .bss
 * daddr ->       !--------!
 * paddr -> +psize
 */

/*
 * Set up user memory.
 *
 * The following is a key to top of the stack and the variables used.
 *
 *  topp->      [argv]      top word for /bin/ps
 *               <0>
 *                n
 *                g
 *                r
 *                a
 *               ...
 *               <0>
 *                0
 *                g
 *                r
 *  ucp ->        a
 *               [0]
 *              [envn]
 *               ...
 *  envp ->     [env0]
 *               [0]
 *              [argn]      ptr to argn
 *               ...
 *  argp ->     [arg0]      ptr to arg0
 *    sp ->     [argc]
 *
 * The m68k layout of V7 and 2.11BSD (D30): crt0 finds argc at sp, argv
 * at sp + 4 and envp after the null pointer that ends argv.
 */
void exec_setupstack(unsigned entryaddr, struct exec_params *epp)
{
    int i, error;
    u_int len;
    char *ucp;
    char **argp, **envp, ***topp;

    DEBUG("exec_setupstack:\n");

    /*
     * Set up top of stack structure as above.  The arguments are kernel
     * copies; everything goes to the user stack through suword/copyout.
     */
    topp = (char ***)(epp->stack.vaddr + epp->stack.len - NBPW);            /* Last word of RAM */
    ucp = (char *)((unsigned)topp - roundup(epp->envbc + epp->argbc,NBPW)); /* arg string space */
    envp = (char **)(ucp - (epp->envc+1)*NBPW); /* Make place for envp[...], +1 for the 0 */
    argp = envp - (epp->argc+1);                /* Make place for argv[...] */
    error = suword((caddr_t)(argp - 1), epp->argc);
    u.u_frame->tf_regs[15] = (int)(argp - 1);   /* sp := &argc */
    error |= suword((caddr_t)topp, (int)argp);  /* for /bin/ps */

    /*
     * copy the arguments into the structure
     */
    for (i = 0; i < epp->argc; i++) {
        len = strlen(epp->argp[i]) + 1;
        error |= suword((caddr_t)&argp[i], (int)ucp);
        error |= copyout(epp->argp[i], ucp, len);
        ucp += len;
    }
    error |= suword((caddr_t)&argp[epp->argc], 0);

    for (i = 0; i < epp->envc; i++) {
        len = strlen(epp->envp[i]) + 1;
        error |= suword((caddr_t)&envp[i], (int)ucp);
        error |= copyout(epp->envp[i], ucp, len);
        ucp += len;
    }
    error |= suword((caddr_t)&envp[epp->envc], 0);

    ucp = (caddr_t)roundup((unsigned)ucp, NBPW);
    if (error || (caddr_t)ucp != (caddr_t)topp) {
        DEBUG("Copying of arg list went wrong, ucp=%#x, topp=%#x\n", ucp, topp);
        panic("exec check");
    }

    u.u_frame->tf_pc = entryaddr;
    DEBUG("Setting up new PC=%#x\n", entryaddr);

    /*
     * Remember file name for accounting.
     */
    if (epp->argc > 0)
        (void) copystr(epp->argp[0], u.u_comm, MAXCOMLEN, 0);
    else
        u.u_comm[0] = 0;
}

/*
 * A simple memory allocator used within exec code using file buffers as storage.
 * Will return NULL if allocation is not possible.
 * Total max memory allocatable is MAXALLOCBUF*MAXBSIZE
 * Max size of allocatable chunk is MAXBSIZE
 *
 * All memory allocated with this function will be freed by a call
 * to exec_alloc_freeall()
 */
void *exec_alloc(int size, int ru, struct exec_params *epp)
{
    char *cp;
    int i;

    for (i = 0; i < MAXALLOCBUF; i++)
        if (MAXBSIZE - (ru<=1?epp->alloc[i].fill:roundup(epp->alloc[i].fill,ru)) >= size)
            break;
    if (i == MAXALLOCBUF)
        return NULL;
    if (epp->alloc[i].bp == NULL) {
        if ((epp->alloc[i].bp = geteblk()) == NULL) {
            DEBUG("exec_alloc: no buf\n");
            return NULL;
        }
    }
    if (ru > 1)
        epp->alloc[i].fill = roundup(epp->alloc[i].fill, ru);
    cp = epp->alloc[i].bp->b_addr + epp->alloc[i].fill;
    epp->alloc[i].fill += size;
    bzero (cp, size);
    return cp;
}

/*
 * this will deallocate all memory allocated by exec_alloc
 */
void exec_alloc_freeall(struct exec_params *epp)
{
    int i;
    for (i = 0; i < MAXALLOCBUF; i++) {
        if (epp->alloc[i].bp) {
            brelse(epp->alloc[i].bp);
            epp->alloc[i].bp = NULL;
            epp->alloc[i].fill = 0;
        }
    }
}

/*
 * Establish memory for the image based on the
 * values picked up from the executable file and stored
 * in the exec params block.
 */
int exec_estab(struct exec_params *epp)
{
    DEBUG("text =  %#x..%#x, len=%d\n", epp->text.vaddr, epp->text.vaddr+epp->text.len, epp->text.len);
    DEBUG("data =  %#x..%#x, len=%d\n", epp->data.vaddr, epp->data.vaddr+epp->data.len, epp->data.len);
    DEBUG("bss =   %#x..%#x, len=%d\n", epp->bss.vaddr, epp->bss.vaddr+epp->bss.len, epp->bss.len);
    DEBUG("heap =  %#x..%#x, len=%d\n", epp->heap.vaddr, epp->heap.vaddr+epp->heap.len, epp->heap.len);
    DEBUG("stack = %#x..%#x, len=%d\n", epp->stack.vaddr, epp->stack.vaddr+epp->stack.len, epp->stack.len);

    /*
     * Right now we can only handle the simple original a.out
     * case, so we double check for that case here.
     */
    if (epp->text.vaddr != NO_ADDR || epp->data.vaddr == NO_ADDR
        || epp->data.vaddr != (caddr_t)USER_DATA_START || epp->stack.vaddr != (caddr_t)USER_DATA_END - epp->stack.len)
        return ENOMEM;

    /*
     * Try out for overflow
     */
    if (epp->text.len + epp->data.len + epp->bss.len + epp->heap.len + epp->stack.len > MAXMEM)
        return ENOMEM;

    /*
     * Check for bss and data addresses over limit
    */
    if (epp->data.vaddr + epp->data.len > (caddr_t)USER_DATA_END
        || epp->bss.vaddr+epp->bss.len > (caddr_t)USER_DATA_END)
        return ENOMEM;

    if (roundup((unsigned)epp->data.vaddr + epp->data.len, NBPW) != roundup((unsigned)epp->bss.vaddr, NBPW)) {
        DEBUG(".bss do not follow .data\n");
        return ENOMEM;
    }

    /*
     * Allocate core at this point, committed to the new image.
     */
    u.u_prof.pr_scale = 0;
    if (u.u_procp->p_flag & SVFORK)
        endvfork();
    u.u_procp->p_dsize = epp->data.len + epp->bss.len;
    u.u_procp->p_daddr = (size_t)epp->data.vaddr;
    u.u_procp->p_ssize = epp->stack.len;
    u.u_procp->p_saddr = (size_t)epp->stack.vaddr;

    DEBUG("core allocation: \n");
    DEBUG("daddr =%#x..%#x\n", u.u_procp->p_daddr, u.u_procp->p_daddr + u.u_procp->p_dsize);
    DEBUG("saddr =%#x..%#x\n", u.u_procp->p_saddr, u.u_procp->p_saddr + u.u_procp->p_ssize);
    return 0;
}


/*
 * Copy one argument string into the exec buffers: from user memory, or
 * from the kernel for the interpreter name and argument.  Returns 0,
 * EFAULT, or -1 when the buffers are full (the list is cut short).
 */
static int exec_copyarg(caddr_t ap, enum uio_seg seg, struct exec_params *epp,
    char **cpp, unsigned *lenp)
{
    caddr_t cp;
    int l, c;

    if (seg == UIO_USERSPACE) {
        for (l = 0; (c = fubyte(ap + l)) != 0; l++)
            if (c < 0)
                return EFAULT;
        l++;
    } else
        l = strlen(ap) + 1;
    if ((cp = exec_alloc(l, 1, epp)) == NULL)
        return -1;
    if (seg == UIO_USERSPACE) {
        if (copyinstr(ap, cp, l, lenp) != 0)
            return EFAULT;
    } else if (copystr(ap, cp, l, lenp) != 0)
        return -1;
    *cpp = cp;
    return 0;
}

/*
 * Count the entries of a user argv[] or envp[] array.
 */
static int exec_countargs(char **argp, int *argcp)
{
    char *ap;
    int argc = 0;

    if (argp != NULL) {
        for (;; argc++) {
            if (copyin((caddr_t)&argp[argc], (caddr_t)&ap, sizeof ap))
                return EFAULT;
            if (ap == NULL)
                break;
        }
    }
    *argcp = argc;
    return 0;
}

/*
 * Save argv[] and envp[]
 */
int exec_save_args(struct exec_params *epp)
{
    unsigned len;
    caddr_t cp;
    int argc, error, i;
    char **argp, *ap;
    enum uio_seg seg;

    epp->argc = epp->envc = 0;
    epp->argbc = epp->envbc = 0;

    argp = epp->userargp;
    if ((error = exec_countargs(argp, &argc)) != 0)
        return error;
    if (epp->sh.interpreted) {
        argc++;
        if (epp->sh.interparg[0])
            argc++;
    }
    if (argc != 0) {
        if ((epp->argp = (char **)exec_alloc(argc * sizeof(char *), NBPW, epp)) == NULL)
            return 0;
        for (;;) {
            /*
             * For a interpreter script, the arg list is changed to
             * #! <interpreter name> <interpreter arg>
             * arg[0] - the interpreter executable name (path)
             * arg[1] - interpreter arg (optional)
             * arg[2 or 1] - script name
             * arg[3 or 2...] - script arg[1...]
             */
            ap = NULL;
            seg = UIO_USERSPACE;
            if (argp) {
                if (copyin((caddr_t)argp, (caddr_t)&ap, sizeof ap))
                    return EFAULT;
                argp++;
            }

            if (epp->sh.interpreted) {
                if (epp->argc == 0) {
                    ap = epp->sh.interpname;
                    seg = UIO_SYSSPACE;
                } else if (epp->argc == 1 && epp->sh.interparg[0]) {
                    ap = epp->sh.interparg;
                    seg = UIO_SYSSPACE;
                    if (argp)
                        --argp;
                } else if ((epp->argc == 1 || (epp->argc == 2 && epp->sh.interparg[0]))) {
                    ap = epp->userfname;
                    if (argp)
                        --argp;
                }
            }
            if (ap == 0)
                break;
            error = exec_copyarg(ap, seg, epp, &cp, &len);
            if (error)
                return error < 0 ? 0 : error;
            epp->argp[epp->argc++] = cp;
            epp->argbc += len;
        }
    }
    argp = epp->userenvp;
    if ((error = exec_countargs(argp, &argc)) != 0)
        return error;
    if (argc != 0) {
        if ((epp->envp = (char **)exec_alloc(argc * sizeof(char *), NBPW, epp)) == NULL)
            return 0;
        for (;;) {
            if (copyin((caddr_t)argp, (caddr_t)&ap, sizeof ap))
                return EFAULT;
            argp++;
            if (ap == 0)
                break;
            error = exec_copyarg(ap, UIO_USERSPACE, epp, &cp, &len);
            if (error)
                return error < 0 ? 0 : error;
            epp->envp[epp->envc++] = cp;
            epp->envbc += len;
        }
    }

    for (i = 0; i < epp->argc; i++)
        DEBUG("arg[%d] = \"%s\"\n", i, epp->argp[i]);

    for (i = 0; i < epp->envc; i++)
        DEBUG("env[%d] = \"%s\"\n", i, epp->envp[i]);
    return 0;
}

void exec_clear(struct exec_params *epp)
{
    char *cp;
    int cc;

    /* clear BSS  */
    if (epp->bss.len > 0)
        bzero((void *)epp->bss.vaddr, epp->bss.len);
    if (epp->heap.len > 0)
        bzero((void *)epp->heap.vaddr, epp->heap.len);
    /* Clear stack */
    bzero((void *)epp->stack.vaddr, epp->stack.len);

    /*
     * set SUID/SGID protections, if no tracing
     */
    if ((u.u_procp->p_flag & P_TRACED) == 0) {
        u.u_uid = epp->uid;
        u.u_procp->p_uid = epp->uid;
        u.u_groups[0] = epp->gid;
    } else
        psignal (u.u_procp, SIGTRAP);
    u.u_svuid = u.u_uid;
    u.u_svgid = u.u_groups[0];

    u.u_tsize = epp->text.len;
    u.u_dsize = epp->data.len + epp->bss.len;
    u.u_ssize = epp->stack.len;

    /*
     * Clear registers and the FPU (D30); exec_setupstack() sets the sp
     * and pc.
     */
    bzero(u.u_frame->tf_regs, sizeof(u.u_frame->tf_regs));
    u.u_frame->tf_sr = 0;
    bzero(&u.u_fpstate, sizeof(u.u_fpstate));
    restorefpu();

    execsigs (u.u_procp);

    /*
     * Clear (close) files
     */
    for (cp = u.u_pofile, cc = 0; cc <= u.u_lastfile; cc++, cp++) {
        if (*cp & UF_EXCLOSE) {
            (void) closef (u.u_ofile [cc]);
            u.u_ofile [cc] = NULL;
            *cp = 0;
        }
    }
    while (u.u_lastfile >= 0 && u.u_ofile [u.u_lastfile] == NULL)
        u.u_lastfile--;
}
