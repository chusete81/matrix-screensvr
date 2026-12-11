#include "rng.h"

#include <i86.h>
#include <stdlib.h>

void rng_seed(void)
{
    union REGS registers;

    registers.x.ax = 0;
    registers.x.bx = 0;
    registers.x.cx = 0;
    registers.x.dx = 0;
    registers.x.si = 0;
    registers.x.di = 0;
    registers.x.cflag = 0;
    int86(0x1A, &registers, &registers);
    srand(registers.x.dx);
}

int random_range(int minimum, int maximum)
{
    int range;

    if (minimum > maximum) {
        range = minimum;
        minimum = maximum;
        maximum = range;
    }

    range = maximum - minimum + 1;
    return minimum + rand() % range;
}
