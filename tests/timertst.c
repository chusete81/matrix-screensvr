#include <stdio.h>
#include <limits.h>
#include <i86.h>

static unsigned long test_ticks;
static int use_bios;

static int test_int86(int interrupt_number, union REGS *input,
                      union REGS *output)
{
    if (use_bios) {
        return int86(interrupt_number, input, output);
    }
    output->x.cx = (unsigned int)(test_ticks >> 16);
    output->x.dx = (unsigned int)test_ticks;
    return 0;
}

#define int86 test_int86
#include "..\src\timer.c"
#undef int86

static FILE *results;
static int failures;

static void check(int condition, char *name)
{
    if (!condition) {
        fprintf(results, "FAIL: %s\n", name);
        ++failures;
    }
}

static void test_frequency_adjustment(void)
{
    test_ticks = 1234;
    timer_start(TICK_HZ);
    check(timer_frequency == TICK_HZ && timer_running,
          "timer starts at configured frequency");
    accumulator = 100;
    timer_adjust_hz(TICK_HZ_STEP);
    check(timer_frequency == TICK_HZ + 1, "frequency increases by one");
    check(accumulator == 100 && previous_ticks == 1234 && timer_running,
          "adjustment preserves timer phase");
    check(!timer_tick_pending() && accumulator == 100,
          "adjustment does not generate a tick");
    ++test_ticks;
    check(timer_tick_pending() &&
          accumulator == 100 + (TICK_HZ + 1) * 10 - 182,
          "next BIOS tick uses new frequency and preserved phase");
    timer_adjust_hz(-TICK_HZ_STEP);
    check(timer_frequency == TICK_HZ, "frequency decreases by one");
    timer_adjust_hz(-TICK_HZ_STEP);
    check(timer_frequency == TICK_HZ - 1,
          "frequency decreases from initial value");
    timer_adjust_hz(INT_MAX);
    check(timer_frequency == 18, "maximum delta clamps without overflow");
    timer_adjust_hz(TICK_HZ_STEP);
    check(timer_frequency == 18, "upper frequency limit is stable");
    timer_adjust_hz(INT_MIN);
    check(timer_frequency == 1, "minimum delta clamps without overflow");
    timer_adjust_hz(-TICK_HZ_STEP);
    check(timer_frequency == 1, "lower frequency limit is stable");
    timer_adjust_hz(0);
    check(timer_frequency == 1, "zero delta preserves frequency");
    timer_set_hz(INT_MAX);
    check(timer_frequency == 18, "setter clamps upper limit");
    timer_set_hz(INT_MIN);
    check(timer_frequency == 1, "setter clamps lower limit");
    timer_stop();
    timer_adjust_hz(TICK_HZ_STEP);
    check(!timer_running && !timer_tick_pending() &&
          accumulator == 100 + (TICK_HZ + 1) * 10 - 182 &&
          previous_ticks == 1235,
          "adjustment does not restart stopped timer");
}

static void test_tick_rates(void)
{
    int frequency;
    int index;
    int count;

    for (frequency = TICK_HZ_MIN; frequency <= TICK_HZ_MAX; ++frequency) {
        timer_start(frequency);
        count = 0;
        for (index = 0; index < 182; ++index) {
            ++test_ticks;
            count += timer_tick_pending();
            check(!timer_tick_pending(), "same BIOS tick is not repeated");
        }
        check(count == frequency * 10 && accumulator == 0,
              "configured frequency matches exact accumulator rate");
    }
    timer_stop();
}

static void test_bios_integration(void)
{
    int index;
    int seen_tick;

    use_bios = 1;
    timer_start(TICK_HZ_MAX);
    timer_adjust_hz(-TICK_HZ_STEP);
    seen_tick = 0;
    for (index = 0; index < 30000 && !seen_tick; ++index) {
        seen_tick = timer_tick_pending();
    }
    check(seen_tick, "adjusted timer receives real BIOS ticks");
    timer_stop();
    use_bios = 0;
}

void main(void)
{
    results = fopen("TIMERTST.TXT", "w");
    if (results == NULL) {
        return;
    }
    test_frequency_adjustment();
    test_tick_rates();
    test_bios_integration();
    if (failures == 0) {
        fprintf(results, "PASS\n");
    } else {
        fprintf(results, "FAILURES: %d\n", failures);
    }
    fclose(results);
}
