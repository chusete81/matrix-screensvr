#include <stdio.h>
#include <string.h>

#include "config.h"
#include "drops.h"
#include "keyboard.h"
#include "rng.h"
#include "sound.h"
#include "timer.h"
#include "video.h"

static int quit_pending;

static int handle_key(unsigned int key)
{
    switch (key) {
    case 0x4800:
        if (drops_adjust_density(DENSITY_STEP)) {
            sound_beep();
        }
        return 0;
    case 0x5000:
        if (drops_adjust_density(-DENSITY_STEP)) {
            sound_beep();
        }
        return 0;
    }
    switch (key & 0x00FF) {
    case '+':
        if (timer_adjust_hz(TICK_HZ_STEP)) {
            sound_beep();
        }
        return 0;
    case '-':
        if (timer_adjust_hz(-TICK_HZ_STEP)) {
            sound_beep();
        }
        return 0;
    case 'c':
    case 'C':
        drops_cycle_color();
        timer_reset_color_cycle();
        return 0;
    case 'r':
    case 'R':
        drops_reset_settings();
        timer_set_hz(TICK_HZ);
        timer_reset_color_cycle();
        return 0;
    case 'q':
    case 'Q':
        drops_request_quit();
        timer_set_hz(TICK_HZ_MAX);
        quit_pending = 1;
        return 0;
    case ' ':
        drops_toggle_rain();
        return 0;
    }
    return 1;
}

int main(int argc, char *argv[])
{
    int quit;
    int tick_pending;

    if (argc > 1 && strcmp(argv[1], "-v") == 0) {
        fprintf(stderr,
                "\nMatrix screensaver by Chusete (2026) - Build: %s %s\n",
                __DATE__, __TIME__);
        fprintf(stderr,
                "\nHelp:\n"
                "  Up / Down        Increase/decrease density\n"
                "   + / -           Increase/decrease speed\n"
                "   Space           Switch ON/OFF rain\n"
                "     c             Change the color of new drops\n"
                "     r             Reset initial settings\n"
                "     q             Stop rain and exit\n"
                "  Any other key    Exit immediately\n");
        return 0;
    }

    video_init();
    keyboard_init();
    keyboard_clear();
    rng_seed();
    drops_init();
    timer_start(TICK_HZ);
    sound_init();

    quit = 0;
    while (!quit) {
        tick_pending = timer_tick_pending();
        while (timer_color_cycle_pending()) {
            drops_cycle_color();
        }
        if (tick_pending) {
            drops_draw();
            drops_update();
        }
        if (quit_pending && drops_is_empty()) {
            quit = 1;
        }
        if (keyboard_has_key()) {
            quit = handle_key(keyboard_read_key());
            if (quit_pending && drops_is_empty()) {
                quit = 1;
            }
        }
    }

    sound_stop();
    timer_stop();
    keyboard_exit();
    video_shutdown();
    return 0;
}
