/*
 * Board interface (D72).  The common m68k code calls these; each board
 * implements them in sys/m68k/<board>/.  The clock entry points,
 * clkstart(), clockintr(), udelay(), sc_msec(), inittodr() and
 * resettodr(), are also the board's and are declared with the rest of
 * the kernel.
 */
#ifndef _MACHINE_BOARD_H_
#define _MACHINE_BOARD_H_

struct trapframe;

/*
 * Early machine setup, from startup() with interrupts masked: mask every
 * interrupt source, size the memory into physmem, make the console usable.
 */
void board_startup(void);

/*
 * Print the CPU, FPU and memory line at configuration time.
 */
void board_identify(void);

/*
 * An interrupt at CPU level 1 to 7, entered with all interrupts masked:
 * run the handler of every pending source.
 */
void board_intr(struct trapframe *tf, int level);

/*
 * Stop or restart the machine, with interrupts masked.
 */
void board_halt(void) __attribute__((noreturn));
void board_reset(void) __attribute__((noreturn));

/*
 * Set by the board to copy the console output to serial unit 0 too, when
 * the console is another device (D92).  The board initialises the port.
 */
extern int cons_uartcopy;

#endif /* _MACHINE_BOARD_H_ */
