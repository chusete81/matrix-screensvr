#include <stdio.h>
#include <i86.h>

#include "..\src\video.h"

#define PASSES 10

static volatile unsigned long far *bios_ticks;

static unsigned long wait_tick_edge(void)
{
    unsigned long start;

    start = *bios_ticks;
    while (*bios_ticks == start) {
    }
    return *bios_ticks;
}

void main(void)
{
    FILE *results;
    volatile unsigned char far *vram;
    unsigned long start;
    unsigned long end;
    unsigned int checksum;
    unsigned int pass;
    unsigned int offset;
    unsigned char column;
    unsigned char row;

    bios_ticks = (volatile unsigned long far *)MK_FP(0x0040, 0x006C);
    vram = (volatile unsigned char far *)MK_FP(0xB800, 0);

    video_init();
    start = wait_tick_edge();
    for (pass = 0; pass < PASSES; ++pass) {
        for (row = 0; row < 25; ++row) {
            for (column = 0; column < 80; ++column) {
                video_put(column, row, (unsigned char)(column + row + pass),
                          (unsigned char)(column ^ row));
            }
        }
        video_put(80, 0, 'X', 0x07);
        video_put(0, 25, 'X', 0x07);
    }
    end = *bios_ticks;

    checksum = 0;
    for (offset = 0; offset < 4000; ++offset) {
        checksum = (checksum << 1 | checksum >> 15) ^ vram[offset];
    }
    video_shutdown();

    results = fopen("VIDBENCH.TXT", "w");
    if (results == NULL) {
        return;
    }
    fprintf(results, "writes=%u ticks=%lu checksum=%04X\n",
            PASSES * 2000, end - start, checksum);
    fclose(results);
}
