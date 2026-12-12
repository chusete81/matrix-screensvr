#ifndef CONFIG_H
#define CONFIG_H

#define DENSITY 70
#define DENSITY_MIN 1
#define DENSITY_MAX 200
#define DENSITY_STEP 5
#define DENSITY_TOLERANCE_PCT 10
#define SPAWN_MAX_PCT 10
#define SPEED_MIN_PCT 50
#define TRAIL_MIN 3
#define TRAIL_MAX 20
#define TRAIL_MUTATION_DROPS_PCT 15
#define TRAIL_MUTATION_CHANCE_PCT 10
#define HEAD_COLOR 0x0A
#define COLOR_BRIGHT_OFFSET 0x08
#define TRAIL_COLOR (HEAD_COLOR - COLOR_BRIGHT_OFFSET)
#define SHOOTING_STAR_ONE_IN 500
#define SHOOTING_STAR_COLOR 0x0F
#define TICK_HZ 15
#define TICK_HZ_MIN 1
#define TICK_HZ_MAX 18
#define TICK_HZ_STEP 1
#define CGA_NO_SNOW 0
#define VIDEO_COLUMNS 80
#define VIDEO_ROWS 25
/* Filas (desde la superior) donde pueden nacer las gotas */
#define SPAWN_ROWS 20

#endif
