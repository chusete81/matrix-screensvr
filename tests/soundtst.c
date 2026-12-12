#include <stdio.h>
#include <conio.h>

#include "..\src\sound.c"

extern unsigned int sound_status(void);
#pragma aux sound_status value [ax] modify exact [ax]

static FILE *results;
static int failures;

static void check(int condition, char *name)
{
    if (!condition) {
        fprintf(results, "FAIL: %s\n", name);
        ++failures;
    }
}

static unsigned long bios_ticks(void)
{
    union REGS registers;

    registers.x.ax = 0;
    int86(0x1A, &registers, &registers);
    return ((unsigned long)registers.x.cx << 16) | registers.x.dx;
}

static int wait_state(unsigned int state)
{
    unsigned int index;

    for (index = 0; index < 30000; ++index) {
        if (sound_status() == state) {
            return 1;
        }
    }
    return 0;
}

static void test_beep(void)
{
    void (__interrupt __far *original_handler)(void);
    unsigned long started;
    unsigned int control_bits;
    int repeat;

    check(LIMIT_BEEP_HZ == 1568 && BEEP_DIVISOR == 761,
          "1568 Hz uses nearest PIT divisor 761");
    original_handler = _dos_getvect(0x1C);
    sound_init();
    sound_init();
    check(_dos_getvect(0x1C) != original_handler,
          "initialization installs system tick handler");
    control_bits = inp(0x61) & 0x0C;
    for (repeat = 0; repeat < 3; ++repeat) {
        sound_beep();
        check(wait_state(2), "queued beep starts on system tick");
        started = bios_ticks();
        check((inp(0x61) & 3) == 3, "PIT channel two drives speaker");
        check(wait_state(0), "beep stops without main-loop polling");
        check(bios_ticks() - started == 1,
              "speaker sounds for exactly one BIOS tick");
        check((inp(0x61) & 3) == 0, "speaker is muted after tick");
        check((inp(0x61) & 0x0C) == control_bits,
              "speaker writes preserve other writable control bits");
    }
    sound_beep();
    sound_beep();
    check(wait_state(2), "repeated pending beeps start one tone");
    sound_beep();
    check(wait_state(2), "active beep retriggers at next system tick");
    started = bios_ticks();
    check((inp(0x61) & 3) == 3, "retrigger keeps speaker enabled");
    check(wait_state(0) && bios_ticks() - started == 1,
          "retrigger ends one complete tick after next system tick");
    started = bios_ticks();
    while (bios_ticks() == started) {
    }
    check(sound_status() == 0 && (inp(0x61) & 3) == 0,
          "repeated requests do not leave queued tones");
    sound_beep();
    sound_stop();
    check(sound_status() == 0 && (inp(0x61) & 3) == 0,
          "exit cancels pending beep");
    check(_dos_getvect(0x1C) == original_handler,
          "exit restores original system tick vector");
    sound_init();
    sound_beep();
    check(wait_state(2), "beep starts after reinitialization");
    sound_stop();
    check(sound_status() == 0 && (inp(0x61) & 3) == 0,
          "exit mutes active beep immediately");
    sound_stop();
    sound_beep();
    check(sound_status() == 0 && _dos_getvect(0x1C) == original_handler,
          "stopped module stays silent and repeated exit preserves vector");
}

void main(void)
{
    results = fopen("SOUNDTST.TXT", "w");
    if (results == NULL) {
        return;
    }
    test_beep();
    if (failures == 0) {
        fprintf(results, "PASS\n");
    } else {
        fprintf(results, "FAILURES: %d\n", failures);
    }
    fclose(results);
}
