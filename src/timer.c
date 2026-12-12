#include "timer.h"
#include "config.h"

#include <i86.h>

#define ANIMATION_THRESHOLD 182
#define BIOS_TICKS_PER_DAY 0x1800B0UL
#define COLOR_CYCLE_TICKS (COLOR_CYCLE_SECONDS * 182UL / 10)

static unsigned long previous_ticks;
static unsigned long color_previous_ticks;
static unsigned long color_cycle_ticks;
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
    color_previous_ticks = previous_ticks;
    accumulator = 0;
    color_cycle_ticks = 0;
    timer_running = 1;
}

void timer_set_hz(int frequency)
{
    if (frequency < TICK_HZ_MIN) {
        frequency = TICK_HZ_MIN;
    } else if (frequency > TICK_HZ_MAX) {
        frequency = TICK_HZ_MAX;
    }

    timer_frequency = frequency;
}

int timer_adjust_hz(int delta)
{
    if (delta > TICK_HZ_MAX - timer_frequency) {
        timer_set_hz(TICK_HZ_MAX);
        return 1;
    } else if (delta < TICK_HZ_MIN - timer_frequency) {
        timer_set_hz(TICK_HZ_MIN);
        return 1;
    } else {
        timer_set_hz(timer_frequency + delta);
    }
    return 0;
}

int timer_tick_pending(void)
{
    unsigned long current_ticks;
    unsigned long elapsed_ticks;

    if (!timer_running) {
        return 0;
    }

    current_ticks = read_bios_ticks();
    if (current_ticks == previous_ticks) {
        return 0;
    }

    if (current_ticks < color_previous_ticks) {
        elapsed_ticks = BIOS_TICKS_PER_DAY - color_previous_ticks + current_ticks;
    } else {
        elapsed_ticks = current_ticks - color_previous_ticks;
    }
    color_cycle_ticks += elapsed_ticks;
    color_previous_ticks = current_ticks;
    previous_ticks = current_ticks;

    accumulator += (unsigned int)(timer_frequency * 10);
    if (accumulator >= ANIMATION_THRESHOLD) {
        accumulator -= ANIMATION_THRESHOLD;
        return 1;
    }

    return 0;
}

int timer_color_cycle_pending(void)
{
    if (!timer_running || color_cycle_ticks < COLOR_CYCLE_TICKS) {
        return 0;
    }

    color_cycle_ticks -= COLOR_CYCLE_TICKS;
    return 1;
}

void timer_reset_color_cycle(void)
{
    color_previous_ticks = read_bios_ticks();
    color_cycle_ticks = 0;
}

void timer_stop(void)
{
    timer_running = 0;
}
