# Diseño Técnico

| Campo | Contenido |
|-------|----------|
| Proyecto | matrix-screensvr |
| Lenguaje | C (C89); extensiones de Open Watcom solo si son necesarias |
| Plataforma destino | MS-DOS de 16 bits, modo real, CPU 8088 y adaptador CGA |
| Toolchain | Open Watcom 1.9 (`wcc`, `wlink`, `wmake`), ejecutable `.COM` |
| Estado | Fase 6 completada; compilación, pruebas lógicas y lluvia validadas en DOSBox-X |
| Propósito del doc. | Definición de requisitos y decisiones pendientes |
| Cargador TSR | Diseño complementario en `docs\tsr_loader.md`; diagnóstico con `MATRIXSS -d`; activación `Ctrl+Alt+F10` certificada en hardware real |

**Iteración 2:** controles de densidad con arriba/abajo, frecuencia con
`+` / `-`, color de nuevas gotas con `c` / `C`, lluvia ON/OFF con espacio
y restablecimiento de ajustes con `r` / `R`. `q`/`Q` pone la lluvia en OFF,
fija al 100 % la velocidad de todas las gotas vivas, fija la frecuencia a
`TICK_HZ_MAX` y sale cuando desaparece la última gota (tras `q` el espacio y
el restablecimiento de lluvia se ignoran). Cualquier otra tecla provoca la
salida.
Las acciones se detallan en «Controles interactivos».
El plan de implementación está en `docs\plan2.md`.

---

## Objetivo y alcance inicial

Crear un pequeño protector de pantalla de ejecución manual, inspirado en la
lluvia de símbolos de Matrix. No se requiere por ahora un programa residente
(TSR), detección de inactividad ni integración automática con MS-DOS.

Debe funcionar en un 8088 con CGA real, sin depender de instrucciones de CPU
posteriores ni de prestaciones de EGA/VGA. La pantalla será de texto de 80
columnas por 25 filas. No se detecta el adaptador de vídeo: se asume CGA o
compatible. El parámetro `-v` imprime en `stderr` una línea con la versión,
el año y la fecha y hora de compilación, seguida de un texto de ayuda con las
teclas disponibles y sus funciones, y termina sin inicializar la animación.
Los demás argumentos no alteran el inicio normal.

## Convenciones de código

- Identificadores (variables, funciones, constantes, tipos, ficheros) en
  **inglés**. Los nombres usados en este documento son los previstos.
- Comentarios del código en **español**.
- C89: declaraciones al principio de cada bloque, sin comentarios `//`.
- Nombres de fichero en formato 8.3 compatible con DOS.

## Ciclo de ejecución

1. Al iniciar:
   - Establecer el modo de texto estándar 80x25 en color (modo BIOS 03h);
     el propio cambio de modo deja la pantalla vacía con fondo negro.
   - Ocultar el cursor (INT 10h, función 01h).
   - Instalar los manejadores de Ctrl+Break (ver más abajo).
   - Descartar cualquier tecla pendiente en el buffer del teclado, para que
     una pulsación previa no termine el programa nada más empezar.
   - Inicializar la semilla del generador aleatorio y el temporizador.
2. Ejecutar el bucle principal de forma indefinida, hasta que el manejador
   de teclado indique que hay que salir.
3. Al salir:
   - Cancelar cualquier aviso pendiente, silenciar el altavoz y restaurar
     el vector INT 1Ch original.
   - Finalizar el temporizador.
   - Restaurar los manejadores de Ctrl+Break originales.
   - Restaurar la pantalla con `video_shutdown()`, solo mediante INT 10h: fijar el modo 03h
     (80x25 color, el BIOS limpia la pantalla), cursor visible estándar
     (líneas 6-7), página visible 0 y cursor en fila 0, columna 0.
   - Devolver el control a MS-DOS sin mostrar ningún mensaje.

La tecla que provoca la salida se consume (se lee del buffer), de modo que no
llega al intérprete de comandos. Con `-v` el programa no inicializa el vídeo
ni dibuja lluvia, por lo que no restaura la pantalla. Se fija siempre el
modo 03h; restaurar el modo de vídeo previo no forma parte de los
requisitos actuales.

### Ctrl+C y Ctrl+Break

El programa debe salir siempre por el camino de limpieza normal, nunca
abortado por DOS:

- Se instalan manejadores propios para INT 1Bh (Ctrl+Break del BIOS) e
  INT 23h (Ctrl+C de DOS) que simplemente retornan, ignorando la
  interrupción. Se guardan los vectores originales y se restauran al salir.
- Ctrl+Break deja en el buffer del BIOS el código `0000h` y Ctrl+C el código
  `2E03h`; ambos llegan al manejador de teclado como cualquier otra tecla.
  En la versión inicial, por tanto, provocan una salida limpia.

## Bucle principal

Esquema del bucle (pseudocódigo):

```c
quit = 0;
while (!quit) {
    if (timer_tick_pending()) {
        drops_draw();      /* vuelca el estado actual */
        drops_update();    /* calcula el siguiente estado */
    }
    if (kbd_has_key()) {
        quit = handle_key(kbd_read_key());
    }
}
```

- El bucle dibuja, recalcula y espera al siguiente tick, escuchando el
  teclado en todo momento (también entre ticks).
- La lectura del teclado no es bloqueante: se consulta si hay tecla
  disponible (BIOS INT 16h, función 01h) y solo entonces se lee (función 00h).
- La fase actual inicializa el vídeo, los manejadores de interrupción, el
  generador aleatorio y las gotas; descarta las teclas pendientes y, en cada
  tick, dibuja el estado actual y calcula el siguiente estado mientras sigue
  sondeando el teclado.
- El stub de los handlers es una rutina 8086 mínima en `kbdstub.asm`: un
  `iret` sin prólogo C evita cargar segmentos no reubicables en el `.COM`.
  El segmento del vector se obtiene en ejecución; los offsets y vectores
  originales se conservan y restauran al salir.

### Manejador de teclado

Toda tecla pulsada se entrega a una única función,
`int handle_key(unsigned key)`, que decide qué hacer:

- Recibe la tecla tal como la devuelve el BIOS (código de exploración en el
  byte alto y ASCII en el bajo), de modo que más adelante puedan distinguirse
  teclas especiales (flechas, F1-F10, etc.).
- Puede modificar las variables de estado del programa (colores, densidad,
  frecuencia...) para cambiar el comportamiento en pantalla.
- Devuelve distinto de cero si el programa debe terminar.

**Versión inicial (fase 6):** cualquier tecla provocaba la salida.
**Estado actual (iteración 2, fases 1-4):** todas las teclas asignadas en
«Controles interactivos» se consumen y actúan sin salir.
Cualquier otra tecla conserva la salida limpia.

## Controles interactivos (iteración 2, implementados)

Las decisiones de esta sección sustituyen las limitaciones de la versión
inicial. No se añaden mensajes, menús ni
indicadores en pantalla. El teclado sigue siendo no bloqueante y se atiende
también entre ticks.

| Tecla | Acción | Estado inicial | Límites / secuencia |
|-------|--------|----------------|--------------------|
| Flecha arriba | `density = clamp(density + 5, 1, 200)` | 70 | 1-200 |
| Flecha abajo | `density = clamp(density - 5, 1, 200)` | 70 | 1-200 |
| `+` | `tick_hz = clamp(tick_hz + 1, 1, 18)` | 15 Hz | 1-18 Hz |
| `-` | `tick_hz = clamp(tick_hz - 1, 1, 18)` | 15 Hz | 1-18 Hz |
| `c` / `C` | Seleccionar el siguiente color para nuevas gotas | Verde intenso | Ciclo de siete colores definido más abajo |
| Espacio | Alternar `rain_enabled` | ON | ON / OFF |
| `r` / `R` | Restablecer densidad, frecuencia, color de nuevas gotas y lluvia | 70, 15 Hz, verde intenso, ON | Valores de `config.h` |
| `q` / `Q` | Pone la lluvia en OFF, fija al 100 % la velocidad de todas las gotas vivas, fija la frecuencia a `TICK_HZ_MAX` y sale al desaparecer la última gota (inmediato si ya no hay gotas) | - | - |
| Cualquier otra | Salida por el camino de limpieza normal | — | Incluye Esc, Ctrl+C y Ctrl+Break |

Cada evento leído del BIOS aplica una acción. Se acepta la repetición
automática del teclado, sin antirrebote ni temporización propia; mantener
espacio o `c` puede producir varias alternancias o cambios. Alcanzar un
límite no convierte una tecla de control en tecla de salida.

### Aviso de saturación

Si una flecha o `+` / `-` solicita un valor fuera del rango permitido,
se emite un beep de 1568 Hz durante **un tick completo del reloj del
sistema** (~54,9 ms), también con lluvia OFF o salida gradual. Incluye
los saltos parciales de densidad (`196 -> 200`, `5 -> 1`) y los intentos
de superar un extremo estando ya en él. Alcanzar exactamente un extremo
sin excederlo no suena. Los demás controles, incluidos `r` y `q`, no
producen avisos.

`drops_adjust_density()` y `timer_adjust_hz()` devuelven 1 si saturan y
0 en caso contrario; `handle_key()` solicita `sound_beep()` únicamente
en el primer caso. El acceso al altavoz queda aislado en `sound.c` y
`sndstub.asm`. `sound_init()` instala un manejador de INT 1Ch que encadena
siempre el anterior y conserva registros y flags, sin llamar a DOS ni
depender del DS interrumpido.

El aviso se encola sin bloquear: empieza en el siguiente tick BIOS y
termina en el posterior, independientemente de la frecuencia de animación,
el sondeo del bucle y los frames lentos. Un nuevo aviso sustituye al
pendiente; si ya está sonando, prolonga el sonido hasta un tick completo
después del siguiente tick BIOS. No se acumula una cola de tonos.

Solo se programa el canal 2 del PIT, en modo 3, con divisor 761:
`1193182 / 761 = 1567,94 Hz`, la aproximación hardware más cercana a
1568 Hz. No se modifica el canal 0 ni la hora de DOS. Los bits 0-1 del
puerto `61h` conectan/desconectan el altavoz conservando los demás bits.
`sound_stop()` cancela el aviso, apaga el altavoz y restaura INT 1Ch por
el camino normal de salida, también con Ctrl+C/Ctrl+Break. No se restaura
un tono previo de otro programa. `-v` no inicializa el sonido.

### 5. `r` / `R`: restablecer ajustes

`r` y `R` restablecen inmediatamente la densidad a `DENSITY`, la frecuencia
a `TICK_HZ`, el selector de color de nuevas gotas a `HEAD_COLOR` y la lluvia
a ON. El ajuste de frecuencia se hace con `timer_set_hz()` sin reiniciar el
temporizador ni su fase. Las gotas existentes y las escrituras pendientes
conservan sus colores; solo las gotas creadas después del restablecimiento
usan el color inicial. También se reinicia la espera completa de 60 segundos
para el siguiente cambio automático de color.

Si `q`/`Q` ya inició la salida gradual, `r`/`R` restablece los otros ajustes
pero no reactiva la lluvia ni cancela la salida.

### 1. Flechas arriba/abajo: densidad

**Implementado.** `handle_key()` delega en
`drops_adjust_density(int delta)`, que conserva el estado privado y satura
antes de sumar para evitar desbordamiento incluso con deltas extremos.
`drops_init()` restablece la densidad al valor `DENSITY`.

- Se conservan el valor inicial 70, el rango inclusivo 1-200 y la tolerancia
  superior `DENSITY_TOLERANCE_PCT` del 10 %. El límite 200 corresponde al
  objetivo, no al número máximo de gotas (220 con la tolerancia actual).
- El salto es una suma o resta de 5 seguida de saturación, no un redondeo a
  múltiplos de 5: `5 -> 1 -> 6` al bajar y después subir; `196 -> 200`.
- La nueva densidad afecta al cálculo de reposición en la siguiente
  actualización. No elimina, acelera ni modifica gotas existentes. Si la
  población supera el nuevo máximo, no se crean gotas hasta que vuelva a
  haber hueco; las activas terminan normalmente.
- Se distinguen las flechas por el código BIOS: arriba `4800h`, abajo
  `5000h` (exploración `48h` / `50h`, ASCII cero). Se mantiene INT 16h
  clásico, compatible con el PC original; el teclado numérico cuenta como
  flecha cuando el BIOS lo entrega así. Los caracteres numéricos `8` y `2`
  no son controles.

### 2. `+` y `-`: frecuencia

**Implementado.** `handle_key()` delega en `timer_adjust_hz(int delta)`.
La frecuencia efectiva solo se almacena en `timer.c` (`timer_frequency`).
El ajuste satura antes de sumar, evitando desbordamientos con deltas
extremos, y delega en `timer_set_hz()`.

- Se conservan 15 Hz iniciales y el rango inclusivo 1-18 Hz; el paso es 1 Hz.
  Los extremos se saturan, sin vuelta circular.
- Se reconocen por el byte ASCII (`2Bh` y `2Dh`), tanto en el teclado
  principal como en el numérico si el BIOS devuelve esos caracteres.
  `=` y `_` no son equivalentes.
- El cambio se comunica a `timer_set_hz()` sin parar ni reiniciar el
  temporizador. Se conservan el acumulador y la referencia al último tick
  BIOS; la nueva frecuencia se usa al procesar el siguiente tick BIOS.
- Cambia el ritmo de toda la animación, incluidas las gotas existentes,
  manteniendo sus velocidades porcentuales. El ajuste no modifica el PIT y se
  conserva la aproximación temporal de ~18,2 Hz del BIOS.

### 3. `c` / `C`: color de las nuevas gotas

**Implementado.** `drops_cycle_color()` avanza el selector privado;
`create_drop()` copia su atributo en `struct drop.head_color`.

Se aceptan ambas mayúsculas/minúsculas por ASCII. El color inicial sigue
siendo verde intenso; la primera pulsación selecciona cian intenso.

| Orden cíclico | Cabeza brillante | Atributo de cabeza | Atributo de rastro |
|---------------|------------------|--------------------|-------------------|
| Inicial | Verde intenso | `0x0A` | `0x02` |
| 2 | Cian intenso | `0x0B` | `0x03` |
| 3 | Rojo intenso | `0x0C` | `0x04` |
| 4 | Magenta intenso | `0x0D` | `0x05` |
| 5 | Amarillo | `0x0E` | `0x06` |
| 6 | Blanco intenso | `0x0F` | `0x07` |
| 7 | Azul intenso | `0x09` | `0x01` |

Después de azul se vuelve a verde. Se excluye `0x08` (gris oscuro) porque
su rastro sería negro, invisible sobre el fondo. Todos los atributos
mantienen fondo negro y parpadeo desactivado.

El rastro se calcula siempre como `head_color - 0x08`: no es un parámetro
independiente. Cada gota captura el color de cabeza seleccionado al crearse
y lo conserva durante toda su vida; sus futuros pasos también usan ese
color y su rastro derivado. No se recolorean gotas anteriores ni escrituras
ya encoladas. «Nueva» se refiere a la creación lógica, no al momento del
primer dibujado: una gota creada antes de pulsar `c` conserva su color
aunque todavía no se haya mostrado.

#### Cambio automático de color

Cada `COLOR_CYCLE_SECONDS` (60 segundos) desde el inicio del temporizador,
el bucle principal llama a `drops_cycle_color()`, exactamente igual que
`c`/`C`, antes de crear las gotas del siguiente frame. Solo cambia el
selector de nuevas gotas; las existentes y las escrituras pendientes se
conservan. El ciclo sigue activo con lluvia OFF y durante la salida gradual.
Cada pulsación de `c`/`C` o `r`/`R` reinicia el intervalo completo de
60 segundos mediante `timer_reset_color_cycle()`, sin alterar la fase de
animación. `c`/`C` conserva la frecuencia; `r`/`R` la restablece a `TICK_HZ`.
Los ajustes de frecuencia con `+`/`-` no reinician el intervalo.

El módulo de temporizador acumula ticks BIOS transcurridos, no frames de
animación. Usa la aproximación existente de 18,2 Hz: 60 segundos equivalen
a 1092 ticks BIOS (aproximadamente un minuto). Conserva el resto temporal,
cuenta los ticks omitidos por frames lentos y compensa el reinicio del
contador BIOS a medianoche (`0x1800B0` ticks por día). El bucle consume cada
intervalo pendiente sin recuperar frames de animación atrasados.

### 4. Espacio: lluvia ON/OFF

**Implementado.** `drops_toggle_rain()` alterna el estado privado;
`drops_update()` comprueba OFF después del avance y eliminación de gotas,
antes de calcular la reposición.

- `rain_enabled` comienza en ON. Cada espacio (ASCII `20h`) alterna ON/OFF.
- OFF impide exclusivamente crear gotas nuevas. Las gotas existentes se
  dibujan, avanzan y borran normalmente hasta desaparecer; el temporizador,
  el teclado y el bucle principal siguen activos aunque la pantalla quede
  vacía. No es una pausa de la animación.
- Las gotas y escrituras ya preparadas antes del cambio a OFF se conservan,
  incluido el posible primer dibujado de una gota ya creada.
- Densidad, Hz y color siguen siendo modificables en OFF. Volver a ON
  conserva esos valores y reanuda el algoritmo normal de creación en la
  siguiente actualización, sin reinicializar ni forzar una población.
- Cualquier tecla no asignada sigue permitiendo salir en ambos estados.

Los pasos y límites se centralizan en `src\config.h`. El estado de
densidad, color seleccionado y habilitación de creación queda encapsulado
en el módulo de gotas; el temporizador conserva su frecuencia efectiva.
`handle_key()` coordina las acciones sin acceder a hardware directamente.

## Animación

### Concepto de gota

Una gota (`struct drop`) es una secuencia vertical de símbolos dentro de una
columna:

- **Cabeza:** posición más baja de la gota, dibujada con `head_color`.
  Cada vez que la gota avanza una fila, se escribe un símbolo aleatorio nuevo
  en la nueva posición de la cabeza. Si en un tick la gota no avanza, la
  cabeza **no cambia** de símbolo.
- **Rastro:** celdas por las que ya pasó la cabeza, dibujadas con
  `trail_color`. Al avanzar, la celda que era cabeza conserva su símbolo y
  pasa a color de rastro. Sus símbolos permanecen salvo las mutaciones
  aleatorias descritas más abajo, hasta que el final del rastro los borre
  o los sobrescriba otra gota.
- **Final del rastro:** justo por encima de la última celda del rastro se
  escribe un espacio en blanco que "borra" el carácter que hubiera.

La cabeza y el rastro se cuentan por separado: una gota con rastro de
longitud `L` ocupa `L + 1` filas visibles (cabeza + `L` celdas de rastro).

**Creación:** la columna (x, 0-79) y la fila inicial de la cabeza
(y, 0-`SPAWN_ROWS - 1`)
se eligen al azar en el momento de crear la gota. La fila inicial se limita
a las primeras `SPAWN_ROWS` (18) filas, porque la parte superior de la
pantalla está menos poblada que la inferior. La gota puede nacer sobre el
rastro de otra gota (lo sobrescribe). La gota nace **solo con la cabeza**;
su rastro se va formando a medida que avanza.

Cada gota guarda, como mínimo: columna, fila de la cabeza, longitud de
rastro, número de filas de rastro ya dibujadas, velocidad y acumulador de
avance. Desde la iteración 2 guarda además el atributo de cabeza capturado
al crearla; el atributo de rastro se deriva de él.

Los símbolos del rastro se almacenan en un buffer circular por gota. El índice
lógico 0 corresponde siempre a la celda justo detrás de la cabeza; los índices
siguientes representan celdas cada vez más antiguas. Al avanzar, se mueve el
inicio del anillo y se escribe el símbolo de la cabeza anterior en la nueva
posición 0, sin copiar el resto del buffer. El orden lógico, las posiciones en
pantalla, el crecimiento y el borrado del extremo no cambian. Las mutaciones
traducen su índice lógico a la posición física correspondiente.

**Interacción entre gotas:** pueden coexistir varias gotas en la misma
columna. No hay detección de colisiones: la que escribe después sobrescribe
a la otra. En particular, el espacio de borrado de una gota puede eliminar
celdas del rastro (o la cabeza) de otra; este efecto se acepta.

Una gota deja de existir cuando su final de rastro ha salido por debajo de
la última fila, es decir, cuando ya no le queda ninguna celda visible.

### Mutación del rastro

En cada tick, después de avanzar y eliminar gotas y antes de crear nuevas,
se calcula `(alive * TRAIL_MUTATION_DROPS_PCT + 50) / 100`, con aritmética
entera: redondeo al entero más cercano (mitades hacia arriba). Se selecciona
ese número de gotas al azar, sin repetir; todas las gotas activas cuentan,
incluidas las que aún solo tienen cabeza. Con el porcentaje inicial del 20 %,
con 0 gotas no se selecciona ninguna; con 1-4 se selecciona una; con 5-9
se seleccionan dos; con 10-14 se seleccionan tres y con 15-19 se seleccionan
cuatro.

Para cada seleccionada se realiza una prueba independiente con probabilidad
`TRAIL_MUTATION_CHANCE_PCT / 100`. Si tiene éxito y hay rastro dentro de
las filas 0-24, se elige uniformemente una de esas celdas y se sustituye su
símbolo por otro aleatorio del conjunto configurado, distinto del anterior.
No se cambia la cabeza ni el atributo de color. Si no tiene rastro visible
o el conjunto contiene un solo símbolo, no se modifica nada ni se elige
otra gota como sustituta.

La mutación se aplica incluso si la gota no avanzó y con lluvia OFF o salida
diferida. Se actualizan tanto `trail_symbols` como la cola de vídeo. Las
gotas nuevas participan a partir del siguiente tick. Se mantiene la regla
de solapamiento existente: «visible» significa dentro de la pantalla; no
se comprueba si otra gota había sobrescrito esa celda.

| Constante | Valor inicial | Rango |
|-----------|---------------|-------|
| `TRAIL_MUTATION_DROPS_PCT` | 20 | 0-100 |
| `TRAIL_MUTATION_CHANCE_PCT` | 20 | 0-100 |

Con cualquiera de los porcentajes a cero no se mutan símbolos. La selección
usa Fisher–Yates parcial simulado con un mapa disperso de los intercambios:
un bitmap de presencia se inicializa y solo se escriben los valores de los
índices consultados, sin copiar toda la población. No se reordenan las gotas
y se conserva el orden de selección de la implementación anterior para la
misma secuencia aleatoria; la muestra sigue siendo uniforme y sin reemplazo.
La cola conserva su capacidad de `MAX_DROPS * 4`: como máximo tres escrituras
de movimiento y una mutación por gota; los nacimientos solo ocupan huecos
disponibles.

### Longitud del rastro

Se asigna aleatoriamente a cada gota en su creación, dentro de un rango
definido por constantes:

| Constante | Valor inicial | Significado |
|-----------|---------------|-------------|
| `TRAIL_MIN` | 3 | Longitud mínima del rastro, en filas (sin contar la cabeza) |
| `TRAIL_MAX` | 20 | Longitud máxima del rastro, en filas (sin contar la cabeza) |

Para variar la longitud basta con modificar estas constantes, respetando
`1 <= TRAIL_MIN <= TRAIL_MAX`.

### Velocidad de las gotas

- Cada gota cae a velocidad constante durante toda su vida, pero gotas
  distintas pueden tener velocidades distintas.
- Velocidad máxima (100 %): una fila por tick del temporizador.
- Al crear una gota se le asigna una velocidad aleatoria, en porcentaje
  entero, en el rango `[SPEED_MIN_PCT, 100]`.

| Constante | Valor inicial | Significado |
|-----------|---------------|-------------|
| `SPEED_MIN_PCT` | 5 | Velocidad mínima de una gota, en % de la máxima |

Implementación (sin coma flotante, adecuada para un 8088): cada gota tiene
un acumulador de avance. En cada tick se le suma la velocidad de la gota;
cuando alcanza 100, se le resta 100 y la gota avanza una fila. Así una gota
al 5 % suma 5 puntos por tick y avanza una fila cada 20 ticks.

**Desfase inicial:** al crear una gota, su acumulador empieza en un valor
aleatorio entre 0 y 99. La velocidad de cada gota sigue siendo la suya
(aleatoria en `[SPEED_MIN_PCT, 100]`), pero se evita que las gotas creadas en
el mismo tick den sus pasos sincronizados. Ejemplo: dos gotas creadas a la
vez, ambas al 50 %, con acumuladores iniciales 0 y 60, avanzan en ticks
alternos (2, 4, 6... y 1, 3, 5...) en lugar de hacerlo siempre juntas. Con
velocidades distintas el desfase evita además que todas den su primer paso
en el mismo tick.

### Densidad y creación de gotas

La densidad se controla mediante la variable `int density`, con valores
entre 1 y 200. **Valor inicial: 70.** Indica el **número objetivo de gotas
visibles a la vez**. Todas las gotas activas se animan de forma entrelazada:
en cada tick se actualizan todas.

No es necesario reponer una gota en cuanto otra desaparece. El objetivo es
mantener el número de gotas visibles cercano a la densidad, con un margen
superior definido por constante:

| Constante | Valor inicial | Significado |
|-----------|---------------|-------------|
| `DENSITY_TOLERANCE_PCT` | 10 | Exceso permitido (%) sobre la densidad |
| `SPAWN_MAX_PCT` | 10 | Máximo de altas por tick (% de la densidad, mínimo 1) |

El programa arranca con **0 gotas**. En cada tick, al calcular el siguiente
estado:

1. Se avanzan las gotas activas y se eliminan las que han dejado de ser
   visibles. Se cuentan las que existen (`alive`) y se aplica la mutación
   aleatoria del rastro.
2. Se calcula el número máximo de gotas:
   `max_drops = density * (100 + DENSITY_TOLERANCE_PCT) / 100`
   (aritmética entera; se admite la imprecisión del redondeo con
   densidades bajas).
3. `missing = max_drops - alive`.
4. Si lluvia está ON y `missing > 0`, se limita
   `missing` a `max(1, density * SPAWN_MAX_PCT / 100)` y se crean
   `random_range(1, missing)` gotas en este tick (así la densidad objetivo
   se alcanza gradualmente, en varios ticks).
   Si no, no se crea ninguna.
5. Cada gota nueva recibe columna, fila inicial, longitud de rastro,
   velocidad y acumulador de avance aleatorios. Si su rastro potencial
   (`trail_length`) puede solaparse con otra gota de la misma columna, o
   la columna tiene una fusión en curso, la alta se descarta (los sorteos
   ya se han realizado) y se reintenta en ticks posteriores.

Como el bucle ejecuta "dibujar → calcular", una gota creada en un tick
aparece en pantalla en el siguiente redibujado (un frame de retraso); se
acepta.

`drops_update()` prepara las escrituras del siguiente frame en el orden en
que se producen. `drops_draw()` las aplica y vacía esa cola. Así el bucle de
la fase 5 puede dibujar antes de calcular el estado siguiente sin reordenar
los solapamientos. Solo se regeneran símbolos del rastro en las mutaciones.

El resultado es una subida progresiva desde 0 al arrancar y una población
que oscila por debajo de `max_drops`, normalmente cerca de la densidad.

La tabla de gotas es estática, dimensionada para el peor caso:
`MAX_DROPS = DENSITY_MAX * (100 + DENSITY_TOLERANCE_PCT) / 100` = 220 gotas.

La iteración 2 permite ajustar la densidad con flechas sin eliminar gotas
y condiciona la creación a lluvia ON, según «Controles interactivos».

### Fusión de gotas en la misma columna

Una gota rápida que alcanza por arriba a una más lenta de su misma columna
la **absorbe** para evitar que su cabeza y su borrado de cola corrompan el
rastro ajeno:

- Cada columna tiene una lista enlazada de sus gotas (`column_head[]` y
  `next` en cada gota; coste de unos pocos enteros por avance).
- Tras avanzar la gota A, para cada gota B de su columna con
  `A.speed > B.speed`, `B.row >= A.row` y
  `B.row - B.trail_count <= A.row`, B queda `absorbed`: deja de borrar su
  cola y de mutar el rastro; la cola de A barre sus celdas.
- Cuando `A.row == B.row`, B se marca `dead` y se elimina al inicio de su
  turno. El resultado visual es una sola gota rápida que arrastra a la lenta.
- Gotas con la misma velocidad nunca se alcanzan.

## Temporizador de animación

El ritmo de la animación lo marca un temporizador de frecuencia variable,
controlada mediante la variable privada `int timer_frequency` (`tick_hz`
en las fórmulas de este documento):

| Parámetro | Valor |
|-----------|-------|
| Rango permitido | 1 a 18 Hz, ambos incluidos |
| Valor inicial | 15 Hz |

En cada tick el programa redibuja la pantalla con el estado actual y calcula
el siguiente estado para el próximo redibujado. Desde la fase 2 de la
iteración 2, la frecuencia se ajusta con `+` / `-` sin reiniciar la fase.

### Aislamiento del temporizador

Todo el manejo del temporizador queda encapsulado en el módulo
`timer.h` / `timer.c`, con una interfaz independiente del mecanismo interno:

```c
void timer_start(int hz);
void timer_set_hz(int hz);
int  timer_adjust_hz(int delta);
int  timer_tick_pending(void);
int  timer_color_cycle_pending(void);
void timer_reset_color_cycle(void);
void timer_stop(void);
```

El resto del programa no accede directamente al BIOS ni al hardware de
temporización. Si más adelante se sustituye el mecanismo (por ejemplo,
reprogramando el PIT), solo cambiará este módulo.

### Implementación inicial: reloj del BIOS

Se usa **solo el reloj del BIOS**, aceptando tiempos aproximados y
fotogramas irregulares.

- No se reprograma el canal 0 del PIT ni se instala manejador de INT 08h. La hora de DOS
  no se ve afectada y `timer_stop` no necesita restaurar nada.
  El aviso de saturación usa exclusivamente el canal 2 del PIT y un
  manejador independiente de INT 1Ch; no altera este temporizador.
- Se sondea el contador de ticks del BIOS mediante INT 1Ah, función 00h
  (doble palabra equivalente a `0040:006C`, incrementada por INT 08h a
  ~18,2 Hz).
- Para aproximar `tick_hz` se usa un acumulador: en cada tick BIOS nuevo se
  suma `tick_hz * 10`; cuando el acumulador alcanza 182 se le resta 182 y se
  señala un tick de animación. La frecuencia media es correcta; el intervalo
  entre frames varía hasta un tick BIOS (~55 ms).
- Con el máximo de 18 Hz nunca hace falta más de un tick de animación por
  tick BIOS.
- Si se han perdido varios ticks BIOS (frame lento o desbordamiento del
  contador a medianoche), solo se señala un tick y se descartan los atrasados.
- El temporizador es independiente de la velocidad de la CPU.
- `timer_tick_pending()` también contabiliza el tiempo real transcurrido
  para el ciclo de color. `timer_color_cycle_pending()` consume un intervalo
  completo por llamada; devuelve cero si no hay ninguno o está detenido.
  `timer_start()` reinicia ambos acumuladores.
  `timer_reset_color_cycle()` descarta los intervalos de color pendientes y
  toma como referencia el reloj BIOS actual, sin modificar el reloj de
  animación ni arrancar un temporizador detenido. El intervalo de color se
  configura en `src\config.h` con `COLOR_CYCLE_SECONDS` (60 por defecto,
  entero positivo).

## Colores

`HEAD_COLOR` de `src\config.h` define el color inicial del selector.
`TRAIL_COLOR` es una expresión derivada para el rastro inicial, no una
configuración independiente. Los atributos iniciales son:

| Uso | Primer plano | Fondo | Atributo |
|-----|--------------|-------|----------|
| Cabeza | Verde intenso | Negro | `0x0A` |
| Rastro | Verde normal | Negro | `0x02` |

No se utilizará parpadeo. En CGA con monitor RGB estos atributos representan
los verdes previstos; en monitores monocromos o de vídeo compuesto la
apariencia puede ser distinta. En la iteración 2 el rastro se deriva
restando `COLOR_BRIGHT_OFFSET` (`0x08`). Cada gota conserva su propio
color. El ciclo y la tecla se definen en «Controles interactivos».

### Estrella fugaz

Al crear una gota, con probabilidad `1 / SHOOTING_STAR_ONE_IN` (500) es una
«estrella fugaz»: su cabeza usa `SHOOTING_STAR_COLOR` (`0x0F`, blanco
brillante) y su velocidad es siempre la máxima (100 %). El rastro conserva
el color habitual de la gota (`trail_color`, fijado al crearla), también en
las mutaciones.

## Conjunto de símbolos configurable

Los símbolos se definen en `src\drops.c` mediante un array constante de
`unsigned char`, con un byte sin signo por elemento. Sus 55 glifos CP437
se expresan exclusivamente con valores decimales para evitar dependencias
de la codificación del fuente:

```c
static const unsigned char symbols[] = {
    1, 2, 3, 4, 5, 6, 11, 12, 14, 15, 16, 17, 18, 20, 21, 30, 31,
    155, 156, 157, 158, 159, 168, 170, 171, 172, 174, 175,
    224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236,
    237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 251, 252
};
static int symbol_count = sizeof(symbols) / sizeof(symbols[0]);
```

La selección incluye símbolos visuales de control, signos y monedas,
letras griegas y símbolos matemáticos. Los códigos de control son seguros
porque se escriben directamente en VRAM, sin interpretación de consola.
Se excluyen ASCII 32-126, espacios en blanco, marcos/cajas (179-218) y
bloques sólidos/tramados (176-178, 219-223). El espacio solo se usa para
borrar el final del rastro.

**Cómo modificar los símbolos:** eliminar o añadir códigos decimales en
`symbols`, manteniendo al menos un elemento. El array no lleva terminador
nulo y `symbol_count` se calcula automáticamente con `sizeof`; la selección
aleatoria se limita a sus elementos. No cambian los colores ni las
escrituras en memoria de vídeo.

## Resumen de parámetros configurables

Todos se centralizan en `src\config.h` (constantes) y en las definiciones de
las variables de estado, con un comentario que explique su uso.

| Nombre | Tipo | Rango | Inicial | Modificable en ejecución (iteración 2) |
|--------|------|-------|---------|-----------------------------------|
| `density` | variable `int` | 1-200 | 70 | Sí |
| `timer_frequency` (`tick_hz`) | variable privada `int` | 1-18 | 15 | Sí |
| `head_color` | selección para nuevas gotas y copia por gota | `0x09`-`0x0F`, ciclo desde verde | `0x0A` | Sí, solo selección |
| `trail_color` | valor derivado, no configurable independiente | `head_color - 0x08` | `0x02` | Indirectamente |
| `rain_enabled` | estado booleano `int` | 0 / 1 | 1 (ON) | Sí |
| `DENSITY_MIN` / `DENSITY_MAX` | constantes implementadas | 1 / 200 | 1 / 200 | No |
| `DENSITY_STEP` | constante implementada | 5 | 5 | No |
| `TICK_HZ_MIN` / `TICK_HZ_MAX` | constantes implementadas | 1 / 18 | 1 / 18 | No |
| `TICK_HZ_STEP` | constante implementada | 1 | 1 | No |
| `LIMIT_BEEP_HZ` | constante | 19-1193182 Hz (divisor PIT de 1-65535) | 1568 Hz | No |
| `COLOR_BRIGHT_OFFSET` | constante implementada | `0x08` | `0x08` | No |
| `symbols` / `symbol_count` | array `const unsigned char` / `int` calculado con `sizeof` | Selección CP437 | 55 símbolos | No |
| `DENSITY_TOLERANCE_PCT` | constante | ≥ 0 | 10 | No |
| `SPAWN_MAX_PCT` | constante | ≥ 1 | 10 | No |
| `SPAWN_ROWS` | constante | 1-`VIDEO_ROWS` | 18 | No |
| `SPEED_MIN_PCT` | constante | 1-100 | 5 | No |
| `TRAIL_MIN` | constante | ≥ 1 | 3 | No |
| `TRAIL_MAX` | constante | ≥ `TRAIL_MIN` | 20 | No |
| `TRAIL_MUTATION_DROPS_PCT` | constante | 0-100 | 20 | No |
| `TRAIL_MUTATION_CHANCE_PCT` | constante | 0-100 | 20 | No |
| `SHOOTING_STAR_ONE_IN` | constante | ≥ 1 | 500 | No |
| `SHOOTING_STAR_COLOR` | constante | 0x00-0x0F | 0x0F | No |
| `CGA_NO_SNOW` | macro de compilación | 0 / 1 | 0 | No |

`DENSITY`, `TICK_HZ` y `HEAD_COLOR` definen los valores iniciales, no los
pasos ni el estado mutable. `drops_init()` restablece densidad, selector
verde y lluvia ON, además de vaciar gotas y cola.

## Generador aleatorio

Desde la optimización 1 (`docs\plan_optimizacion.md`) se usa un generador
propio en `src\rng.c`; ya no se enlazan `rand()` / `srand()`.

- Algoritmo: xorshift de 16 bits con desplazamientos (7, 9, 8). Periodo
  65535; el estado nunca vale cero. Solo usa desplazamientos y XOR de
  16 bits (el `<< 8` se compila como movimiento de byte).
- Semilla: parte baja del contador de ticks del BIOS al arrancar, para que
  cada ejecución sea distinta; si vale cero se sustituye por 1.
- Todo el código usa la función propia `int random_range(int min, int max)`
  (ambos incluidos, admite rango invertido), en lugar de llamar
  directamente al generador.
- Mapeo de rango sin división: `min + ((estado * rango) >> 16)`, con una
  única instrucción `MUL` de 16x16 bits del 8088. Para evitar la llamada
  de Watcom a `__U4M` (multiplicación de 32 bits) se usa
  `#pragma aux mul_high`, la única extensión de Open Watcom del módulo.
  Un rango de 65536 valores se trata aparte devolviendo el estado.
- Sesgo: sobre un periodo completo, las frecuencias de cada valor difieren
  como mucho en una unidad (p. ej. 131-132 por valor con rango 500), sesgo
  inferior al del `rand() % n` anterior. `PHASE4` lo comprueba.
- Coste estimado frente al anterior: se eliminan el LCG de 32 bits y la
  división del módulo (cientos de ciclos cada uno en el 8088); la función
  ocupa 67 bytes y ejecuta una sola `MUL`.

## Acceso a vídeo

Por rendimiento en un 8088, se escribe **directamente en la memoria de vídeo**
de CGA en modo texto (segmento `B800h`), sin usar INT 10h para el dibujado.

- Cada celda ocupa 2 bytes: carácter y atributo. Offset de la celda (x, y):
  `(y * 80 + x) * 2`.
- Se accede mediante un puntero `far` a `B800:0000`.
- Solo se escriben las celdas que cambian en cada tick (nueva cabeza, antigua
  cabeza que pasa a rastro, espacio de borrado y mutaciones del rastro),
  no la pantalla completa.
- INT 10h se usa para fijar el modo de vídeo y la posición y forma del cursor;
  el dibujado se realiza directamente en memoria.
- Todo acceso a vídeo pasa por el módulo de vídeo: `video_init()`,
  `video_put(x, y, ch, attr)`, `video_shutdown()`
  (restauración final solo por BIOS: modo 03h, cursor, página 0). El
  programa de prueba de fase 2 escribe dos celdas con los atributos verde
  intenso y verde normal antes de limpiar y restaurar el cursor.
- `video_put` calcula la celda con una tabla de inicios de fila
  (`VIDEO_ROWS` entradas, rellenada en `video_init()`) y escribe carácter y
  atributo empaquetados en una sola palabra de 16 bits sobre un puntero `far`
  con segmento constante `B800h`. Las dimensiones `VIDEO_COLUMNS` y
  `VIDEO_ROWS` están en `config.h`. Sigue validando los límites.

### Preparación para evitar la "nieve" de CGA

En la versión inicial **no** se espera al retrazado: se acepta la posible
"nieve" de una CGA real a cambio de rendimiento. El programa queda preparado
para cambiarlo:

- La macro de compilación `CGA_NO_SNOW` (0 por defecto) activa la espera al
  retrazado horizontal (bit 0 del puerto de estado `3DAh`) antes de cada
  escritura en `video_put`.
- Como todas las escrituras pasan por `video_put`, el cambio queda aislado
  en el módulo de vídeo.

## Estructura del proyecto

```
matrix-screensvr\
├── makefile           (wmake)
├── .gitignore         excluye target\
├── dosbox.conf        perfil de DOSBox-X para pruebas
├── README.md
├── AGENTS.md
├── docs\
│   ├── diseno_tecnico.md
│   └── plan2.md       controles interactivos
├── src\               solo código fuente; nunca se generan ficheros aquí
│   ├── main.c         bucle principal, inicio, salida y handle_key
│   ├── config.h       constantes y valores iniciales configurables
│   ├── keyboard.c/.h  consulta no bloqueante, vaciado del buffer, Ctrl+Break
│   ├── timer.c/.h     temporizador aislado (contador de ticks del BIOS)
│   ├── sound.c/.h     aviso de saturación mediante el altavoz del PC
│   ├── sndstub.asm    inicio/apagado por INT 1Ch, encadenando el anterior
│   ├── video.c/.h     modo de vídeo, cursor, escritura en B800h
│   ├── drops.c/.h     estado y lógica de las gotas, símbolos
│   └── rng.c/.h       envoltorio del generador aleatorio
└── target\            generado por el build (excluido de git)
    ├── *.obj
    ├── MATRIX.MAP
    └── MATRIX.COM
```

El reparto exacto de funciones entre módulos se puede ajustar al implementar.

## Construcción

| Aspecto | Decisión |
|---------|----------|
| Compilador | Open Watcom 1.9, disponible en el `PATH` (`wcc`, `wlink`, `wmake`) |
| Formato | `.COM` (modelo tiny generado por `wlink system com`) |
| Ejecutable | `target\MATRIX.COM` |
| CPU objetivo | 8086/8088 (opción `-0`) |
| Optimización | Velocidad |
| Build | `makefile` para `wmake` en la raíz |

Al estilo de Maven en Java, todo lo generado (objetos, mapa de enlazado,
ejecutable y ficheros temporales) va a `target\`, fuera de `src\`. El
`makefile` crea `target\` si no existe, y `target\` figura en `.gitignore`.

Objetivos del `makefile`:

- `all` (por defecto): ejecuta `clean`, compila los `.c` de `src\` en
  `target\*.obj` y enlaza `target\MATRIX.COM`.
- `run`: ejecuta `all` y lanza `MATRIX.COM` en DOSBox-X. Al
  terminar el programa, DOSBox-X se cierra automáticamente.
- `test`: ejecuta `clean`, compila y ejecuta `PHASE4.COM`, `CONTROLS.COM`,
  `TIMERTST.COM` y `SOUNDTST.COM` en DOSBox-X; exige `PASS` en los cuatro
  informes de `target\`.
  Ejecuta `PHASE4` con `cycles=max`, ya que sus comprobaciones lógicas
  usan vídeo en memoria y no esperan ticks reales. Restaura
  `cycles=fixed 240` antes de `CONTROLS`, `TIMERTST` y `SOUNDTST`, conservando las
  condiciones de las pruebas de hardware y temporización. No reduce la
  cobertura exhaustiva ni modifica `dosbox.conf` o el objetivo `run`.
- `clean`: elimina `target\`.
- `bench`: ejecuta `clean`, compila y ejecuta `VIDBENCH.COM` en DOSBox-X.

Los objetivos públicos usan invocaciones secuenciales de `wmake`: primero
la limpieza y después la construcción, propagando `DEBUG` cuando está
definido. `prepare`, `check` y `benchmark` son objetivos auxiliares.

Solo después de enlazar correctamente `target\MATRIX.COM`, se copia el
ejecutable a cada directorio de `COPY_DIRS`, una lista de rutas absolutas
entre comillas definida en el `makefile`: `E:\DosBoxData\C` y
`E:\RetroComp\FTP server`. Cada destino se comprueba por separado: si no
existe como directorio, se omite sin crearlo; si existe, se copia
`MATRIX.COM` sobrescribiendo sin preguntar. Un fallo de compilación o enlace
impide las copias y un error de copia hace fallar el build.
`test` y `bench` solo construyen sus ejecutables de prueba, sin distribuir
`MATRIX.COM`.

Variante de depuración: `wmake DEBUG=1` compila sin optimizar y con
información de depuración (`-d2`), manteniendo el resto de opciones.

`wmake SSDIAG=1` incluye en `MATRIXSS.COM` la traza de lectores y la
cadena de MCB de `MATRIXSS -d` (unos 1,8 KB residentes más; ver
`docs\tsr_loader.md`). Se propaga a `test` y puede combinarse con `DEBUG`.

Opciones previstas para `wcc` (a validar al implementar):

- `-0`: solo instrucciones 8086/8088.
- `-ms`: modelo pequeño C16; el enlazador con `system com` genera el `.COM`.
- `-obehiklnotx -oe=40`: optimizar para velocidad (`-ox` ampliado con
  inlining de intrínsecos `-oi`, bucles `-ol`, `-oh` y más inlining `-oe=40`).
- `-zp1`: sin relleno en estructuras (el bus de 8 bits del 8088 no penaliza
  accesos desalineados).
- `-s`: sin comprobación de desbordamiento de pila.
- `-bt=dos`: destino DOS.
- `-zq`: salida silenciosa.
- `-fo=target\`: objetos en `target\`.

Enlazado con `wlink system com`, generando también el fichero de mapa en
`target\`.

## Pruebas

Se prueba en **DOSBox-X**, instalado en `C:\DOSBox-X` (no está en el
`PATH`; ejecutable `C:\DOSBox-X\dosbox-x.exe`). El objetivo `run` del
`makefile` lo invoca con la ruta completa, montando `target\` como unidad C:.

Perfil de emulación (aproximadamente un 8088 a 4,77 MHz con CGA):

| Ajuste | Valor |
|--------|-------|
| `machine` | `cga` |
| `cputype` | `8086` |
| `cycles` | `fixed 240` |

La configuración de DOSBox-X se guarda en el repositorio (por ejemplo
`dosbox.conf` en la raíz) para que las pruebas sean reproducibles.

**Validación de fase 6:** se completaron los builds optimizado y de
depuración, `wmake clean`, y `wmake test` produjo `PASS`. En `wmake run` se
observó la lluvia animada; una tecla normal devolvió el control al intérprete
de DOS y DOSBox-X se cerró como está configurado. La captura de la transición
con DOSBox-X abierto confirmó la pantalla limpia y el cursor visible después
de salir.

Pruebas posteriores en hardware real (8088 + CGA) validaron el programa y\nCtrl+C/Ctrl+Break (salida con pantalla borrada). Limitación observada: con\ncierta densidad y frecuencia la animación se atasca levemente en el 8088.

**Validación de iteración 2, fase 1:** builds limpios optimizado y
`DEBUG=1`; `wmake test` dio `PASS` en `PHASE4.TXT` y `CONTROLS.TXT` en ambas
variantes. Se comprobaron saltos, saturación, deltas extremos, reinicio de
densidad, capacidad de 220, conservación y descenso natural de población,
reanudación de creación y despacho de teclas sin modificar el bucle.
Las pruebas llaman al manejador real con códigos BIOS; no sustituyen una
prueba interactiva de flechas ni de Ctrl+C/Ctrl+Break físicos en el emulador.

**Validación de iteración 2, fase 2:** builds limpios optimizado y
`DEBUG=1`; los tres informes de `wmake test` dieron `PASS` en ambas
variantes. Se verifican pasos de 1 Hz, límites 1-18, deltas extremos,
conservación de acumulador/referencia BIOS/estado de marcha y ausencia de
reinicio al ajustar un temporizador parado. El manejador real reconoce
ASCII `+` / `-` del teclado principal y numérico, sin aceptar `=` / `_`.
Con ticks simulados se comprueban las 18 frecuencias y la aplicación del
ajuste en el siguiente tick BIOS, sin duplicar ticks. Una prueba adicional
recibe ticks del BIOS real de DOSBox-X con la frecuencia ajustada.
La prueba interactiva de `+` / `-` sigue pendiente.

**Validación de iteración 2, fases 3-4:** builds limpios optimizado y
`DEBUG=1`; `PHASE4`, `CONTROLS` y `TIMERTST` dieron `PASS` en DOSBox-X en
ambas variantes. Se comprobaron los siete colores y sus rastros, color
conservado en gotas previas y al compactar, escrituras de nacimiento
pendientes, OFF sin creaciones y con vaciado natural de gotas/pantalla,
reinicio del estado y ON con ajustes conservados. El despacho real se
verifica en ambos modos, incluidos `c`/`C`, espacio, otros controles a
1 Hz y códigos de salida. No se modificó el bucle ni la limpieza.
El `.COM` ocupa 4186 bytes optimizado (antes 4084) y 5132 en depuración.
El mapa optimizado sitúa `DGROUP` en `0x29A2` bytes, dentro del segmento
de 64 KiB; se mantiene la tabla estática de 220 gotas.
Ctrl+C/Ctrl+Break y hardware real se validaron después (ver arriba).

**Validación del restablecimiento:** `CONTROLS` comprueba `r`/`R`, los cuatro
valores predeterminados, la conservación de gotas/escrituras pendientes y
fase del temporizador, y que un restablecimiento no cancele una salida ya
iniciada por `q`. La prueba interactiva continúa pendiente.

**Validación de mutaciones del rastro:** `PHASE4` añade pruebas con
aleatoriedad controlada: redondeo para poblaciones de 0 a 220, selección
sin reemplazo, umbral inclusivo del 10 %, sustitución distinta del símbolo
anterior, límites visibles con cabeza fuera de pantalla, conservación de
cabeza/color y cola de vídeo. También cubre gotas sin rastro, conjunto de
un símbolo, mutación sin avance, lluvia OFF, salida diferida, exclusión de
gotas eliminadas y recién creadas y capacidad de cola con población máxima.

**Validación del buffer circular:** `PHASE4` comprueba el orden lógico y el
crecimiento en cada avance para todas las longitudes entre `TRAIL_MIN` y
`TRAIL_MAX`, incluyendo el llenado y varios envolvimientos del índice. Las
pruebas de mutación usan un inicio desplazado para comprobar que la selección
de celdas visibles y la escritura de vídeo no dependen del orden físico.

**Validación de la selección dispersa:** `PHASE4` ejecuta la selección para
las 90 combinaciones posibles de extracciones al elegir dos gotas de una
población de 10; cada muestra ordenada aparece exactamente una vez. También
comprueba los límites de población de 0 a 220, la cantidad seleccionada y el
comportamiento de mutación.

**Validación de la optimización 1 (generador aleatorio):** builds limpios
optimizado y `DEBUG=1`; `PHASE4`, `CONTROLS` y `TIMERTST` dieron `PASS` en
ambas variantes. `PHASE4` añade un periodo completo con rango 1-500 (todos
los valores con 131-132 apariciones), dispersión en una racha corta de
1000 valores y el rango `INT_MIN`-`INT_MAX`. `MATRIX.COM` optimizado pasa de
12668 a 12644 bytes. Ejecución en DOSBox-X validada; la medición en el 8088
real queda a cargo del usuario.

## Documentación del repositorio

- `README.md`: descripción, requisitos, compilación, ejecución y
  configuración (incluida la modificación de `symbols` / `symbol_count`).
- `AGENTS.md`: guía para agentes de IA (estructura, convenciones, build,
  prueba en DOSBox-X).
- `docs\diseno_tecnico.md`: este documento.
- `docs\plan2.md`: plan incremental y criterios de aceptación de los controles
  interactivos (iteración 2).
- `docs\plan_optimizacion.md`: plan priorizado de optimización de
  rendimiento para el 8088 y estado de cada medida.

El repositorio git lo inicializa el usuario; los agentes no deben ejecutar
`git init`.

## Restricciones y decisiones técnicas pendientes

- Concretar la versión mínima de MS-DOS (previsiblemente 2.0 o superior).

## Preguntas para la siguiente iteración

No quedan preguntas abiertas que bloqueen la implementación de la versión
inicial ni de los controles de la iteración 2. Se han confirmado el ciclo
de siete colores, `c`/`C`, salida con teclas no asignadas, reducción natural
de población y OFF sin congelación. Pendientes fuera de esta iteración:

1. Validación de rendimiento y nieve en CGA real.
2. Versión mínima de MS-DOS.

## Criterios de aceptación de la iteración 2

- Cada control cumple su fila de la tabla y no provoca la salida, incluso
  en los límites o con lluvia OFF.
- Densidad: saltos saturados de 5, incluidos `5 -> 1 -> 6` y `196 -> 200`;
  nunca se borran gotas anticipadamente para reducir población.
- Frecuencia: saltos saturados de 1 entre 1 y 18 Hz, sin reinicio del
  acumulador ni del estado de las gotas.
- Saturación: aviso de 1568 Hz solo al exceder un límite de densidad o Hz,
  con duración de un tick BIOS completo y sin bloquear la animación.
  `CONTROLS` comprueba el despacho y los extremos exactos/parciales;
  `SOUNDTST` comprueba divisor, activación/apagado por ticks reales sin
  sondeo de animación, cancelación y restauración de INT 1Ch.
- Colores: siete cambios devuelven al verde; todos los rastros son el color
  de su propia cabeza menos `0x08`, sin recolorear gotas previas ni la cola
  de escrituras pendiente.
- `r` / `R`: restablece densidad, frecuencia, color de nuevas gotas y lluvia
  según los valores iniciales, sin cambiar las gotas existentes ni reiniciar
  la fase del temporizador; no cancela una salida iniciada por `q`.
- OFF: cero creaciones tras procesar el espacio; las gotas ya creadas
  terminan normalmente y sus escrituras pendientes se respetan. ON vuelve
  a crear según la densidad, manteniendo todos los ajustes.
- Se conservan el sondeo entre ticks, la repetición BIOS, las reglas de
  solapamiento y la limpieza de pantalla, cursor y vectores al salir.
- Ctrl+C/Ctrl+Break y CGA/8088 físicos validados por el usuario.
- El código conserva C89, instrucciones 8086/8088, memoria estática y salida
  del build exclusivamente en `target\`.

## Criterios de aceptación iniciales

- El ejecutable funciona en MS-DOS de 16 bits con CPU 8088 y CGA.
- El inicio establece texto 80x25, limpia la pantalla con fondo negro, oculta
  el cursor y vacía el buffer del teclado.
- Las gotas caen de arriba abajo con cabeza en verde intenso y rastro en
  verde normal; el final del rastro se borra con un espacio.
- Los símbolos del rastro no cambian hasta ser borrados o sobrescritos, y la
  cabeza no cambia de símbolo si la gota no avanza.
- Cada gota nueva nace solo con la cabeza, en columna y fila aleatorias, con
  velocidad constante aleatoria en `[SPEED_MIN_PCT, 100]` %, acumulador de
  avance inicial aleatorio (0-99) y longitud de rastro aleatoria en
  `[TRAIL_MIN, TRAIL_MAX]` (sin contar la cabeza).
- Se arranca con 0 gotas; en cada tick se crean entre 1 y `missing` gotas
  nuevas, con `missing = density * (100 + DENSITY_TOLERANCE_PCT) / 100 - alive`
  limitado a `max(1, density * SPAWN_MAX_PCT / 100)`.
- Los símbolos son los 55 glifos CP437 seleccionados en el array constante
  `symbols`, con su tamaño calculado automáticamente en `symbol_count`.
- La animación avanza con un temporizador de 1-18 Hz (15 Hz inicial),
  encapsulado en su propio módulo y basado en el contador de ticks del BIOS.
- El bucle principal escucha el teclado continuamente y delega cada tecla en
  `handle_key`; en la versión inicial cualquier tecla termina el programa.
- Ctrl+C y Ctrl+Break no abortan el programa: provocan una salida limpia.
- Al salir, la pantalla se limpia, el cursor vuelve a ser visible, los
  vectores de interrupción se restauran y la tecla pulsada no llega a DOS.
- El dibujado escribe directamente en `B800h`, aislado en el módulo de vídeo
  y preparado (`CGA_NO_SNOW`) para esperar al retrazado.
- Los números aleatorios se obtienen a través de `random_range`, sobre un
  xorshift de 16 bits propio (sin `rand()` ni divisiones).
- Identificadores en inglés; código en módulos dentro de `src\`.
- `wmake` genera en `target\` todos los objetos y `MATRIX.COM` (8088,
  optimizado para velocidad) sin crear ficheros en `src\`; `target\` está
  en `.gitignore`.
- `wmake run` lanza el programa en DOSBox-X con el perfil CGA/8086 y
  DOSBox-X se cierra al terminar.
- Al salir de la animación no se muestra ningún mensaje; con `-v` se imprime
  `Matrix screensaver by Chusete (2026) - Build: <fecha> <hora>` en `stderr`,
  seguido de un texto de ayuda con las teclas disponibles y sus funciones,
  y se termina sin iniciar la animación.
- Todos los parámetros de la tabla de resumen están centralizados y
  documentados.
- Comentarios del código en español.
