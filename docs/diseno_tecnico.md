# Diseño Técnico

| Campo | Contenido |
|-------|----------|
| Proyecto | matrix-screensvr |
| Lenguaje | C (C89); extensiones de Open Watcom solo si son necesarias |
| Plataforma destino | MS-DOS de 16 bits, modo real, CPU 8088 y adaptador CGA |
| Toolchain | Open Watcom 1.9 (`wcc`, `wlink`, `wmake`), ejecutable `.COM` |
| Estado | Fase 6 completada; compilación, pruebas lógicas y lluvia validadas en DOSBox-X |
| Propósito del doc. | Definición de requisitos y decisiones pendientes |

---

## Objetivo y alcance inicial

Crear un pequeño protector de pantalla de ejecución manual, inspirado en la
lluvia de símbolos de Matrix. No se requiere por ahora un programa residente
(TSR), detección de inactividad ni integración automática con MS-DOS.

Debe funcionar en un 8088 con CGA real, sin depender de instrucciones de CPU
posteriores ni de prestaciones de EGA/VGA. La pantalla será de texto de 80
columnas por 25 filas. No se detecta el adaptador de vídeo: se asume CGA o
compatible. El programa no acepta parámetros por línea de comandos.

## Convenciones de código

- Identificadores (variables, funciones, constantes, tipos, ficheros) en
  **inglés**. Los nombres usados en este documento son los previstos.
- Comentarios del código en **español**.
- C89: declaraciones al principio de cada bloque, sin comentarios `//`.
- Nombres de fichero en formato 8.3 compatible con DOS.

## Ciclo de ejecución

1. Al iniciar:
   - Establecer el modo de texto estándar 80x25 en color (modo BIOS 03h) y
     dejar la pantalla vacía con fondo negro.
   - Ocultar el cursor (INT 10h, función 01h).
   - Instalar los manejadores de Ctrl+Break (ver más abajo).
   - Descartar cualquier tecla pendiente en el buffer del teclado, para que
     una pulsación previa no termine el programa nada más empezar.
   - Inicializar la semilla del generador aleatorio y el temporizador.
2. Ejecutar el bucle principal de forma indefinida, hasta que el manejador
   de teclado indique que hay que salir.
3. Al salir:
   - Finalizar el temporizador.
   - Restaurar los manejadores de Ctrl+Break originales.
   - Borrar la pantalla y situar el cursor en la esquina superior izquierda.
   - Restaurar el cursor visible estándar.
   - Devolver el control a MS-DOS sin mostrar ningún mensaje.

La tecla que provoca la salida se consume (se lee del buffer), de modo que no
llega al intérprete de comandos. Restaurar el modo de vídeo previo no forma
parte de los requisitos actuales.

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

**Versión inicial:** cualquier tecla provoca la salida. Las teclas especiales
y sus acciones se definirán en otra iteración.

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
  pasa a color de rastro. Sus símbolos **no cambian**; permanecen en pantalla
  hasta que el final del rastro los borre o los sobrescriba otra gota.
- **Final del rastro:** justo por encima de la última celda del rastro se
  escribe un espacio en blanco que "borra" el carácter que hubiera.

La cabeza y el rastro se cuentan por separado: una gota con rastro de
longitud `L` ocupa `L + 1` filas visibles (cabeza + `L` celdas de rastro).

**Creación:** la columna (x, 0-79) y la fila inicial de la cabeza (y, 0-24)
se eligen al azar en el momento de crear la gota, sin restricciones: una gota
puede nacer en cualquier fila, incluidas las más bajas, y también sobre el
rastro de otra gota (lo sobrescribe). La gota nace **solo con la cabeza**;
su rastro se va formando a medida que avanza.

Cada gota guarda, como mínimo: columna, fila de la cabeza, longitud de
rastro, número de filas de rastro ya dibujadas, velocidad y acumulador de
avance.

**Interacción entre gotas:** pueden coexistir varias gotas en la misma
columna. No hay detección de colisiones: la que escribe después sobrescribe
a la otra. En particular, el espacio de borrado de una gota puede eliminar
celdas del rastro (o la cabeza) de otra; este efecto se acepta.

Una gota deja de existir cuando su final de rastro ha salido por debajo de
la última fila, es decir, cuando ya no le queda ninguna celda visible.

### Longitud del rastro

Se asigna aleatoriamente a cada gota en su creación, dentro de un rango
definido por constantes:

| Constante | Valor inicial | Significado |
|-----------|---------------|-------------|
| `TRAIL_MIN` | 3 | Longitud mínima del rastro, en filas (sin contar la cabeza) |
| `TRAIL_MAX` | 25 | Longitud máxima del rastro, en filas (sin contar la cabeza) |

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
| `SPEED_MIN_PCT` | 50 | Velocidad mínima de una gota, en % de la máxima |

Implementación (sin coma flotante, adecuada para un 8088): cada gota tiene
un acumulador de avance. En cada tick se le suma la velocidad de la gota;
cuando alcanza 100, se le resta 100 y la gota avanza una fila. Así una gota
al 50 % avanza una fila cada dos ticks.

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
entre 1 y 100. **Valor inicial: 50.** Indica el **número objetivo de gotas
visibles a la vez**. Todas las gotas activas se animan de forma entrelazada:
en cada tick se actualizan todas.

No es necesario reponer una gota en cuanto otra desaparece. El objetivo es
mantener el número de gotas visibles cercano a la densidad, con un margen
superior definido por constante:

| Constante | Valor inicial | Significado |
|-----------|---------------|-------------|
| `DENSITY_TOLERANCE_PCT` | 10 | Exceso permitido (%) sobre la densidad |

El programa arranca con **0 gotas**. En cada tick, al calcular el siguiente
estado:

1. Se avanzan las gotas activas y se eliminan las que han dejado de ser
   visibles. Se cuentan las que existen (`alive`).
2. Se calcula el número máximo de gotas:
   `max_drops = density * (100 + DENSITY_TOLERANCE_PCT) / 100`
   (aritmética entera; se admite la imprecisión del redondeo con
   densidades bajas).
3. `missing = max_drops - alive`.
4. Si `missing > 0`, se crean `random_range(1, missing)` gotas en este tick.
   Si no, no se crea ninguna.
5. Cada gota nueva recibe columna, fila inicial, longitud de rastro,
   velocidad y acumulador de avance aleatorios.

Como el bucle ejecuta "dibujar → calcular", una gota creada en un tick
aparece en pantalla en el siguiente redibujado (un frame de retraso); se
acepta.

`drops_update()` prepara las escrituras del siguiente frame en el orden en
que se producen. `drops_draw()` las aplica y vacía esa cola. Así el bucle de
la fase 5 puede dibujar antes de calcular el estado siguiente sin reordenar
los solapamientos ni regenerar símbolos que ya estaban en el rastro.

El resultado es una subida progresiva desde 0 al arrancar y una población
que oscila por debajo de `max_drops`, normalmente cerca de la densidad.

La tabla de gotas será estática, dimensionada para el peor caso:
`MAX_DROPS = 100 * (100 + DENSITY_TOLERANCE_PCT) / 100` = 110 gotas.

En la versión inicial la densidad es fija; más adelante se podrá modificar
mediante teclas a través del manejador de teclado.

## Temporizador de animación

El ritmo de la animación lo marca un temporizador de frecuencia variable,
controlada mediante la variable `int tick_hz`:

| Parámetro | Valor |
|-----------|-------|
| Rango permitido | 1 a 18 Hz, ambos incluidos |
| Valor inicial | 8 Hz |

En cada tick el programa redibuja la pantalla con el estado actual y calcula
el siguiente estado para el próximo redibujado. En la versión inicial la
frecuencia es fija; más adelante podrá modificarse mediante teclas.

### Aislamiento del temporizador

Todo el manejo del temporizador queda encapsulado en el módulo
`timer.h` / `timer.c`, con una interfaz independiente del mecanismo interno:

```c
void timer_start(int hz);
void timer_set_hz(int hz);
int  timer_tick_pending(void);
void timer_stop(void);
```

El resto del programa no accede directamente al BIOS ni al hardware de
temporización. Si más adelante se sustituye el mecanismo (por ejemplo,
reprogramando el PIT), solo cambiará este módulo.

### Implementación inicial: reloj del BIOS

Se usa **solo el reloj del BIOS**, aceptando tiempos aproximados y
fotogramas irregulares.

- No se reprograma el PIT ni se instala manejador de INT 08h. La hora de DOS
  no se ve afectada y `timer_stop` no necesita restaurar nada.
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

## Colores

Los dos colores están definidos en un par de variables independientes,
`head_color` y `trail_color`, y no dispersos por el código de animación.

| Uso | Primer plano | Fondo | Atributo |
|-----|--------------|-------|----------|
| Cabeza | Verde intenso | Negro | `0x0A` |
| Rastro | Verde normal | Negro | `0x02` |

No se utilizará parpadeo. En CGA con monitor RGB estos atributos representan
los verdes previstos; en monitores monocromos o de vídeo compuesto la
apariencia puede ser distinta. Más adelante se podrán cambiar mediante teclas
a través del manejador de teclado.

## Conjunto de símbolos configurable

Los símbolos se definen en un array de `char`, `symbols`, acompañado de una
variable `int symbol_count` que indica explícitamente cuántos elementos
utilizables contiene. La selección aleatoria se limita a esos elementos.

**Conjunto inicial:** todos los caracteres ASCII imprimibles excepto el
espacio, es decir, los códigos 33 (`!`) a 126 (`~`): 94 símbolos. El espacio
se excluye porque se confundiría con el borrado del final del rastro. No se
incluyen caracteres de control ni del juego extendido de DOS.

El array se escribirá con un elemento por carácter, agrupados en líneas
para facilitar quitar o añadir símbolos:

```c
char symbols[] = {
    '!', '"', '#', '$', '%', '&', '\'', '(', ')', '*', '+', ',', '-', '.', '/',
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
    /* ... resto hasta '~' ... */
};
int symbol_count = 94;
```

**Cómo modificar los símbolos:** eliminar o añadir elementos en `symbols` y
actualizar `symbol_count` con el número exacto de elementos del array.
`symbol_count` debe ser positivo y coincidir con el contenido: un valor mayor
provocaría accesos fuera del array y uno menor dejaría símbolos sin utilizar.
El array no lleva terminador nulo; si se usara una cadena, su terminador no
contaría como símbolo.

## Resumen de parámetros configurables

Todos se centralizan en `src\config.h` (constantes) y en las definiciones de
las variables de estado, con un comentario que explique su uso.

| Nombre | Tipo | Rango | Inicial | Modificable en ejecución (futuro) |
|--------|------|-------|---------|-----------------------------------|
| `density` | variable `int` | 1-100 | 50 | Sí |
| `tick_hz` | variable `int` | 1-18 | 8 | Sí |
| `head_color` | variable | atributo CGA | `0x0A` | Sí |
| `trail_color` | variable | atributo CGA | `0x02` | Sí |
| `symbols` / `symbol_count` | array `char` / `int` | ASCII 33-126 | 94 símbolos | No |
| `DENSITY_TOLERANCE_PCT` | constante | ≥ 0 | 10 | No |
| `SPEED_MIN_PCT` | constante | 1-100 | 50 | No |
| `TRAIL_MIN` | constante | ≥ 1 | 3 | No |
| `TRAIL_MAX` | constante | ≥ `TRAIL_MIN` | 25 | No |
| `CGA_NO_SNOW` | macro de compilación | 0 / 1 | 0 | No |

## Generador aleatorio

Se usa `rand()` / `srand()` de la biblioteca de Open Watcom; no se requiere
portabilidad.

- Semilla: parte baja del contador de ticks del BIOS al arrancar, para que
  cada ejecución sea distinta.
- Todo el código usa la función propia `int random_range(int min, int max)`
  (ambos incluidos), en lugar de llamar directamente a `rand()`. Así puede
  sustituirse por un generador más ligero si el rendimiento lo requiere.
- Sin contraindicaciones relevantes: `rand()` de Watcom usa aritmética de
  32 bits y el módulo implica una división, ambas lentas en un 8088, pero
  con un máximo de 110 gotas y 18 Hz el coste es asumible. El ligero sesgo
  del módulo es irrelevante para este uso.

## Acceso a vídeo

Por rendimiento en un 8088, se escribe **directamente en la memoria de vídeo**
de CGA en modo texto (segmento `B800h`), sin usar INT 10h para el dibujado.

- Cada celda ocupa 2 bytes: carácter y atributo. Offset de la celda (x, y):
  `(y * 80 + x) * 2`.
- Se accede mediante un puntero `far` a `B800:0000`.
- Solo se escriben las celdas que cambian en cada tick (nueva cabeza, antigua
  cabeza que pasa a rastro y espacio de borrado), no la pantalla completa.
- INT 10h se usa para fijar el modo de vídeo y la posición y forma del cursor;
  el dibujado se realiza directamente en memoria.
- Todo acceso a vídeo pasa por el módulo de vídeo: `video_init()`,
  `video_put(x, y, ch, attr)`, `video_clear()`, `video_shutdown()`. El
  programa de prueba de fase 2 escribe dos celdas con los atributos verde
  intenso y verde normal antes de limpiar y restaurar el cursor.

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
│   └── diseno_tecnico.md
├── src\               solo código fuente; nunca se generan ficheros aquí
│   ├── main.c         bucle principal, inicio, salida y handle_key
│   ├── config.h       constantes y valores iniciales configurables
│   ├── keyboard.c/.h  consulta no bloqueante, vaciado del buffer, Ctrl+Break
│   ├── timer.c/.h     temporizador aislado (contador de ticks del BIOS)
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

- `all` (por defecto): compila los `.c` de `src\` en `target\*.obj` y enlaza
  `target\MATRIX.COM`.
- `run`: compila si hace falta y lanza `MATRIX.COM` en DOSBox-X. Al
  terminar el programa, DOSBox-X se cierra automáticamente.
- `clean`: elimina `target\`.

Variante de depuración: `wmake DEBUG=1` compila sin optimizar y con
información de depuración (`-d2`), manteniendo el resto de opciones.

Opciones previstas para `wcc` (a validar al implementar):

- `-0`: solo instrucciones 8086/8088.
- `-ms`: modelo pequeño C16; el enlazador con `system com` genera el `.COM`.
- `-otexan` (o equivalentes): optimizar para velocidad.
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

Ctrl+C/Ctrl+Break no se probaron de forma independiente. Las pruebas en
emulador tampoco confirman rendimiento ni ausencia de nieve en una tarjeta
CGA real; estos y los casos extremos quedan pendientes.

## Documentación del repositorio

- `README.md`: descripción, requisitos, compilación, ejecución y
  configuración (incluida la modificación de `symbols` / `symbol_count`).
- `AGENTS.md`: guía para agentes de IA (estructura, convenciones, build,
  prueba en DOSBox-X).
- `docs\diseno_tecnico.md`: este documento.

El repositorio git lo inicializa el usuario; los agentes no deben ejecutar
`git init`.

## Restricciones y decisiones técnicas pendientes

- Concretar la versión mínima de MS-DOS (previsiblemente 2.0 o superior).

## Preguntas para la siguiente iteración

No quedan preguntas abiertas que bloqueen la implementación de la versión
inicial. Pendientes para iteraciones futuras:

1. Teclas especiales y sus acciones (colores, densidad, frecuencia).
2. Objetivos de prueba más exigentes (rendimiento, casos extremos).
3. Versión mínima de MS-DOS.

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
  nuevas, con `missing = density * (100 + DENSITY_TOLERANCE_PCT) / 100 - alive`.
- Los símbolos son, inicialmente, los ASCII 33-126, en un array `symbols`
  con su tamaño en `symbol_count`.
- La animación avanza con un temporizador de 1-18 Hz (8 Hz inicial),
  encapsulado en su propio módulo y basado en el contador de ticks del BIOS.
- El bucle principal escucha el teclado continuamente y delega cada tecla en
  `handle_key`; en la versión inicial cualquier tecla termina el programa.
- Ctrl+C y Ctrl+Break no abortan el programa: provocan una salida limpia.
- Al salir, la pantalla se limpia, el cursor vuelve a ser visible, los
  vectores de interrupción se restauran y la tecla pulsada no llega a DOS.
- El dibujado escribe directamente en `B800h`, aislado en el módulo de vídeo
  y preparado (`CGA_NO_SNOW`) para esperar al retrazado.
- Los números aleatorios se obtienen a través de `random_range`, sobre `rand()`.
- Identificadores en inglés; código en módulos dentro de `src\`.
- `wmake` genera en `target\` todos los objetos y `MATRIX.COM` (8088,
  optimizado para velocidad) sin crear ficheros en `src\`; `target\` está
  en `.gitignore`.
- `wmake run` lanza el programa en DOSBox-X con el perfil CGA/8086 y
  DOSBox-X se cierra al terminar.
- Al salir no se muestra ningún mensaje.
- Todos los parámetros de la tabla de resumen están centralizados y
  documentados.
- Comentarios del código en español.
