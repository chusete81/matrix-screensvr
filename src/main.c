#include "config.h"
#include "keyboard.h"
#include "timer.h"
#include "video.h"

static int handle_key(unsigned int key)
{
    (void)key;
    return 1;
}

void main(void)
{
    int quit;

    video_init();
    keyboard_init();
    keyboard_clear();
    timer_start(TICK_HZ);

    quit = 0;
    while (!quit) {
        timer_tick_pending();
        if (keyboard_has_key()) {
            quit = handle_key(keyboard_read_key());
        }
    }

    timer_stop();
    keyboard_exit();
    video_shutdown();
}
