#include "config.h"
#include "drops.h"
#include "keyboard.h"
#include "rng.h"
#include "timer.h"
#include "video.h"

static int handle_key(unsigned int key)
{
    switch (key) {
    case 0x4800:
        drops_adjust_density(DENSITY_STEP);
        return 0;
    case 0x5000:
        drops_adjust_density(-DENSITY_STEP);
        return 0;
    }
    return 1;
}

void main(void)
{
    int quit;

    video_init();
    keyboard_init();
    keyboard_clear();
    rng_seed();
    drops_init();
    timer_start(TICK_HZ);

    quit = 0;
    while (!quit) {
        if (timer_tick_pending()) {
            drops_draw();
            drops_update();
        }
        if (keyboard_has_key()) {
            quit = handle_key(keyboard_read_key());
        }
    }

    timer_stop();
    keyboard_exit();
    video_shutdown();
}
