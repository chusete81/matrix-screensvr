#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

#include "..\src\rng.h"
static int test_random_range(int minimum, int maximum);
#define random_range test_random_range
#include "..\src\drops.c"
#undef random_range

static unsigned char test_screen[SCREEN_HEIGHT][SCREEN_WIDTH][2];
static FILE *results;
static int failures;
static int scripted_random;
static int random_calls[512][3];
static int random_call_count;
static int random_call_index;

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

static int test_random_range(int minimum, int maximum)
{
    int *call;

    if (!scripted_random) {
        return random_range(minimum, maximum);
    }
    if (random_call_index >= random_call_count) {
        check(0, "unexpected random call");
        return maximum;
    }
    call = random_calls[random_call_index++];
    check(call[0] == minimum && call[1] == maximum,
          "scripted random range");
    check(call[2] >= minimum && call[2] <= maximum,
          "scripted random value in range");
    return call[2];
}

static void expect_random(int minimum, int maximum, int value)
{
    random_calls[random_call_count][0] = minimum;
    random_calls[random_call_count][1] = maximum;
    random_calls[random_call_count][2] = value;
    ++random_call_count;
}

static void begin_random_script(void)
{
    scripted_random = 1;
    random_call_count = 0;
    random_call_index = 0;
}

static void end_random_script(void)
{
    check(random_call_index == random_call_count,
          "all scripted random calls consumed");
    scripted_random = 0;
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

static int valid_symbol(unsigned char symbol)
{
    int index;

    for (index = 0; index < symbol_count; ++index) {
        if (symbols[index] == symbol) {
            return 1;
        }
    }
    return 0;
}

/* Reconstruye las listas por columna tras fabricar gotas a mano. */
static void relink_drops(void)
{
    unsigned int index;
    int column;

    for (column = 0; column < SCREEN_WIDTH; ++column) {
        column_head[column] = -1;
    }
    for (index = 0; index < drop_count; ++index) {
        drops[index].absorbed = 0;
        drops[index].dead = 0;
        drops[index].next = column_head[drops[index].column];
        column_head[drops[index].column] = (int)index;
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
            drop->trail_start < 0 ||
            drop->trail_start >= drop->trail_length ||
            drop->trail_count < 0 ||
            drop->trail_count > drop->trail_length ||
            drop->speed < SPEED_MIN_PCT || drop->speed > 100 ||
            drop->advance < 0 || drop->advance > 99 ||
            drop->head_color < 0x09 || drop->head_color > 0x0F ||
            !valid_symbol(drop->head_symbol)) {
            return 0;
        }

        for (symbol_index = 0; symbol_index < drop->trail_count;
             ++symbol_index) {
            if (!valid_symbol(trail_symbol_at(drop, symbol_index))) {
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

static void test_random_distribution(void)
{
    static unsigned int hits[500];
    unsigned int index;
    int value;
    int all_hit;

    /* Un periodo completo del xorshift cubre todos los valores con
       frecuencias que difieren a lo sumo en uno. */
    for (index = 0; index < 500; ++index) {
        hits[index] = 0;
    }
    for (index = 0; index < 65535u; ++index) {
        value = random_range(1, 500);
        check(value >= 1 && value <= 500, "random wide range");
        ++hits[value - 1];
    }
    all_hit = 1;
    for (index = 0; index < 500; ++index) {
        if (hits[index] < 131 || hits[index] > 132) {
            all_hit = 0;
        }
    }
    check(all_hit, "random full-period uniformity");

    for (index = 0; index < 10; ++index) {
        hits[index] = 0;
    }
    for (index = 0; index < 1000; ++index) {
        ++hits[random_range(0, 9)];
    }
    all_hit = 1;
    for (index = 0; index < 10; ++index) {
        if (hits[index] < 50 || hits[index] > 150) {
            all_hit = 0;
        }
    }
    check(all_hit, "random short-run spread");

    value = random_range(INT_MIN, INT_MAX);
    check(value >= INT_MIN && value <= INT_MAX, "random full int range");
}

static void test_symbols(void)
{
    static const unsigned char expected[] = {
        1, 2, 3, 4, 5, 6, 11, 12, 14, 15, 16, 17, 18, 20, 21, 30, 31,
        155, 156, 157, 158, 159, 168, 170, 171, 172, 174, 175,
        224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236,
        237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 251, 252
    };
    int index;

    check(symbol_count == sizeof(expected) / sizeof(expected[0]),
          "symbol count");
    begin_random_script();
    for (index = 0; index < symbol_count; ++index) {
        check(symbols[index] == expected[index], "curated CP437 sequence");
        expect_random(0, symbol_count - 1, index);
        check(random_symbol() == expected[index],
              "CP437 random selection preserves unsigned byte");
    }
    end_random_script();
}

static void init_test_drop(int column, int row, int length, int speed)
{
    struct drop *drop;

    drop = &drops[drop_count];
    drop->column = column;
    drop->row = row;
    drop->trail_length = length;
    drop->trail_count = 0;
    drop->trail_start = 0;
    drop->speed = speed;
    drop->advance = 0;
    drop->absorbed = 0;
    drop->dead = 0;
    drop->head_symbol = symbols[0];
    drop->head_color = HEAD_COLOR;
    drop->trail_color = HEAD_COLOR - COLOR_BRIGHT_OFFSET;
    drop->next = column_head[column];
    column_head[column] = (int)drop_count;
    ++drop_count;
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
    relink_drops();
    drop->row = 0;
    drop->trail_length = TRAIL_MIN;
    drop->trail_count = 0;
    drop->trail_start = 0;
    drop->speed = SPEED_MIN_PCT;
    drop->advance = 0;
    drop->head_symbol = 'A';
    drop->head_color = HEAD_COLOR;
    drops_update();
    check(drop_count == 1, "no population growth at density limit");

    drops_init();
    density = 100;
    for (index = 0; index < MAX_DROPS; ++index) {
        init_test_drop(index % SCREEN_WIDTH, index / SCREEN_WIDTH, TRAIL_MIN, 100);
        queue_write(drops[index].column, drops[index].row, 'A', HEAD_COLOR);
    }
    create_drop();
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
    check(MAX_DROPS == 220, "configured capacity remains two hundred twenty");
    drops_adjust_density(DENSITY_STEP);
    check(density == 75, "density increases by five");
    drops_init();
    drops_adjust_density(-DENSITY_STEP);
    check(density == 65, "density decreases by five");

    density = 5;
    drops_adjust_density(-DENSITY_STEP);
    check(density == 1, "density clamps at one");
    drops_adjust_density(DENSITY_STEP);
    check(density == 6, "density increases from one without rounding");
    density = 196;
    drops_adjust_density(DENSITY_STEP);
    check(density == DENSITY_MAX, "density clamps at maximum");
    drops_adjust_density(DENSITY_STEP);
    check(density == DENSITY_MAX, "density stays at upper limit");
    check(drops_adjust_density(INT_MIN),
          "minimum density delta reports clamp");
    check(density == DENSITY_MIN, "minimum delta clamps without overflow");
    drops_adjust_density(-DENSITY_STEP);
    check(density == DENSITY_MIN, "density stays at lower limit");
    check(drops_adjust_density(INT_MAX),
          "maximum density delta reports clamp");
    check(density == DENSITY_MAX, "maximum delta clamps without overflow");
    check(!drops_adjust_density(0), "zero density delta reports no clamp");
    check(density == DENSITY_MAX, "zero delta preserves density");

    drops_init();
    for (index = 0; index < MAX_DROPS; ++index) {
        init_test_drop(index % SCREEN_WIDTH, 0, TRAIL_MIN, 100);
        queue_write(drops[index].column, 0, 'A', HEAD_COLOR);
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
    drops_toggle_rain();
    drop_count = 1;
    drop = &drops[0];
    drop->column = 10;
    relink_drops();
    drop->row = 10;
    drop->trail_length = 3;
    drop->trail_count = 0;
    drop->trail_start = 0;
    drop->speed = 100;
    drop->advance = 0;
    drop->head_symbol = 'A';
    drop->head_color = HEAD_COLOR;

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

    drops_init();
}

static void test_circular_trail_order(void)
{
    int length;
    int step;
    int index;
    int expected_count;
    unsigned char expected[TRAIL_MAX];
    struct drop *drop;

    drops_init();
    drop_count = 1;
    drop = &drops[0];
    drop->column = 0;
    relink_drops();
    drop->row = 0;
    drop->speed = 100;
    drop->advance = 0;
    drop->head_color = HEAD_COLOR;

    for (length = TRAIL_MIN; length <= TRAIL_MAX; ++length) {
        drop->trail_length = length;
        drop->trail_count = 0;
        drop->trail_start = 0;
        expected_count = 0;
        begin_random_script();

        for (step = 0; step < length + 2; ++step) {
            drop->head_symbol = symbols[step % symbol_count];
            for (index = expected_count; index > 0; --index) {
                expected[index] = expected[index - 1];
            }
            expected[0] = drop->head_symbol;
            if (expected_count < length) {
                ++expected_count;
            }
            expect_random(0, symbol_count - 1, 54);
            advance_drop(drop);
            check(drop->trail_count == expected_count,
                  "circular trail count grows to configured length");
            for (index = 0; index < expected_count; ++index) {
                check(trail_symbol_at(drop, index) == expected[index],
                      "circular trail preserves logical order after wrap");
            }
            pending_write_count = 0;
        }

        end_random_script();
    }

    drops_init();
}

static void test_drop_colors(void)
{
    static unsigned char colors[] = {
        0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x09
    };
    unsigned int index;
    unsigned char symbol;

    drops_init();
    clear_test_screen();
    begin_random_script();
    for (index = 0; index < 7; ++index) {
        expect_random(0, SCREEN_WIDTH - 1, index);
        expect_random(0, SPAWN_ROWS - 1, 10);
        expect_random(TRAIL_MIN, TRAIL_MAX, TRAIL_MIN);
        expect_random(SPEED_MIN_PCT, 100, 100);
        expect_random(0, 99, 0);
        expect_random(0, symbol_count - 1, 54);
        expect_random(1, SHOOTING_STAR_ONE_IN, SHOOTING_STAR_ONE_IN);
        check(head_color == colors[index], "color cycle order");
        create_drop();
        check(drops[index].head_color == colors[index],
              "new drop captures selected color");
        drops[index].column = (int)index;
        relink_drops();
        drops[index].row = 10;
        drops[index].speed = 100;
        drops[index].advance = 0;
        symbol = drops[index].head_symbol;
        drops_cycle_color();
        check(pending_writes[index].attribute == colors[index] &&
              drops[index].head_symbol == symbol,
              "color change preserves queued birth and symbol");
    }
    end_random_script();
    check(head_color == HEAD_COLOR, "seven changes return to green");
    drops_draw();
    drops_toggle_rain();
    drops_update();
    drops_draw();
    for (index = 0; index < 7; ++index) {
        check(test_screen[10][index][1] == colors[index] - 0x08 &&
              test_screen[11][index][1] == colors[index],
              "existing drop uses its own head and derived trail colors");
    }
    drops[0].row = SCREEN_HEIGHT + drops[0].trail_count;
    drops_update();
    drops_draw();
    check(drop_count == 6 && drops[0].head_color == 0x09 &&
          test_screen[12][6][1] == 0x09 &&
          test_screen[11][6][1] == 0x01,
          "compaction preserves swapped drop color");
    drops_cycle_color();
    drops_init();
    check(head_color == HEAD_COLOR, "initialization restores green");
}

static void test_rain_toggle(void)
{
    unsigned int index;
    int ticks;
    int column;
    int row;
    unsigned char symbol;

    drops_init();
    clear_test_screen();
    check(rain_enabled, "rain starts enabled");
    create_drop();
    column = drops[0].column;
    row = drops[0].row;
    symbol = drops[0].head_symbol;
    drops_toggle_rain();
    check(!rain_enabled && drop_count == 1 && pending_write_count == 1,
          "rain off preserves existing drop and pending write");
    drops_draw();
    check(test_screen[row][column][0] == symbol &&
          test_screen[row][column][1] == HEAD_COLOR,
          "queued birth is drawn while rain is off");
    drops[0].speed = 100;
    drops[0].advance = 0;
    drops_update();
    check(drop_count == 1 && drops[0].row == row + 1,
          "rain off still advances existing drops");
    drops_draw();
    for (ticks = 0; ticks < SCREEN_HEIGHT + TRAIL_MAX + 1; ++ticks) {
        drops_update();
        drops_draw();
    }
    check(drop_count == 0, "rain off drains all drops without births");
    for (row = 0; row < SCREEN_HEIGHT; ++row) {
        for (column = 0; column < SCREEN_WIDTH; ++column) {
            check(test_screen[row][column][0] == ' ',
                  "rain off clears all visible drop cells naturally");
        }
    }
    drops_update();
    check(drop_count == 0 && pending_write_count == 0,
          "empty rain off stays empty");
    drops_adjust_density(DENSITY_STEP);
    drops_cycle_color();
    drops_toggle_rain();
    check(rain_enabled && density == 75 && head_color == 0x0B,
          "rain on preserves modified settings");
    check(drop_count == 0, "rain on does not create drops immediately");
    drops_update();
    check(drop_count >= 1 && drop_count <= 60,
          "rain on resumes normal bounded creation");
    for (index = 0; index < drop_count; ++index) {
        check(drops[index].head_color == 0x0B,
              "resumed births use color selected while off");
    }
    drops_toggle_rain();
    drops_init();
    check(rain_enabled && density == DENSITY && head_color == HEAD_COLOR &&
          drop_count == 0 && pending_write_count == 0,
          "initialization resets all rain state");
}

static void prepare_mutation_drops(int count)
{
    int index;
    int trail_index;
    struct drop *drop;

    drops_init();
    drops_toggle_rain();
    clear_test_screen();
    drop_count = count;
    for (index = 0; index < count; ++index) {
        drop = &drops[index];
        drop->column = index % SCREEN_WIDTH;
        relink_drops();
        drop->row = 10;
        drop->trail_length = 3;
        drop->trail_count = 3;
        drop->trail_start = drop->trail_length - 1;
        drop->speed = 50;
        drop->advance = 0;
        drop->head_symbol = symbols[54];
        drop->head_color = 0x0D;
        drop->trail_color = 0x05;
        for (trail_index = 0; trail_index < 3; ++trail_index) {
            set_trail_symbol(drop, trail_index, symbols[0]);
        }
    }
}

static void expect_mutation(int first, int last, int index, int old_index)
{
    expect_random(first, last, index);
    expect_random(0, symbol_count - 1, old_index);
    expect_random(0, symbol_count - 1, 28);
}

static void test_mutation_selection_distribution(void)
{
    static unsigned int order_counts[10][10];
    int first;
    int second;
    int selected_first;
    int selected_second;

    for (first = 0; first < 10; ++first) {
        for (second = 0; second < 9; ++second) {
            prepare_mutation_drops(10);
            begin_random_script();
            expect_random(0, 9, first);
            expect_random(1, 100, 1);
            expect_mutation(0, 2, 0, 0);
            expect_random(0, 8, second);
            expect_random(1, 100, 1);
            expect_mutation(0, 2, 0, 0);
            mutate_trails();
            end_random_script();

            check(pending_write_count == 2,
                  "sample selects two distinct drops");
            if (pending_write_count == 2) {
                selected_first = pending_writes[0].column;
                selected_second = pending_writes[1].column;
                check(selected_first < 10 && selected_second < 10 &&
                      selected_first != selected_second,
                      "sample order contains distinct valid drops");
                if (selected_first < 10 && selected_second < 10) {
                    ++order_counts[selected_first][selected_second];
                }
            }
        }
    }

    for (first = 0; first < 10; ++first) {
        for (second = 0; second < 10; ++second) {
            check(order_counts[first][second] ==
                  (first == second ? 0 : 1),
                  "every ordered two-drop sample is equally represented");
        }
    }
}

static void test_trail_mutation(void)
{
    int population;
    int count;
    int index;
    int remaining;
    int saved_symbol_count;

    check(TRAIL_MUTATION_DROPS_PCT == 20 &&
          TRAIL_MUTATION_CHANCE_PCT == 20,
          "configured mutation percentages");
    for (population = 0; population <= MAX_DROPS; ++population) {
        prepare_mutation_drops(population);
        begin_random_script();
        count = (population * TRAIL_MUTATION_DROPS_PCT + 50) / 100;
        remaining = population;
        for (index = 0; index < count; ++index) {
            expect_random(0, remaining - 1, remaining - 1);
            expect_random(1, 100, 100);
            --remaining;
        }
        mutate_trails();
        end_random_script();
        check(pending_write_count == 0,
              "failed probability leaves trails unchanged");
    }

    prepare_mutation_drops(10);
    begin_random_script();
    for (index = 0; index < 2; ++index) {
        expect_random(0, 9 - index, 0);
        expect_random(1, 100, index == 0 ? 1 : 5);
        expect_mutation(0, 2, 2, 0);
    }
    mutate_trails();
    end_random_script();
    check(pending_write_count == 2 &&
          trail_symbol_at(&drops[0], 2) == symbols[28] &&
          trail_symbol_at(&drops[9], 2) == symbols[28] &&
          trail_symbol_at(&drops[1], 2) == symbols[0],
          "selection without replacement and inclusive probability bounds");
    drops_draw();
    check(test_screen[7][0][0] == symbols[28] &&
          test_screen[7][0][1] == 0x05 &&
          drops[0].head_symbol == symbols[54],
          "mutation changes trail symbol and preserves color and head");

    prepare_mutation_drops(10);
    begin_random_script();
    expect_random(0, 9, 0);
    expect_random(1, 100, 21);
    expect_random(0, 8, 0);
    expect_random(1, 100, 100);
    mutate_trails();
    end_random_script();
    check(pending_write_count == 0, "twenty-one percent roll does not mutate");

    prepare_mutation_drops(1);
    drops[0].row = 26;
    begin_random_script();
    expect_mutation(1, 2, 1, 0);
    mutate_trail(&drops[0]);
    end_random_script();
    check(pending_write_count == 1 && pending_writes[0].row == 24 &&
          trail_symbol_at(&drops[0], 0) == symbols[0],
          "offscreen head restricts mutation to visible trail");

    prepare_mutation_drops(1);
    drops[0].row = 2;
    begin_random_script();
    expect_mutation(0, 1, 1, 0);
    mutate_trail(&drops[0]);
    end_random_script();
    check(pending_writes[0].row == 0 &&
          trail_symbol_at(&drops[0], 2) == symbols[0],
          "mutation excludes trail above screen");

    prepare_mutation_drops(1);
    begin_random_script();
    drops[0].trail_count = 0;
    mutate_trail(&drops[0]);
    drops[0].trail_count = 3;
    drops[0].row = 28;
    mutate_trail(&drops[0]);
    saved_symbol_count = symbol_count;
    symbol_count = 1;
    drops[0].row = 10;
    mutate_trail(&drops[0]);
    symbol_count = saved_symbol_count;
    end_random_script();
    check(pending_write_count == 0,
          "empty or invisible trail and singleton symbols cannot mutate");

    prepare_mutation_drops(10);
    begin_random_script();
    expect_random(0, 9, 0);
    expect_random(1, 100, 1);
    expect_mutation(0, 2, 0, 0);
    expect_random(0, 8, 0);
    expect_random(1, 100, 100);
    drops_update();
    end_random_script();
    check(drops[0].row == 10 && drops[0].advance == 50 &&
          pending_write_count == 1,
          "rain off and stationary drops still mutate each tick");
    drops_draw();
    check(test_screen[9][0][0] == symbols[28] &&
          test_screen[9][0][1] == 0x05,
          "tick mutation reaches video queue");

    prepare_mutation_drops(10);
    drops_request_quit();
    for (index = 1; index < drop_count; ++index) {
        drops[index].speed = 50;
    }
    drops[0].speed = 100;
    begin_random_script();
    expect_random(0, symbol_count - 1, 29);
    expect_random(0, 9, 0);
    expect_random(1, 100, 1);
    expect_mutation(0, 2, 0, 54);
    expect_random(0, 8, 0);
    expect_random(1, 100, 100);
    drops_update();
    end_random_script();
    drops_draw();
    check(drops[0].row == 11 &&
          trail_symbol_at(&drops[0], 0) == symbols[28] &&
          drops[0].head_symbol == symbols[29] &&
          test_screen[10][0][0] == symbols[28] &&
          test_screen[10][0][1] == 0x05 &&
          test_screen[11][0][0] == symbols[29] &&
          test_screen[11][0][1] == 0x0D,
          "mutation follows movement and continues during deferred quit");

    prepare_mutation_drops(5);
    drops[0].row = 28;
    begin_random_script();
    expect_random(0, 3, 0);
    expect_random(1, 100, 100);
    drops_update();
    end_random_script();
    check(drop_count == 4 && pending_write_count == 0,
          "removed drops excluded before rounded sample size");

    prepare_mutation_drops(5);
    for (index = 0; index < 5; ++index) {
        drops[index].trail_count = 0;
    }
    begin_random_script();
    expect_random(0, 4, 0);
    expect_random(1, 100, 1);
    drops_update();
    end_random_script();
    check(pending_write_count == 0 && drop_count == 5,
          "head-only drops count but do not trigger replacement selection");

    prepare_mutation_drops(MAX_DROPS);
    for (index = 0; index < MAX_DROPS; ++index) {
        drops[index].speed = 100;
    }
    begin_random_script();
    for (index = 0; index < MAX_DROPS; ++index) {
        expect_random(0, symbol_count - 1, 29);
    }
    count = (MAX_DROPS * TRAIL_MUTATION_DROPS_PCT + 50) / 100;
    for (index = 0; index < count; ++index) {
        expect_random(0, MAX_DROPS - index - 1, 0);
        expect_random(1, 100, 1);
        expect_mutation(0, 2, 0, 54);
    }
    drops_update();
    end_random_script();
    check(pending_write_count == MAX_DROPS * 3 + count &&
          pending_write_count <= MAX_PENDING_WRITES,
          "full population movement and mutations fit video queue");

    drops_init();
    begin_random_script();
    expect_random(1, 7, 5);
    for (index = 0; index < 5; ++index) {
        expect_random(0, SCREEN_WIDTH - 1, index);
        expect_random(0, SPAWN_ROWS - 1, 10);
        expect_random(TRAIL_MIN, TRAIL_MAX, TRAIL_MIN);
        expect_random(SPEED_MIN_PCT, 100, 100);
        expect_random(0, 99, 0);
        expect_random(0, symbol_count - 1, 54);
        expect_random(1, SHOOTING_STAR_ONE_IN, SHOOTING_STAR_ONE_IN);
    }
    drops_update();
    end_random_script();
    check(drop_count == 5 && pending_write_count == 5,
          "new births do not participate in same-tick mutation");
    drops_init();
}

static void test_absorption(void)
{
    int tick;
    int row;
    int blanks_in_trail;
    int saw_absorbed;
    int column_other;

    drops_init();
    clear_test_screen();
    rain_enabled = 0;
    init_test_drop(5, 8, 6, 50);
    init_test_drop(5, 0, 6, 100);
    init_test_drop(6, 0, 6, 100);
    drops_update();
    drops_draw();
    saw_absorbed = 0;
    blanks_in_trail = 0;
    column_other = 0;

    for (tick = 0; tick < 80 && drop_count > 0; ++tick) {
        drops_update();
        drops_draw();
        if (drops[0].absorbed) {
            saw_absorbed = 1;
        }
        /* Tras la absorcion no debe haber huecos entre celdas del rastro. */
        for (row = 1; saw_absorbed && row + 1 < SCREEN_HEIGHT; ++row) {
            if (test_screen[row][5][0] == ' ' &&
                test_screen[row - 1][5][0] != ' ' &&
                test_screen[row + 1][5][0] != ' ') {
                ++blanks_in_trail;
            }
        }
        check(valid_drop_state(), "absorption keeps drop state valid");
    }
    for (row = 0; row < SCREEN_HEIGHT; ++row) {
        if (test_screen[row][5][0] != ' ') {
            ++column_other;
        }
    }
    check(saw_absorbed, "faster drop absorbs slower drop in same column");
    check(drop_count == 0, "absorbed drops are removed");
    check(column_other == 0, "absorption leaves no residue in column");
    check(blanks_in_trail == 0, "absorbed trail has no isolated glitches");
    check(column_head[5] == -1 && column_head[6] == -1,
          "column lists empty after removal");

    drops_init();
}

void main(void)
{
    rng_seed();
    results = fopen("PHASE4.TXT", "w");
    if (results == NULL) {
        return;
    }

    test_random_ranges();
    test_random_distribution();
    test_symbols();
    test_growth_and_capacity();
    test_density_adjustment();
    test_overwrite_order();
    test_trail_and_removal();
    test_circular_trail_order();
    test_drop_colors();
    test_rain_toggle();
    test_mutation_selection_distribution();
    test_trail_mutation();
    test_absorption();
    if (failures == 0) {
        fprintf(results, "PASS\n");
    } else {
        fprintf(results, "FAILURES: %d\n", failures);
    }

    fclose(results);
}
