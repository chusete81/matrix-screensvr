#include "rng.h"

#include <i86.h>

/* Estado del xorshift de 16 bits (7, 9, 8): periodo 65535, nunca cero. */
static unsigned int rng_state = 1;

/* Parte alta de value * range (MUL de 16x16 bits del 8088, sin __U4M). */
unsigned int mul_high(unsigned int value, unsigned int range);
#pragma aux mul_high = \
    "mul dx" \
    parm [ax] [dx] \
    value [dx] \
    modify exact [ax dx] \
    nomemory;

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
    rng_state = registers.x.dx;
    if (rng_state == 0) {
        rng_state = 1;
    }
}

int random_range(int minimum, int maximum)
{
    unsigned int range;
    int swap;

    if (minimum > maximum) {
        swap = minimum;
        minimum = maximum;
        maximum = swap;
    }

    rng_state ^= rng_state << 7;
    rng_state ^= rng_state >> 9;
    rng_state ^= rng_state << 8;

    /* range == 0 equivale a 65536 valores: se devuelve el estado tal cual. */
    range = (unsigned int)maximum - (unsigned int)minimum + 1u;
    if (range == 0) {
        return (int)rng_state;
    }
    return minimum + (int)mul_high(rng_state, range);
}
