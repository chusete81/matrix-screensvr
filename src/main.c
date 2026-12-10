#include "config.h"
#include "video.h"

void main(void)
{
    video_init();

    video_put(39, 12, 'M', HEAD_COLOR);
    video_put(40, 12, 'X', TRAIL_COLOR);

    video_shutdown();
}
