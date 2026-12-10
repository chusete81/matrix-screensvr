#include <conio.h>
#include <i86.h>

#include "config.h"
#include "video.h"

static volatile unsigned char far *video_memory;

static void set_cursor_shape(unsigned char start, unsigned char end)
{
    union REGS registers;

    registers.h.ah = 0x01;
    registers.h.ch = start;
    registers.h.cl = end;
    int86(0x10, &registers, &registers);
}

static void set_cursor_position(unsigned char column, unsigned char row)
{
    union REGS registers;

    registers.h.ah = 0x02;
    registers.h.bh = 0;
    registers.h.dh = row;
    registers.h.dl = column;
    int86(0x10, &registers, &registers);
}

void video_init(void)
{
    union REGS registers;

    registers.h.ah = 0x00;
    registers.h.al = 0x03;
    int86(0x10, &registers, &registers);

    video_memory = (volatile unsigned char far *)MK_FP(0xB800, 0);
    set_cursor_shape(0x20, 0x00);
    video_clear();
}

void video_shutdown(void)
{
    video_clear();
    set_cursor_position(0, 0);
    set_cursor_shape(0x06, 0x07);
}

void video_clear(void)
{
    unsigned char column;
    unsigned char row;

    for (row = 0; row < 25; ++row) {
        for (column = 0; column < 80; ++column) {
            video_put(column, row, ' ', 0x00);
        }
    }
}

void video_put(unsigned char column, unsigned char row,
               unsigned char symbol, unsigned char attribute)
{
    unsigned int offset;

    if (column >= 80 || row >= 25) {
        return;
    }

#if CGA_NO_SNOW
    while ((inp(0x03DA) & 0x01) == 0) {
    }
    while ((inp(0x03DA) & 0x01) != 0) {
    }
#endif

    offset = ((unsigned int)row * 80 + column) * 2;
    video_memory[offset] = symbol;
    video_memory[offset + 1] = attribute;
}
