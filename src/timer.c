#include "timer.h"

#include <i86.h>

#define ANIMATION_THRESHOLD 182

static unsigned long previous_ticks;
static unsigned int accumulator;
static int timer_frequency;
static int timer_running;

static unsigned long read_bios_ticks(void)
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
    return ((unsigned long)registers.x.cx << 16) | registers.x.dx;
}

void timer_start(int frequency)
{
    timer_set_hz(frequency);
    previous_ticks = read_bios_ticks();
    accumulator = 0;
    timer_running = 1;
}

void timer_set_hz(int frequency)
{
    if (frequency < 1) {
        frequency = 1;
    } else if (frequency > 18) {
        frequency = 18;
    }

    timer_frequency = frequency;
}

int timer_tick_pending(void)
{
    unsigned long current_ticks;

    if (!timer_running) {
        return 0;
    }

    current_ticks = read_bios_ticks();
    if (current_ticks == previous_ticks) {
        return 0;
    }

    previous_ticks = current_ticks;

    accumulator += (unsigned int)(timer_frequency * 10);
    if (accumulator >= ANIMATION_THRESHOLD) {
        accumulator -= ANIMATION_THRESHOLD;
        return 1;
    }

    return 0;
}

void timer_stop(void)
{
    timer_running = 0;
}
