#include <stdio.h>

#include "..\src\drops.c"
#include "..\src\timer.c"
#define main animation_main
#include "..\src\main.c"
#undef main

static FILE *results;
static int failures;

static void check(int condition, char *name)
{
    if (!condition) {
        fprintf(results, "FAIL: %s\n", name);
        ++failures;
    }
}

static void test_density_keys(void)
{
    int index;

    drops_init();
    check(handle_key(0x4800) == 0 && density == 55,
          "up changes density without quitting");
    check(handle_key(0x5000) == 0 && density == 50,
          "down changes density without quitting");
    for (index = 0; index < 30; ++index) {
        check(handle_key(0x5000) == 0, "repeated down never quits");
    }
    check(density == 1, "repeated down clamps at one");
    check(handle_key(0x4800) == 0 && density == 6,
          "up from lower limit adds five");
    for (index = 0; index < 30; ++index) {
        check(handle_key(0x4800) == 0, "repeated up never quits");
    }
    check(density == 100, "repeated up clamps at one hundred");
}

static void test_exit_keys(void)
{
    static unsigned int keys[] = {
        0x4838, 0x5032, 0x4B00, 0x4D00, 0x011B, 0x0000, 0x2E03,
        0x1E61, 0x0D3D, 0x0C5F, 0x3B00
    };
    unsigned int index;
    int mode;

    drops_init();
    timer_start(TICK_HZ);
    for (mode = 0; mode < 2; ++mode) {
        for (index = 0; index < sizeof(keys) / sizeof(keys[0]); ++index) {
            check(handle_key(keys[index]) != 0, "unassigned key quits");
            check(density == DENSITY, "exit key preserves density");
            check(timer_frequency == TICK_HZ, "exit key preserves frequency");
            check(head_color == HEAD_COLOR && rain_enabled == !mode,
                  "exit key preserves color and rain mode");
        }
        drops_toggle_rain();
    }
    timer_stop();
}

static void test_color_and_rain_keys(void)
{
    int index;
    unsigned long saved_ticks;

    drops_init();
    timer_start(TICK_HZ_MIN);
    accumulator = 100;
    saved_ticks = previous_ticks;
    check(handle_key(0x2E63) == 0 && head_color == 0x0B,
          "lowercase c selects cyan");
    check(handle_key(0x2E43) == 0 && head_color == 0x0C,
          "uppercase C selects next color");
    for (index = 0; index < 5; ++index) {
        check(handle_key(0x2E63) == 0, "repeated color key never quits");
    }
    check(head_color == HEAD_COLOR, "color keys cycle back to green");
    check(handle_key(0x3920) == 0 && !rain_enabled,
          "space disables rain without quitting");
    check(handle_key(0x4800) == 0 && density == 55,
          "up remains active while rain is off");
    check(handle_key(0x5000) == 0 && density == 50,
          "down remains active while rain is off");
    check(handle_key(0x0D2B) == 0 && timer_frequency == 2,
          "plus remains active while rain is off");
    check(handle_key(0x0C2D) == 0 && timer_frequency == 1,
          "minus remains active while rain is off");
    check(handle_key(0x2E43) == 0 && head_color == 0x0B && !rain_enabled,
          "color remains active while rain is off");
    check(accumulator == 100 && previous_ticks == saved_ticks &&
          timer_running, "new controls preserve timer at one Hz");
    check(handle_key(0x3920) == 0 && rain_enabled &&
          density == 50 && timer_frequency == 1 && head_color == 0x0B,
          "second space restores rain and preserves settings");
    check(drop_count == 0 && pending_write_count == 0,
          "new controls do not force births");
    timer_stop();
}

static void test_frequency_keys(void)
{
    int index;
    unsigned long saved_ticks;

    drops_init();
    timer_start(TICK_HZ);
    accumulator = 100;
    saved_ticks = previous_ticks;
    check(handle_key(0x0D2B) == 0 && timer_frequency == 9,
          "main plus increases frequency without quitting");
    check(handle_key(0x0C2D) == 0 && timer_frequency == 8,
          "main minus decreases frequency without quitting");
    check(handle_key(0x4E2B) == 0 && timer_frequency == 9,
          "keypad plus increases frequency");
    check(handle_key(0x4A2D) == 0 && timer_frequency == 8,
          "keypad minus decreases frequency");
    for (index = 0; index < 30; ++index) {
        check(handle_key(0x4A2D) == 0, "repeated minus never quits");
    }
    check(timer_frequency == 1, "minus clamps at one Hz");
    for (index = 0; index < 30; ++index) {
        check(handle_key(0x4E2B) == 0, "repeated plus never quits");
    }
    check(timer_frequency == 18, "plus clamps at eighteen Hz");
    check(accumulator == 100 && previous_ticks == saved_ticks &&
          timer_running, "frequency keys preserve timer phase");
    check(density == DENSITY, "frequency keys preserve density");
    check(handle_key(0x4800) == 0 && timer_frequency == 18,
          "density key preserves frequency");
    timer_stop();
}

void main(void)
{
    results = fopen("CONTROLS.TXT", "w");
    if (results == NULL) {
        return;
    }

    test_density_keys();
    test_frequency_keys();
    test_color_and_rain_keys();
    test_exit_keys();
    if (failures == 0) {
        fprintf(results, "PASS\n");
    } else {
        fprintf(results, "FAILURES: %d\n", failures);
    }
    fclose(results);
}
