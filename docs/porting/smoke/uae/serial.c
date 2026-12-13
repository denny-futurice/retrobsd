/*
 * The harness on its own: the ROM starts, the result reaches the serial
 * port (the console the A3000 kernel will use) and ExitEmu ends WinUAE.
 */
#include "uae.h"

void start(void)
{
    result = "uae-serial ok";
}
