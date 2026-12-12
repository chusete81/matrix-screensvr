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
    check(timer_adjust_hz(INT_MAX), "maximum frequency delta reports clamp");
    check(timer_frequency == 18, "maximum delta clamps without overflow");
    timer_adjust_hz(TICK_HZ_STEP);
    check(timer_frequency == 18, "upper frequency limit is stable");
    check(timer_adjust_hz(INT_MIN), "minimum frequency delta reports clamp");
    check(timer_frequency == 1, "minimum delta clamps without overflow");
    timer_adjust_hz(-TICK_HZ_STEP);
    check(timer_frequency == 1, "lower frequency limit is stable");
    check(!timer_adjust_hz(0), "zero frequency delta reports no clamp");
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

static void test_color_cycle(void)
{
    int frequency;

    check(COLOR_CYCLE_SECONDS == 60 && COLOR_CYCLE_TICKS == 1092UL,
          "automatic color interval is sixty BIOS-clock seconds");
    for (frequency = TICK_HZ_MIN; frequency <= TICK_HZ_MAX; ++frequency) {
        test_ticks = 100;
        timer_start(frequency);
        check(!timer_color_cycle_pending(), "no color change at startup");
        test_ticks += COLOR_CYCLE_TICKS - 1;
        timer_tick_pending();
        check(!timer_color_cycle_pending(),
              "no color change before sixty seconds at any frequency");
        ++test_ticks;
        timer_tick_pending();
        check(timer_color_cycle_pending() && !timer_color_cycle_pending(),
              "one color change at sixty seconds at any frequency");
        timer_tick_pending();
        check(!timer_color_cycle_pending(),
              "same BIOS tick cannot repeat a color change");
    }

    test_ticks = 0;
    timer_start(TICK_HZ);
    test_ticks = COLOR_CYCLE_TICKS / 2;
    timer_tick_pending();
    timer_adjust_hz(1);
    timer_set_hz(TICK_HZ_MIN);
    test_ticks = COLOR_CYCLE_TICKS;
    timer_tick_pending();
    check(timer_color_cycle_pending() && !timer_color_cycle_pending(),
          "frequency changes preserve automatic color deadline");
    test_ticks += COLOR_CYCLE_TICKS * 3 + 17;
    timer_tick_pending();
    check(timer_color_cycle_pending() && timer_color_cycle_pending() &&
          timer_color_cycle_pending() && !timer_color_cycle_pending() &&
          color_cycle_ticks == 17,
          "slow frames preserve elapsed intervals and remainder");
    test_ticks += COLOR_CYCLE_TICKS - 17;
    timer_tick_pending();
    check(timer_color_cycle_pending() && !timer_color_cycle_pending(),
          "next deadline preserves remainder without drift");

    test_ticks = BIOS_TICKS_PER_DAY - 10;
    timer_start(TICK_HZ);
    test_ticks = COLOR_CYCLE_TICKS - 11;
    timer_tick_pending();
    check(!timer_color_cycle_pending(), "midnight preserves elapsed time");
    ++test_ticks;
    timer_tick_pending();
    check(timer_color_cycle_pending() && !timer_color_cycle_pending(),
          "color cycle crosses BIOS midnight rollover");
    test_ticks += COLOR_CYCLE_TICKS;
    timer_tick_pending();
    timer_stop();
    check(!timer_color_cycle_pending(), "stopped timer emits no color cycle");
    timer_start(TICK_HZ);
    check(!timer_color_cycle_pending() && color_cycle_ticks == 0,
          "restart clears pending color cycles");
    timer_stop();
}

static void test_color_cycle_reset(void)
{
    unsigned long saved_ticks;
    unsigned int saved_accumulator;

    test_ticks = 100;
    timer_start(TICK_HZ);
    test_ticks += COLOR_CYCLE_TICKS * 3 / 4;
    timer_tick_pending();
    saved_ticks = previous_ticks;
    saved_accumulator = accumulator;
    ++test_ticks;
    timer_reset_color_cycle();
    check(color_cycle_ticks == 0 && color_previous_ticks == test_ticks,
          "manual reset anchors color interval to current BIOS time");
    check(previous_ticks == saved_ticks && accumulator == saved_accumulator &&
          timer_frequency == TICK_HZ && timer_running,
          "color reset preserves animation clock and frequency");
    timer_tick_pending();
    check(color_cycle_ticks == 0 && !timer_color_cycle_pending(),
          "unpolled time before reset is not counted again");
    test_ticks += COLOR_CYCLE_TICKS / 4;
    timer_tick_pending();
    check(!timer_color_cycle_pending(),
          "old fifteen-second deadline no longer changes color");
    test_ticks += COLOR_CYCLE_TICKS * 3 / 4 - 1;
    timer_tick_pending();
    check(!timer_color_cycle_pending(),
          "reset requires a complete new interval");
    ++test_ticks;
    timer_tick_pending();
    check(timer_color_cycle_pending() && !timer_color_cycle_pending(),
          "automatic change occurs sixty seconds after reset");
    color_cycle_ticks = COLOR_CYCLE_TICKS * 2;
    timer_reset_color_cycle();
    check(!timer_color_cycle_pending(), "reset clears pending color changes");
    timer_stop();
    timer_reset_color_cycle();
    check(!timer_running && !timer_tick_pending(),
          "color reset does not start a stopped timer");
}

void main(void)
{
    results = fopen("TIMERTST.TXT", "w");
    if (results == NULL) {
        return;
    }
    test_frequency_adjustment();
    test_tick_rates();
    test_color_cycle();
    test_color_cycle_reset();
    test_bios_integration();
    if (failures == 0) {
        fprintf(results, "PASS\n");
    } else {
        fprintf(results, "FAILURES: %d\n", failures);
    }
    fclose(results);
}
