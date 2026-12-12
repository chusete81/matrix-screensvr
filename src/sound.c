#include "sound.h"
#include "config.h"

#include <dos.h>
#include <i86.h>

#define PIT_CLOCK_HZ 1193182UL
#define BEEP_DIVISOR ((PIT_CLOCK_HZ + LIMIT_BEEP_HZ / 2) / LIMIT_BEEP_HZ)

static void (__interrupt __far *previous_int_1c)(void);
static int sound_active;

extern void __interrupt __far sound_interrupt(void);
extern void sound_chain(unsigned int offset, unsigned int segment);
#pragma aux sound_chain parm [ax] [dx] modify exact []
extern void sound_queue(unsigned int divisor);
#pragma aux sound_queue parm [ax] modify exact []
extern void sound_off(void);
#pragma aux sound_off modify exact [ax]

void sound_init(void)
{
    struct SREGS segments;
    void (__interrupt __far *handler)(void);

    if (sound_active) {
        return;
    }
    previous_int_1c = _dos_getvect(0x1C);
    sound_chain(FP_OFF(previous_int_1c), FP_SEG(previous_int_1c));
    segread(&segments);
    handler = (void (__interrupt __far *)(void))
              MK_FP(segments.cs,
                    FP_OFF((void __near *)sound_interrupt));
    _dos_setvect(0x1C, handler);
    sound_active = 1;
}

void sound_beep(void)
{
    if (sound_active) {
        sound_queue((unsigned int)BEEP_DIVISOR);
    }
}

void sound_stop(void)
{
    if (!sound_active) {
        return;
    }
    sound_off();
    _dos_setvect(0x1C, previous_int_1c);
    sound_active = 0;
}
