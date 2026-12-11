#include <stdio.h>

#include "..\src\drops.c"
#define main animation_main
#include "..\src\main.c"
#undef main

static FILE *results;
static int failures;

static void check(int condition, char *name)
{
    if (!condition) {
        fprintf(results, "FAIL: %s\n", name);
        ++failures;
    }
}

static void test_density_keys(void)
{
    int index;

    drops_init();
    check(handle_key(0x4800) == 0 && density == 55,
          "up changes density without quitting");
    check(handle_key(0x5000) == 0 && density == 50,
          "down changes density without quitting");
    for (index = 0; index < 30; ++index) {
        check(handle_key(0x5000) == 0, "repeated down never quits");
    }
    check(density == 1, "repeated down clamps at one");
    check(handle_key(0x4800) == 0 && density == 6,
          "up from lower limit adds five");
    for (index = 0; index < 30; ++index) {
        check(handle_key(0x4800) == 0, "repeated up never quits");
    }
    check(density == 100, "repeated up clamps at one hundred");
}

static void test_exit_keys(void)
{
    static unsigned int keys[] = {
        0x4838, 0x5032, 0x4B00, 0x4D00, 0x011B, 0x0000, 0x2E03,
        0x1E61, 0x0D2B, 0x0C2D, 0x2E63, 0x2E43, 0x3920
    };
    unsigned int index;

    drops_init();
    for (index = 0; index < sizeof(keys) / sizeof(keys[0]); ++index) {
        check(handle_key(keys[index]) != 0, "unassigned key quits");
        check(density == DENSITY, "exit key preserves density");
    }
}

void main(void)
{
    results = fopen("CONTROLS.TXT", "w");
    if (results == NULL) {
        return;
    }

    test_density_keys();
    test_exit_keys();
    if (failures == 0) {
        fprintf(results, "PASS\n");
    } else {
        fprintf(results, "FAILURES: %d\n", failures);
    }
    fclose(results);
}
