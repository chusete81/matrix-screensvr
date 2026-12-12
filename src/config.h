#ifndef CONFIG_H
#define CONFIG_H

/* Densidad objetivo inicial de gotas visibles. */
#define DENSITY 70
/* Límite inferior permitido al ajustar la densidad. */
#define DENSITY_MIN 1
/* Límite superior permitido al ajustar la densidad. */
#define DENSITY_MAX 200
/* Incremento o decremento aplicado por cada ajuste de densidad. */
#define DENSITY_STEP 5
/* Porcentaje máximo de exceso sobre la densidad objetivo. */
#define DENSITY_TOLERANCE_PCT 10
/* Porcentaje máximo de la densidad que puede crearse en un tick. */
#define SPAWN_MAX_PCT 10
/* Porcentaje mínimo de velocidad que puede tener una gota nueva. */
#define SPEED_MIN_PCT 5
/* Número mínimo de posiciones que ocupa el rastro de una gota. */
#define TRAIL_MIN 3
/* Número máximo de posiciones que ocupa el rastro de una gota. */
#define TRAIL_MAX 20
/* Porcentaje de gotas activas cuyo rastro puede mutar en un tick. */
#define TRAIL_MUTATION_DROPS_PCT 20
/* Probabilidad porcentual de cambiar el símbolo elegido al mutar un rastro. */
#define TRAIL_MUTATION_CHANCE_PCT 20
/* Atributo CGA inicial de la cabeza de las gotas nuevas. */
#define HEAD_COLOR 0x0A
/* Intervalo en segundos entre cambios automaticos del color de nuevas gotas. */
#define COLOR_CYCLE_SECONDS 60
/* Diferencia de atributo entre una cabeza brillante y su rastro normal. */
#define COLOR_BRIGHT_OFFSET 0x08
/* Atributo inicial derivado para el rastro. */
#define TRAIL_COLOR (HEAD_COLOR - COLOR_BRIGHT_OFFSET)
/* Inversa de la probabilidad de crear una estrella fugaz. */
#define SHOOTING_STAR_ONE_IN 500
/* Atributo CGA usado por la cabeza de una estrella fugaz. */
#define SHOOTING_STAR_COLOR 0x0F
/* Frecuencia inicial de actualización en ticks por segundo. */
#define TICK_HZ 15
/* Frecuencia mínima permitida para la actualización. */
#define TICK_HZ_MIN 1
/* Frecuencia máxima permitida para la actualización. */
#define TICK_HZ_MAX 18
/* Incremento o decremento aplicado por cada ajuste de frecuencia. */
#define TICK_HZ_STEP 1
/* Frecuencia del aviso de saturacion en el altavoz del PC. */
#define LIMIT_BEEP_HZ 1568
/* Activa 1 o desactiva 0 la espera contra la nieve CGA. */
#define CGA_NO_SNOW 0
/* Número de columnas visibles en modo texto CGA. */
#define VIDEO_COLUMNS 80
/* Número de filas visibles en modo texto CGA. */
#define VIDEO_ROWS 25
/* Número de filas superiores desde las que pueden nacer las gotas. */
#define SPAWN_ROWS 18

#endif
