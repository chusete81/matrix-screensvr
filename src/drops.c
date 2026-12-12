#include "drops.h"

#include "video.h"
#include "config.h"
#include "rng.h"

#define SCREEN_WIDTH VIDEO_COLUMNS
#define SCREEN_HEIGHT VIDEO_ROWS
#define MAX_DROPS (DENSITY_MAX * (100 + DENSITY_TOLERANCE_PCT) / 100)
#define MAX_PENDING_WRITES (MAX_DROPS * 4)

struct drop {
    int column;
    int row;
    int trail_length;
    int trail_count;
    int trail_start;
    int speed;
    int advance;
    int next;
    unsigned char absorbed;
    unsigned char dead;
    unsigned char head_symbol;
    unsigned char head_color;
    unsigned char trail_color;
    unsigned char trail_symbols[TRAIL_MAX];
};

struct video_write {
    unsigned char column;
    unsigned char row;
    unsigned char symbol;
    unsigned char attribute;
};

static struct drop drops[MAX_DROPS];
static struct video_write pending_writes[MAX_PENDING_WRITES];
static int column_head[SCREEN_WIDTH];
static unsigned int drop_count;
static unsigned int pending_write_count;
static int density = DENSITY;
static unsigned char head_color = HEAD_COLOR;
static int rain_enabled = 1;
static int quit_requested;

static const unsigned char symbols[] = {
    1, 2, 3, 4, 5, 6, 11, 12, 14, 15, 16, 17, 18, 20, 21, 30, 31,
    155, 156, 157, 158, 159, 168, 170, 171, 172, 174, 175,
    224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236,
    237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 251, 252
};

static int symbol_count = sizeof(symbols) / sizeof(symbols[0]);

static int trail_physical_index(struct drop *drop, int trail_index)
{
    int physical_index;

    physical_index = drop->trail_start + trail_index;
    if (physical_index >= drop->trail_length) {
        physical_index -= drop->trail_length;
    }
    return physical_index;
}

static unsigned char trail_symbol_at(struct drop *drop, int trail_index)
{
    return drop->trail_symbols[trail_physical_index(drop, trail_index)];
}

static void set_trail_symbol(struct drop *drop, int trail_index,
                             unsigned char symbol)
{
    drop->trail_symbols[trail_physical_index(drop, trail_index)] = symbol;
}

static void queue_write(int column, int row, unsigned char symbol,
                        unsigned char attribute)
{
    struct video_write *write;

    if (column < 0 || column >= SCREEN_WIDTH ||
        row < 0 || row >= SCREEN_HEIGHT) {
        return;
    }

    if (pending_write_count >= MAX_PENDING_WRITES) {
        return;
    }

    write = &pending_writes[pending_write_count];
    write->column = (unsigned char)column;
    write->row = (unsigned char)row;
    write->symbol = symbol;
    write->attribute = attribute;
    ++pending_write_count;
}

static unsigned char random_symbol(void)
{
    return symbols[random_range(0, symbol_count - 1)];
}

static void create_drop(void)
{
    struct drop *drop;
    struct drop *other;
    int column;
    int row;
    int link;

    if (drop_count >= MAX_DROPS) {
        return;
    }

    column = random_range(0, SCREEN_WIDTH - 1);
    row = random_range(0, SPAWN_ROWS - 1);

    drop = &drops[drop_count];
    drop->column = column;
    drop->row = row;
    drop->absorbed = 0;
    drop->dead = 0;
    drop->trail_length = random_range(TRAIL_MIN, TRAIL_MAX);
    drop->trail_count = 0;
    drop->trail_start = 0;
    drop->speed = random_range(SPEED_MIN_PCT, 100);
    drop->advance = random_range(0, 99);
    drop->head_symbol = random_symbol();
    drop->trail_color = head_color - COLOR_BRIGHT_OFFSET;
    drop->head_color = head_color;
    if (random_range(1, SHOOTING_STAR_ONE_IN) == 1) {
        drop->head_color = SHOOTING_STAR_COLOR;
        drop->speed = 100;
    }

    /* No se crea si su rastro potencial (hasta trail_length) puede solaparse
       con otra gota de la columna, ni sobre una fusion en curso: el rastro
       ajeno no podria borrarse correctamente. */
    for (link = column_head[column]; link >= 0; link = other->next) {
        other = &drops[link];
        if (other->absorbed ||
            (other->row - other->trail_length <= row && row <= other->row) ||
            (row - drop->trail_length <= other->row && other->row <= row)) {
            return;
        }
    }

    drop->next = column_head[column];
    column_head[column] = (int)drop_count;
    ++drop_count;

    queue_write(drop->column, drop->row, drop->head_symbol, drop->head_color);
}

static int *find_link(int column, int target)
{
    int *link;

    link = &column_head[column];
    while (*link != target) {
        link = &drops[*link].next;
    }
    return link;
}

static void remove_drop(unsigned int index)
{
    *find_link(drops[index].column, (int)index) = drops[index].next;
    --drop_count;
    if (index != drop_count) {
        drops[index] = drops[drop_count];
        *find_link(drops[index].column, (int)drop_count) = (int)index;
    }
}

/* Tras avanzar, la gota absorbe a las que tiene debajo en su columna cuyo
   rastro alcanza: dejan de borrar cola y mutar (la gota que las absorbe
   barrera sus celdas) y se eliminan al llegar a su cabeza. */
static void resolve_contacts(unsigned int index)
{
    struct drop *drop;
    struct drop *other;
    int link;

    drop = &drops[index];
    for (link = column_head[drop->column]; link >= 0; link = other->next) {
        other = &drops[link];
        if (link == (int)index || other->dead || other->row < drop->row ||
            drop->speed <= other->speed) {
            continue;
        }
        if (other->row - other->trail_count <= drop->row) {
            other->absorbed = 1;
        }
        if (other->row == drop->row) {
            other->dead = 1;
        }
    }
}

static void advance_drop(struct drop *drop)
{
    int old_row;
    int was_full;

    old_row = drop->row;
    was_full = drop->trail_count >= drop->trail_length;

    if (drop->trail_start == 0) {
        drop->trail_start = drop->trail_length - 1;
    } else {
        --drop->trail_start;
    }
    set_trail_symbol(drop, 0, drop->head_symbol);

    if (drop->trail_count < drop->trail_length) {
        ++drop->trail_count;
    }

    queue_write(drop->column, old_row, drop->head_symbol,
                drop->trail_color);

    ++drop->row;
    drop->head_symbol = random_symbol();
    queue_write(drop->column, drop->row, drop->head_symbol, drop->head_color);

    if (was_full && !drop->absorbed) {
        queue_write(drop->column, drop->row - drop->trail_length - 1,
                    ' ', 0x00);
    }
}

static void mutate_trail(struct drop *drop)
{
    int first;
    int last;
    int index;
    unsigned char symbol;

    if (drop->absorbed) {
        return;
    }
    first = drop->row - SCREEN_HEIGHT;
    if (first < 0) {
        first = 0;
    }
    last = drop->trail_count - 1;
    if (last >= drop->row) {
        last = drop->row - 1;
    }
    if (first > last || symbol_count < 2) {
        return;
    }

    index = random_range(first, last);
    do {
        symbol = random_symbol();
    } while (symbol == trail_symbol_at(drop, index));
    set_trail_symbol(drop, index, symbol);
    queue_write(drop->column, drop->row - index - 1, symbol,
                drop->trail_color);
}

static void mutate_trails(void)
{
    unsigned int candidate_values[MAX_DROPS];
    unsigned char candidate_present[(MAX_DROPS + 7) / 8];
    unsigned int index;
    unsigned int remaining;
    unsigned int selected;
    unsigned int last_value;
    unsigned int slot;
    unsigned int byte_index;
    unsigned int last_byte_index;
    unsigned char mask;
    unsigned char last_mask;
    unsigned int count;

    count = (drop_count * TRAIL_MUTATION_DROPS_PCT + 50) / 100;
    if (count == 0) {
        return;
    }
    for (slot = 0; slot < sizeof(candidate_present); ++slot) {
        candidate_present[slot] = 0;
    }

    remaining = drop_count;
    while (count > 0) {
        index = (unsigned int)random_range(0, (int)remaining - 1);
        byte_index = index >> 3;
        mask = (unsigned char)(1U << (index & 7));
        selected = index;
        if (candidate_present[byte_index] & mask) {
            selected = candidate_values[index];
        }

        last_byte_index = (remaining - 1) >> 3;
        last_mask = (unsigned char)(1U << ((remaining - 1) & 7));
        last_value = remaining - 1;
        if (candidate_present[last_byte_index] & last_mask) {
            last_value = candidate_values[remaining - 1];
        }

        --remaining;
        if (index != remaining) {
            candidate_values[index] = last_value;
            candidate_present[byte_index] |= mask;
        }
        --count;
        if (random_range(1, 100) <= TRAIL_MUTATION_CHANCE_PCT) {
            mutate_trail(&drops[selected]);
        }
    }
}

void drops_init(void)
{
    unsigned int column;

    for (column = 0; column < SCREEN_WIDTH; ++column) {
        column_head[column] = -1;
    }
    drop_count = 0;
    pending_write_count = 0;
    density = DENSITY;
    head_color = HEAD_COLOR;
    rain_enabled = 1;
    quit_requested = 0;
}

void drops_reset_settings(void)
{
    density = DENSITY;
    head_color = HEAD_COLOR;
    rain_enabled = !quit_requested;
}

void drops_cycle_color(void)
{
    ++head_color;
    if (head_color > 0x0F) {
        head_color = 0x09;
    }
}

void drops_toggle_rain(void)
{
    if (quit_requested) {
        return;
    }
    rain_enabled = !rain_enabled;
}

void drops_request_quit(void)
{
    unsigned int index;

    rain_enabled = 0;
    quit_requested = 1;
    for (index = 0; index < drop_count; ++index) {
        drops[index].speed = 100;
    }
}

int drops_is_empty(void)
{
    return drop_count == 0;
}

int drops_adjust_density(int delta)
{
    if (delta > DENSITY_MAX - density) {
        density = DENSITY_MAX;
        return 1;
    } else if (delta < DENSITY_MIN - density) {
        density = DENSITY_MIN;
        return 1;
    } else {
        density += delta;
    }
    return 0;
}

void drops_draw(void)
{
    unsigned int index;
    struct video_write *write;

    for (index = 0; index < pending_write_count; ++index) {
        write = &pending_writes[index];
        video_put(write->column, write->row, write->symbol, write->attribute);
    }

    pending_write_count = 0;
}

void drops_update(void)
{
    unsigned int index;
    int maximum;
    int missing;
    int limit;
    int alive;
    int new_count;
    int new_index;

    index = 0;
    while (index < drop_count) {
        if (drops[index].dead) {
            remove_drop(index);
            continue;
        }

        drops[index].advance += drops[index].speed;
        if (drops[index].advance >= 100) {
            drops[index].advance -= 100;
            advance_drop(&drops[index]);
            resolve_contacts(index);
        }

        if (drops[index].row - drops[index].trail_count >= SCREEN_HEIGHT) {
            remove_drop(index);
        } else {
            ++index;
        }
    }

    mutate_trails();

    if (!rain_enabled) {
        return;
    }

    alive = (int)drop_count;
    maximum = density * (100 + DENSITY_TOLERANCE_PCT) / 100;
    missing = maximum - alive;
    if (missing <= 0) {
        return;
    }

    /* Limita las altas por tick para llegar a la densidad de forma gradual. */
    limit = density * SPAWN_MAX_PCT / 100;
    if (limit < 1) {
        limit = 1;
    }
    if (missing > limit) {
        missing = limit;
    }

    new_count = random_range(1, missing);
    for (new_index = 0; new_index < new_count; ++new_index) {
        create_drop();
    }
}
