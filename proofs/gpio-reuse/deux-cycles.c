/* Two-cycle GPIO client (deux-cycles = two cycles; resultat = result). */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "public/rpi_gpio.h"

int main(void)
{
    int resultat = EXIT_SUCCESS;
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("client: pid=%ld\n", (long)getpid());

    for (int cycle = 1; cycle <= 2; ++cycle) {
        int setup = rpi_gpio_setup(17, GPIO_OUT);
        int cleanup = rpi_gpio_cleanup();
        printf("cycle %d setup=%d cleanup=%d\n", cycle, setup, cleanup);
        if (setup != GPIO_SUCCESS || cleanup != GPIO_SUCCESS)
            resultat = EXIT_FAILURE;
    }
    return resultat;
}
