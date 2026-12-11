#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

#include "..\src\drops.c"

static unsigned char test_screen[SCREEN_HEIGHT][SCREEN_WIDTH][2];
static FILE *results;
static int failures;

void video_put(unsigned char column, unsigned char row,
               unsigned char symbol, unsigned char attribute)
{
    test_screen[row][column][0] = symbol;
    test_screen[row][column][1] = attribute;
}

static void check(int condition, char *name)
{
    if (!condition) {
        fprintf(results, "FAIL: %s\n", name);
        ++failures;
    }
}

static void clear_test_screen(void)
{
    int column;
    int row;

    for (row = 0; row < SCREEN_HEIGHT; ++row) {
        for (column = 0; column < SCREEN_WIDTH; ++column) {
            test_screen[row][column][0] = ' ';
            test_screen[row][column][1] = 0;
        }
    }
}

static int valid_drop_state(void)
{
    unsigned int index;
    int symbol_index;
    struct drop *drop;

    if (drop_count > MAX_DROPS) {
        return 0;
    }

    for (index = 0; index < drop_count; ++index) {
        drop = &drops[index];
        if (drop->column < 0 || drop->column >= SCREEN_WIDTH ||
            drop->row < 0 || drop->row > 50 ||
            drop->trail_length < TRAIL_MIN ||
            drop->trail_length > TRAIL_MAX ||
            drop->trail_count < 0 ||
            drop->trail_count > drop->trail_length ||
            drop->speed < SPEED_MIN_PCT || drop->speed > 100 ||
            drop->advance < 0 || drop->advance > 99 ||
            drop->head_symbol < 33 || drop->head_symbol > 126) {
            return 0;
        }

        for (symbol_index = 0; symbol_index < drop->trail_count;
             ++symbol_index) {
            if (drop->trail_symbols[symbol_index] < 33 ||
                drop->trail_symbols[symbol_index] > 126) {
                return 0;
            }
        }
    }

    return 1;
}

static void test_random_ranges(void)
{
    int index;
    int value;

    for (index = 0; index < 2000; ++index) {
        value = random_range(5, 5);
        check(value == 5, "random singleton range");

        value = random_range(1, 2);
        check(value >= 1 && value <= 2, "random inclusive range");

        value = random_range(-3, 7);
        check(value >= -3 && value <= 7, "random signed range");

        value = random_range(7, -3);
        check(value >= -3 && value <= 7, "random reversed range");
    }
}

static void test_symbols(void)
{
    int index;

    check(symbol_count == 94, "symbol count");
    for (index = 0; index < symbol_count; ++index) {
        check((unsigned char)symbols[index] == index + 33,
              "printable ASCII symbol sequence");
    }
}

static void test_growth_and_capacity(void)
{
    int index;
    struct drop *drop;

    drops_init();
    density = 2;
    check(drop_count == 0, "drops start empty");
    drops_update();
    check(drop_count >= 1 && drop_count <= 2, "initial population growth");
    check(valid_drop_state(), "initial drop bounds");
    drops_draw();

    drops_init();
    density = 1;
    drop_count = 1;
    drop = &drops[0];
    drop->column = 0;
    drop->row = 0;
    drop->trail_length = TRAIL_MIN;
    drop->trail_count = 0;
    drop->speed = SPEED_MIN_PCT;
    drop->advance = 0;
    drop->head_symbol = 'A';
    drops_update();
    check(drop_count == 1, "no population growth at density limit");

    drops_init();
    density = 100;
    for (index = 0; index < MAX_DROPS + 1; ++index) {
        create_drop();
    }
    check(drop_count == MAX_DROPS, "static drop capacity");
    check(pending_write_count <= MAX_PENDING_WRITES,
          "pending write capacity");
    check(valid_drop_state(), "created drop bounds");
    drops_draw();

    for (index = 0; index < 200; ++index) {
        drops_update();
        check(valid_drop_state(), "drop update invariants");
        check(pending_write_count <= MAX_PENDING_WRITES,
              "update pending write capacity");
        drops_draw();
    }
}

static void test_overwrite_order(void)
{
    drops_init();
    clear_test_screen();
    queue_write(5, 5, 'A', HEAD_COLOR);
    queue_write(5, 5, 'B', TRAIL_COLOR);
    queue_write(5, 5, ' ', 0x00);
    drops_draw();

    check(test_screen[5][5][0] == ' ' &&
          test_screen[5][5][1] == 0,
          "later writes overwrite earlier cells");
}

static void test_density_adjustment(void)
{
    unsigned int index;
    int ticks;
    struct drop saved_drop;

    drops_init();
    check(density == DENSITY, "density starts at configured value");
    check(MAX_DROPS == 110, "configured capacity remains one hundred ten");
    drops_adjust_density(DENSITY_STEP);
    check(density == 55, "density increases by five");
    drops_init();
    drops_adjust_density(-DENSITY_STEP);
    check(density == 45, "density decreases by five");

    density = 5;
    drops_adjust_density(-DENSITY_STEP);
    check(density == 1, "density clamps at one");
    drops_adjust_density(DENSITY_STEP);
    check(density == 6, "density increases from one without rounding");
    density = 96;
    drops_adjust_density(DENSITY_STEP);
    check(density == 100, "density clamps at one hundred");
    drops_adjust_density(DENSITY_STEP);
    check(density == 100, "density stays at upper limit");
    drops_adjust_density(INT_MIN);
    check(density == DENSITY_MIN, "minimum delta clamps without overflow");
    drops_adjust_density(-DENSITY_STEP);
    check(density == DENSITY_MIN, "density stays at lower limit");
    drops_adjust_density(INT_MAX);
    check(density == DENSITY_MAX, "maximum delta clamps without overflow");
    drops_adjust_density(0);
    check(density == DENSITY_MAX, "zero delta preserves density");

    drops_init();
    for (index = 0; index < MAX_DROPS; ++index) {
        create_drop();
        drops[index].row = 0;
        drops[index].speed = 100;
    }
    saved_drop = drops[0];
    drops_adjust_density(-DENSITY_MAX);
    check(drop_count == MAX_DROPS, "density reduction preserves population");
    check(pending_write_count == MAX_DROPS,
          "density reduction preserves pending writes");
    check(drops[0].row == saved_drop.row &&
          drops[0].speed == saved_drop.speed &&
          drops[0].advance == saved_drop.advance &&
          drops[0].head_symbol == saved_drop.head_symbol,
          "density reduction preserves drop state");
    drops_draw();
    drops_update();
    check(drop_count == MAX_DROPS, "excess drops are not removed early");
    check(drops[0].row == 1, "excess drops continue moving");
    drops_draw();
    for (ticks = 0; ticks < SCREEN_HEIGHT + TRAIL_MAX + 1; ++ticks) {
        drops_update();
        drops_draw();
    }
    check(drop_count <= 1, "excess population drains naturally");
    drops_init();
    create_drop();
    drops[0].row = 0;
    drops_adjust_density(DENSITY_MAX);
    drops_update();
    check(drop_count > 1, "higher density resumes creation");
    drops_draw();
    drops_init();
    check(density == DENSITY, "initialization restores density");
}

static void test_trail_and_removal(void)
{
    struct drop *drop;

    drops_init();
    clear_test_screen();
    density = 0;
    drop_count = 1;
    drop = &drops[0];
    drop->column = 10;
    drop->row = 10;
    drop->trail_length = 3;
    drop->trail_count = 0;
    drop->speed = 100;
    drop->advance = 0;
    drop->head_symbol = 'A';

    drops_update();
    drops_draw();
    check(drop->row == 11 && drop->trail_count == 1,
          "trail starts growing after movement");
    check(test_screen[10][10][0] == 'A' &&
          test_screen[10][10][1] == TRAIL_COLOR,
          "old head becomes trail");

    drops_update();
    drops_draw();
    drops_update();
    drops_draw();
    check(drop->trail_count == 3, "trail reaches configured length");

    drops_update();
    drops_draw();
    check(test_screen[10][10][0] == ' ' &&
          test_screen[10][10][1] == 0,
          "expired trail cell is erased");

    drop->row = 27;
    drop->trail_count = 3;
    drop->speed = 100;
    drop->advance = 0;
    drops_update();
    drops_draw();
    check(drop_count == 0, "drop removed after all cells leave screen");
    check(test_screen[24][10][0] == ' ' &&
          test_screen[24][10][1] == 0,
          "last visible trail cell erased on removal");

    density = DENSITY;
}

void main(void)
{
    rng_seed();
    results = fopen("PHASE4.TXT", "w");
    if (results == NULL) {
        return;
    }

    test_random_ranges();
    test_symbols();
    test_growth_and_capacity();
    test_density_adjustment();
    test_overwrite_order();
    test_trail_and_removal();

    if (failures == 0) {
        fprintf(results, "PASS\n");
    } else {
        fprintf(results, "FAILURES: %d\n", failures);
    }

    fclose(results);
}
