#include <stdio.h>

#include "..\src\drops.c"
#include "..\src\timer.c"
static int beep_count;
static void test_sound_beep(void)
{
    ++beep_count;
}
#define sound_beep test_sound_beep
#define main animation_main
#include "..\src\main.c"
#undef main
#undef sound_beep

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
    check(handle_key(0x4800) == 0 && density == 75,
          "up changes density without quitting");
    check(handle_key(0x5000) == 0 && density == 70,
          "down changes density without quitting");
    for (index = 0; index < 40; ++index) {
        check(handle_key(0x5000) == 0, "repeated down never quits");
    }
    check(density == 1, "repeated down clamps at one");
    check(handle_key(0x4800) == 0 && density == 6,
          "up from lower limit adds five");
    for (index = 0; index < 40; ++index) {
        check(handle_key(0x4800) == 0, "repeated up never quits");
    }
    check(density == DENSITY_MAX, "repeated up clamps at maximum");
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

static void test_quit_keys(void)
{
    drops_init();
    timer_start(TICK_HZ);
    drop_count = 3;
    drops[0].speed = 50;
    drops[1].speed = 75;
    drops[2].speed = 90;

    check(handle_key(0x1071) == 0, "lowercase q starts gradual quit");
    check(!rain_enabled && quit_requested && quit_pending,
          "lowercase q stops rain and marks quit pending");
    check(drops[0].speed == 100 && drops[1].speed == 100 &&
          drops[2].speed == 100,
          "lowercase q sets every live drop to maximum speed");
    check(timer_frequency == TICK_HZ_MAX,
          "lowercase q sets maximum animation frequency");

    drops_init();
    drop_count = 2;
    drops[0].speed = 60;
    drops[1].speed = 80;
    check(handle_key(0x1051) == 0,
          "uppercase Q starts gradual quit");
    check(drops[0].speed == 100 && drops[1].speed == 100,
          "uppercase Q sets every live drop to maximum speed");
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
    check(handle_key(0x4800) == 0 && density == 75,
          "up remains active while rain is off");
    check(handle_key(0x5000) == 0 && density == 70,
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
          density == 70 && timer_frequency == 1 && head_color == 0x0B,
          "second space restores rain and preserves settings");
    check(drop_count == 0 && pending_write_count == 0,
          "new controls do not force births");
    timer_stop();
}

static void test_reset_settings_key(void)
{
    unsigned long saved_ticks;

    drops_init();
    timer_start(TICK_HZ_MIN);
    accumulator = 100;
    saved_ticks = previous_ticks;
    drops_adjust_density(DENSITY_STEP);
    drops_cycle_color();
    drops_toggle_rain();
    drop_count = 1;
    drops[0].head_color = 0x0B;
    queue_write(1, 2, 'A', 0x03);

    check(handle_key(0x1372) == 0, "lowercase r resets settings without quitting");
    check(density == DENSITY && timer_frequency == TICK_HZ &&
          head_color == HEAD_COLOR && rain_enabled,
          "lowercase r restores all defaults");
    check(drops[0].head_color == 0x0B && drop_count == 1 &&
          pending_write_count == 1 && pending_writes[0].attribute == 0x03,
          "reset preserves existing drops and pending writes");
    check(accumulator == 100 && previous_ticks == saved_ticks &&
          timer_running, "reset preserves timer phase");

    drops_adjust_density(DENSITY_STEP);
    drops_cycle_color();
    drops_toggle_rain();
    check(handle_key(0x1352) == 0, "uppercase R resets settings without quitting");
    check(density == DENSITY && timer_frequency == TICK_HZ &&
          head_color == HEAD_COLOR && rain_enabled,
          "uppercase R restores all defaults");

    drops_adjust_density(DENSITY_STEP);
    drops_cycle_color();
    drops_toggle_rain();
    drops_request_quit();
    check(handle_key(0x1372) == 0 && density == DENSITY &&
          timer_frequency == TICK_HZ && head_color == HEAD_COLOR &&
          !rain_enabled,
          "reset does not cancel a pending quit");
    timer_stop();
}

static void test_automatic_color(void)
{
    int index;

    drops_init();
    timer_start(TICK_HZ);
    drop_count = 1;
    drops[0].head_color = HEAD_COLOR;
    queue_write(1, 2, 'A', TRAIL_COLOR);
    color_cycle_ticks = COLOR_CYCLE_TICKS - 1;
    handle_key(0x2E63);
    check(color_cycle_ticks == 0,
          "lowercase c restarts automatic color interval");
    color_cycle_ticks = COLOR_CYCLE_TICKS - 1;
    handle_key(0x2E43);
    check(color_cycle_ticks == 0,
          "uppercase C restarts automatic color interval");
    color_cycle_ticks = COLOR_CYCLE_TICKS - 1;
    handle_key(0x1372);
    check(color_cycle_ticks == 0,
          "lowercase r restarts automatic color interval");
    color_cycle_ticks = COLOR_CYCLE_TICKS - 1;
    handle_key(0x1352);
    check(color_cycle_ticks == 0,
          "uppercase R restarts automatic color interval");
    drops_toggle_rain();
    for (index = 0; index < 7; ++index) {
        color_cycle_ticks = COLOR_CYCLE_TICKS;
        while (timer_color_cycle_pending()) {
            drops_cycle_color();
        }
        check(head_color == (index < 5 ? HEAD_COLOR + index + 1 :
                             index == 5 ? 0x09 : HEAD_COLOR),
              "automatic color follows complete manual color sequence");
    }
    check(!rain_enabled && drop_count == 1 &&
          drops[0].head_color == HEAD_COLOR &&
          pending_write_count == 1 &&
          pending_writes[0].attribute == TRAIL_COLOR,
          "automatic color works with rain off and preserves existing drops");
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
    check(handle_key(0x0D2B) == 0 && timer_frequency == TICK_HZ + 1,
          "main plus increases frequency without quitting");
    check(handle_key(0x0C2D) == 0 && timer_frequency == TICK_HZ,
          "main minus decreases frequency without quitting");
    check(handle_key(0x4E2B) == 0 && timer_frequency == TICK_HZ + 1,
          "keypad plus increases frequency");
    check(handle_key(0x4A2D) == 0 && timer_frequency == TICK_HZ,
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

static void test_clamp_beeps(void)
{
    drops_init();
    timer_start(TICK_HZ);
    beep_count = 0;
    density = DENSITY_MAX - DENSITY_STEP;
    handle_key(0x4800);
    check(density == DENSITY_MAX && beep_count == 0,
          "exact upper density limit is silent");
    handle_key(0x4800);
    check(density == DENSITY_MAX && beep_count == 1,
          "up beyond density limit beeps");
    density = DENSITY_MAX - 1;
    handle_key(0x4800);
    check(density == DENSITY_MAX && beep_count == 2,
          "partial upper density clamp beeps");
    density = DENSITY_MIN + DENSITY_STEP;
    handle_key(0x5000);
    check(density == DENSITY_MIN && beep_count == 2,
          "exact lower density limit is silent");
    handle_key(0x5000);
    check(density == DENSITY_MIN && beep_count == 3,
          "down beyond density limit beeps");
    density = DENSITY_MIN + 1;
    handle_key(0x5000);
    check(density == DENSITY_MIN && beep_count == 4,
          "partial lower density clamp beeps");
    timer_set_hz(TICK_HZ_MAX - 1);
    handle_key(0x4E2B);
    check(timer_frequency == TICK_HZ_MAX && beep_count == 4,
          "exact upper frequency limit is silent");
    handle_key(0x0D2B);
    check(timer_frequency == TICK_HZ_MAX && beep_count == 5,
          "plus beyond frequency limit beeps");
    timer_set_hz(TICK_HZ_MIN + 1);
    handle_key(0x4A2D);
    check(timer_frequency == TICK_HZ_MIN && beep_count == 5,
          "exact lower frequency limit is silent");
    handle_key(0x0C2D);
    check(timer_frequency == TICK_HZ_MIN && beep_count == 6,
          "minus beyond frequency limit beeps");
    handle_key(0x3920);
    handle_key(0x5000);
    check(!rain_enabled && beep_count == 7, "clamp beeps with rain off");
    handle_key(0x1372);
    handle_key(0x2E63);
    handle_key(0x1071);
    handle_key(0x011B);
    check(beep_count == 7, "reset color gradual quit and exit are silent");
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
    test_reset_settings_key();
    test_automatic_color();
    test_exit_keys();
    test_quit_keys();
    test_clamp_beeps();
    if (failures == 0) {
        fprintf(results, "PASS\n");
    } else {
        fprintf(results, "FAILURES: %d\n", failures);
    }
    fclose(results);
}
