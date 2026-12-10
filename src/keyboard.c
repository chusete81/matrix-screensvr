#include "keyboard.h"

#include <dos.h>
#include <i86.h>

static void (__interrupt __far *previous_int_1b)(void);
static void (__interrupt __far *previous_int_23)(void);
static int keyboard_active;

extern void __interrupt __far ignore_interrupt(void);

/*
 * INT 16h/AH=01h comunica la disponibilidad de tecla mediante ZF, que
 * int86() no devuelve. Se conserva aquí la palabra de flags del BIOS.
 */
static unsigned int bios_keyboard_flags(void);
#pragma aux bios_keyboard_flags = \
    "mov ah, 01h" \
    "int 16h" \
    "pushf" \
    "pop ax" \
    value [ax] \
    modify [ah]

void keyboard_init(void)
{
    struct SREGS segments;
    void (__interrupt __far *handler)(void);

    if (keyboard_active) {
        return;
    }

    previous_int_1b = _dos_getvect(0x1B);
    previous_int_23 = _dos_getvect(0x23);
    segread(&segments);
    handler = (void (__interrupt __far *)(void))
              MK_FP(segments.cs,
                    FP_OFF((void __near *)ignore_interrupt));
    _dos_setvect(0x1B, handler);
    _dos_setvect(0x23, handler);
    keyboard_active = 1;
}

void keyboard_exit(void)
{
    if (!keyboard_active) {
        return;
    }

    _dos_setvect(0x23, previous_int_23);
    _dos_setvect(0x1B, previous_int_1b);
    keyboard_active = 0;
}

void keyboard_clear(void)
{
    while (keyboard_has_key()) {
        keyboard_read_key();
    }
}

int keyboard_has_key(void)
{
    return (bios_keyboard_flags() & 0x0040) == 0;
}

unsigned int keyboard_read_key(void)
{
    union REGS registers;

    registers.x.ax = 0;
    registers.x.bx = 0;
    registers.x.cx = 0;
    registers.x.dx = 0;
    registers.x.si = 0;
    registers.x.di = 0;
    registers.x.cflag = 0;
    int86(0x16, &registers, &registers);
    return registers.x.ax;
}
