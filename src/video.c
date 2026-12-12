#include <conio.h>
#include <i86.h>

#include "config.h"
#include "video.h"

static unsigned int row_start[VIDEO_ROWS];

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
    unsigned char row;

    registers.h.ah = 0x00;
    registers.h.al = 0x03;
    int86(0x10, &registers, &registers);

    /* Índice de celda (no de byte) del inicio de cada fila. */
    for (row = 0; row < VIDEO_ROWS; ++row) {
        row_start[row] = (unsigned int)row * VIDEO_COLUMNS;
    }
    set_cursor_shape(0x20, 0x00);
}

/* Restaura la pantalla solo mediante BIOS: sin puertos ni escritura en VRAM. */
void video_shutdown(void)
{
    union REGS registers;

    /* Modo texto 80x25 color; el BIOS limpia la pantalla. */
    registers.h.ah = 0x00;
    registers.h.al = 0x03;
    int86(0x10, &registers, &registers);

    set_cursor_shape(0x06, 0x07);

    /* Página visible 0. */
    registers.h.ah = 0x05;
    registers.h.al = 0x00;
    int86(0x10, &registers, &registers);

    set_cursor_position(0, 0);
}

void video_put(unsigned char column, unsigned char row,
               unsigned char symbol, unsigned char attribute)
{
    if (column >= VIDEO_COLUMNS || row >= VIDEO_ROWS) {
        return;
    }

#if CGA_NO_SNOW
    while ((inp(0x03DA) & 0x01) == 0) {
    }
    while ((inp(0x03DA) & 0x01) != 0) {
    }
#endif

    /* Carácter en el byte bajo y atributo en el alto (little-endian). */
    *(volatile unsigned int far *)MK_FP(
        0xB800, (row_start[row] + column) * 2) =
        (unsigned int)symbol | ((unsigned int)attribute << 8);
}
