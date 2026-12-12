# matrix-screensvr

Protector de pantalla estilo *Matrix* para MS-DOS en modo texto: símbolos
CP437 caen por la pantalla como gotas de lluvia verde.

> **Estado:** fase 6 completada. La animación se ha validado en DOSBox-X;
> consulta las limitaciones de las pruebas más abajo.
> Iteración 2: controles de densidad, frecuencia, color, ON/OFF y restablecimiento.
> La especificación está en
> [`docs/diseno_tecnico.md`](docs/diseno_tecnico.md).

## Características previstas

- Modo texto CGA 80x25, fondo negro y siete colores seleccionables
  (verde inicial), con cabeza brillante y rastro normal por gota.
- Gotas con velocidad y longitud de rastro aleatorias.
- Mutación aleatoria del rastro: cada tick se selecciona el 15 % de las
  gotas (entero más cercano, sin repetir) y cada una tiene un 10 % de
  probabilidad de cambiar un carácter de su rastro visible, sin recolorearlo.
- Densidad (número de gotas simultáneas) y frecuencia de animación
  configurables.
- Pensado para un IBM PC con CPU 8088 y CGA: escritura directa en la memoria
  de vídeo y temporización basada en el reloj del BIOS.
- Ejecutable `.COM` pequeño.
- Se ejecuta indefinidamente hasta pulsar una tecla no asignada.

## Requisitos

- Para ejecutar: MS-DOS (o compatible) en un PC con CPU 8088 o superior y
  adaptador CGA o compatible.
- Para compilar: [Open Watcom 1.9](http://www.openwatcom.org/) con `wcc`,
  `wlink` y `wmake` en el `PATH`.
- Para probar: [DOSBox-X](https://dosbox-x.com/) instalado en `C:\DOSBox-X`.

## Compilación

Desde la raíz del repositorio:

```
wmake            # genera target\MATRIX.COM (optimizado para velocidad)
wmake DEBUG=1    # versión de depuración
wmake test       # pruebas de gotas, controles, temporizador y sonido en DOSBox-X
wmake run        # compila y ejecuta en DOSBox-X
wmake clean      # elimina target\
```

Todo lo generado (objetos, mapa de enlazado y ejecutable) se guarda en
`target\`, que está excluido de git. El directorio `src\` solo contiene
código fuente.

`wmake`, `wmake DEBUG=1`, `wmake run`, `wmake test` y `wmake bench`
ejecutan primero `clean` y reconstruyen sus ejecutables desde cero.
Después de enlazar correctamente `MATRIX.COM`, se copia a los directorios
de `COPY_DIRS` en el `makefile` para facilitar su distribución (FTP, emuladores). Se sobrescribe el ejecutable existente; los
directorios que no existen se omiten, sin crearlos. Un error de compilación
o enlace impide la copia; un error de copia hace fallar el comando.
Las pruebas y el benchmark no generan ni copian `MATRIX.COM`.

`wmake test` ejecuta las pruebas exhaustivas de gotas (`PHASE4`) con
`cycles=max` y restaura `cycles=fixed 240` antes de las pruebas de controles
y temporizador y sonido. El perfil de `wmake run` no cambia.

## Uso

```
MATRIX
MATRIX -v
```

`MATRIX -v` imprime en la salida de error la versión y la fecha y hora de
compilación, un texto de ayuda con las teclas disponibles y sus funciones,
y termina sin iniciar la animación.

Usa arriba/abajo para subir/bajar la densidad en pasos de 5, entre 1 y 200
(inicial: 70). Los límites saturan y las gotas existentes terminan su
recorrido normalmente. Se acepta la repetición automática del teclado.
Usa `+` / `-` para subir/bajar la frecuencia en pasos de 1 Hz, entre 1 y
18 Hz (inicial: 15 Hz), sin reiniciar el temporizador. Se reconocen también
en el teclado numérico cuando el BIOS entrega esos caracteres.
Si un ajuste excede un límite de densidad o frecuencia, suena un beep de
1568 Hz durante un tick completo del sistema (~55 ms), sin bloquear la
animación. Empieza en el siguiente tick BIOS. Alcanzar exactamente un
límite no suena; tampoco suenan los demás controles. Al salir se cancela
cualquier beep y se apaga el altavoz.
Usa `c` / `C` para cambiar el color de las nuevas gotas y espacio para
alternar la creación de lluvia; las gotas existentes siguen cayendo.
El color también avanza automáticamente cada 60 segundos, con el mismo
ciclo que `c`, sin recolorear gotas existentes. El intervalo no depende de
la frecuencia de animación y sigue contando con lluvia OFF. Cada pulsación
de `c` / `C` o `r` / `R` reinicia la espera completa de 60 segundos.
Pulsa `r` / `R` para restablecer densidad, frecuencia, color de nuevas gotas
y lluvia ON a sus valores iniciales, sin alterar las gotas que ya existen.
Pulsa cualquier otra tecla para salir. La pantalla se borra al terminar.

### Controles (iteración 2)

Todos los controles de esta tabla están implementados.

| Tecla | Comportamiento |
|-------|-------------------------|
| Arriba / abajo | Subir / bajar densidad de 5 en 5, saturando entre 1 y 200, sin eliminar gotas existentes |
| `+` / `-` | Subir / bajar frecuencia de 1 en 1 Hz, saturando entre 1 y 18 Hz |
| `c` / `C` | Cambiar el color de nuevas gotas: verde, cian, rojo, magenta, amarillo, blanco, azul y vuelta al verde |
| Espacio | Alternar lluvia ON/OFF (ON inicial); OFF impide crear gotas, pero las existentes siguen cayendo |
| `r` / `R` | Restablecer densidad, frecuencia, color de nuevas gotas y lluvia ON a sus valores iniciales; no recolorea gotas existentes |
| Cualquier otra | Salir con limpieza normal, incluidos Esc, Ctrl+C y Ctrl+Break |

Las cabezas usan colores brillantes y el rastro se calcula restando
`0x08` al atributo de su cabeza. Cada gota conserva su color de nacimiento.
Los controles siguen funcionando en OFF y sus ajustes se conservan al
volver a ON.

Requisitos detallados en `docs\diseno_tecnico.md`.

## Validación

Se verificaron los builds optimizado y de depuración, `wmake clean`, las
pruebas lógicas (`PASS`) y `wmake run`: la lluvia se ve, una tecla normal
devuelve el control al intérprete de DOS, la pantalla queda limpia con el
cursor visible y DOSBox-X se cierra. El usuario ha validado después el programa en hardware real (8088 + CGA),\nincluidos Ctrl+C y Ctrl+Break, con salida limpia (pantalla borrada). Con\ncierta densidad y frecuencia la animación se atasca levemente en el 8088.

La fase 1 de la iteración 2 tiene builds limpios optimizado y de depuración
y pruebas lógicas de gotas y despacho de controles con `PASS` en DOSBox-X.
La comprobación interactiva de flechas sigue pendiente.

La fase 2 tiene builds limpios de ambas variantes y las tres suites con
`PASS`, incluidos límites de Hz, conservación de fase, despacho de ambos
teclados y recepción de ticks BIOS. La prueba interactiva de `+` / `-`
sigue pendiente.

Las fases 3-4 tienen builds limpios de ambas variantes y las tres suites
con `PASS`: colores por gota, ciclo completo, ON/OFF, vaciado natural y
ajustes conservados. Su validación interactiva sigue pendiente.

El restablecimiento con `r`/`R` se cubre en `CONTROLS`: se verifican valores
iniciales, conservación de gotas y fase del temporizador y salida pendiente.
La prueba interactiva sigue pendiente.

## Configuración

Los valores iniciales y constantes se ajustan en `src\config.h` y requieren
recompilar. Densidad, frecuencia, color y lluvia pueden cambiarse en ejecución:

| Parámetro | Valor inicial | Descripción |
|-----------|---------------|-------------|
| `DENSITY` | 70 | Número objetivo de gotas simultáneas (1-200) |
| `DENSITY_MIN` / `DENSITY_MAX` | 1 / 200 | Límites de densidad |
| `DENSITY_STEP` | 5 | Paso de ajuste con arriba/abajo |
| `TICK_HZ` | 15 | Frecuencia de animación en Hz (1-18) |
| `TICK_HZ_MIN` / `TICK_HZ_MAX` | 1 / 18 | Límites de frecuencia en Hz |
| `TICK_HZ_STEP` | 1 | Paso en Hz con `+` / `-` |
| `LIMIT_BEEP_HZ` | 1568 | Frecuencia del aviso de saturación; dura un tick BIOS completo |
| `HEAD_COLOR` | `0x0A` | Atributo de la cabeza (verde intenso) |
| `COLOR_CYCLE_SECONDS` | 60 | Intervalo de cambio automático de color, en segundos aproximados del reloj BIOS |
| `TRAIL_COLOR` | `0x02` | Rastro inicial derivado de `HEAD_COLOR`; no configurable por separado |
| `COLOR_BRIGHT_OFFSET` | `0x08` | Diferencia constante entre atributo de cabeza y rastro |
| `DENSITY_TOLERANCE_PCT` | 10 | Exceso permitido sobre la densidad (%) |
| `SPAWN_MAX_PCT` | 10 | Máximo de altas por tick (% de la densidad, mínimo 1) |
| `SPAWN_ROWS` | 18 | Filas superiores desde las que pueden nacer gotas |
| `SPEED_MIN_PCT` | 5 | Velocidad mínima de una gota (% de la máxima) |
| `TRAIL_MIN` / `TRAIL_MAX` | 3 / 20 | Longitud del rastro (filas, sin la cabeza) |
| `TRAIL_MUTATION_DROPS_PCT` | 20 | Gotas seleccionadas por tick (%, 0-100) |
| `TRAIL_MUTATION_CHANCE_PCT` | 20 | Probabilidad de mutación por gota seleccionada (%, 0-100); también con lluvia OFF |
| `SHOOTING_STAR_ONE_IN` | 500 | Frecuencia de aparición: una estrella fugaz de cada 500 gotas |
| `SHOOTING_STAR_COLOR` | `0x0F` | Color blanco brillante de la cabeza de la estrella fugaz |
| `CGA_NO_SNOW` | 0 | 1 = esperar al retrazado para evitar "nieve" en CGA real |

### Cambiar los símbolos

Los caracteres que caen están en el array `static const unsigned char
symbols[]` de `src\drops.c`: 55 glifos seleccionados de CP437, expresados
como valores decimales. `symbol_count` se calcula automáticamente mediante
`sizeof(symbols) / sizeof(symbols[0])`.

Para cambiarlos, elimina o añade códigos decimales en `symbols`, manteniendo
al menos un elemento. Se excluyen ASCII 32-126, espacios en blanco,
marcos/cajas (179-218) y bloques sólidos/tramados (176-178, 219-223).
Los códigos de control seleccionados se muestran como glifos porque se
escriben directamente en memoria de vídeo, no mediante la consola DOS.

## Estructura

```
src\      código fuente (C, Open Watcom)
docs\     documentación de diseño
target\   salida del build (generado)
```
