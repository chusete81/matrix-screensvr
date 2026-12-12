# Plan de implementación: controles interactivos

## Alcance y estado

Fases 1-4 y el restablecimiento `r` / `R` implementados. La validación
interactiva completa sigue pendiente; los resultados lógicos se recogen por
fase. La especificación normativa está en `docs\diseno_tecnico.md`, sección
«Controles interactivos».

Se mantendrán C89, compatibilidad 8088/CGA, nombres de código en inglés,
comentarios en español, nombres 8.3 y todos los artefactos en `target\`.
No se introducen PIT reprogramado, interfaces en pantalla ni dependencias.

## Decisiones confirmadas

| Funcionalidad | Decisión |
|---------------|----------|
| Densidad | Inicial 70; rango 1-200; sumar/restar 5 y saturar; las gotas existentes terminan normalmente |
| Frecuencia | Inicial 12 Hz; rango 1-18; sumar/restar 1 y saturar, conservando la fase del temporizador |
| Color | `c` y `C`; verde, cian, rojo, magenta, amarillo, blanco, azul y vuelta al verde; solo nuevas gotas |
| Rastro | Atributo de cabeza menos `0x08`; sin gris oscuro/negro en el ciclo |
| Espacio | ON inicial; OFF solo impide nacimientos; los demás controles siguen activos |
| Restablecimiento | `r` / `R`; restaura densidad, frecuencia, selector de color y lluvia ON; las gotas existentes conservan el color |
| Salida | Cualquier tecla no asignada, incluidos Esc, Ctrl+C y Ctrl+Break, con limpieza normal |

Cada evento del BIOS cuenta como una pulsación, incluida la repetición
automática. Los valores modificados se conservan al alternar ON/OFF.
No quedan decisiones funcionales bloqueantes.

## 1. Implementar arriba/abajo: densidad

**Estado:** completada. Builds limpios optimizado y de depuración y ambas
pruebas (`PHASE4` y `CONTROLS`) con `PASS` en DOSBox-X. Pendiente la
comprobación interactiva de flechas; no se atribuye a estas pruebas la
validación de teclas físicas ni de Ctrl+C/Ctrl+Break.

**Análisis inicial:** `src\drops.c` ya conservaba `density` y calculaba
cuántas gotas faltaban. No hacía falta redimensionar ni eliminar gotas.
El máximo de la tabla usaba el literal 100 y `handle_key()` salía siempre.

**Cambios:**

1. Añadir `DENSITY_MIN`, `DENSITY_MAX` y `DENSITY_STEP` en `src\config.h`
   (1, 100 y 5), conservando `DENSITY` como valor inicial. Expresar
   `MAX_DROPS` con `DENSITY_MAX` y la tolerancia existente.
2. Exponer `drops_adjust_density(int delta)` en `drops.h` / `drops.c`:
   sumar el delta y saturar al rango. Mantener el estado privado y
   restablecerlo a `DENSITY` en `drops_init()`.
3. En `src\main.c`, reconocer `4800h` y `5000h` y aplicar respectivamente
   `DENSITY_STEP` y su negativo. Devolver cero para esos controles,
   incluso en los extremos; devolver uno para cualquier tecla no asignada.
   No interpretar los ASCII `8` / `2` como flechas.
4. No tocar el avance, la eliminación natural ni la cola de dibujado.

**Aceptación:** 70 -> 75 / 65; 5 -> 1 -> 6; 196 -> 200; límites estables
ante repeticiones. Con población por encima del nuevo objetivo no se
eliminan gotas ni se crean más hasta que haya hueco. Mantener la capacidad
de 220 con la configuración actual.

**Implementación:** la saturación compara el delta con la distancia a los
límites antes de sumar, evitando desbordamiento de `int` de 16 bits.
`tests\controls.c` incluye el manejador y el módulo real de gotas y enlaza
los módulos de plataforma, sin ejecutar el bucle interactivo.

## 2. Implementar `+` / `-`: frecuencia

**Estado:** completada. Builds limpios optimizado y de depuración y pruebas
`PHASE4`, `CONTROLS` y `TIMERTST` con `PASS` en DOSBox-X. Se comprueban
el despacho de ambos teclados, límites, fase conservada, las 18 frecuencias
con ticks simulados y recepción de ticks del BIOS real del emulador.
La prueba interactiva de `+` / `-` sigue pendiente.

**Dependencia de trabajo:** reutilizar el despacho de controles del paso 1;
el comportamiento temporal se puede desarrollar independientemente.

**Análisis inicial:** `timer_set_hz()` ya saturaba a 1-18 y conservaba acumulador y
referencia BIOS. La frecuencia efectiva es privada en `timer.c`; no
conviene duplicarla en `main.c` ni reiniciar con `timer_start()`.

**Cambios:**

1. Añadir `TICK_HZ_MIN`, `TICK_HZ_MAX` y `TICK_HZ_STEP` en `config.h`
   (1, 18 y 1). Usar esos límites en `timer_set_hz()`.
2. Exponer `timer_adjust_hz(int delta)` en `timer.h` / `timer.c`, que sature
   el delta antes de sumarlo y delegue en `timer_set_hz()`, evitando
   desbordamiento incluso con `INT_MIN` / `INT_MAX`. Conservar una sola
   fuente de verdad para la frecuencia.
3. Despachar los ASCII `+` / `-` en `handle_key()` con el paso configurado,
   sin depender del código de exploración y sin aceptar `=` / `_`.
4. No modificar el algoritmo de acumulación, el reloj BIOS ni las
   velocidades porcentuales de las gotas.

**Aceptación:** 8 -> 9 / 7; 1 y 18 saturan tras pulsaciones repetidas;
teclado principal y numérico equivalentes cuando entregan el mismo ASCII.
Verificar que ajustar Hz no altera `accumulator`, `previous_ticks` ni
`timer_running`; la frecuencia nueva se usa desde el siguiente tick BIOS.

## 3. Implementar `c` / `C`: color de nuevas gotas

**Estado:** implementada. El selector, el color por gota y el rastro
derivado no modifican las escrituras ya encoladas. Las pruebas incluyen
los siete pares de atributos, convivencia de gotas de distintos colores
y conservación del color al compactar la tabla.
Builds limpios optimizado/depuración y las tres suites con `PASS` en
DOSBox-X. `.COM`: 4186 bytes optimizado y 5132 en depuración; `DGROUP`
optimizado: `0x29A2` bytes. Prueba interactiva pendiente.

**Dependencia de trabajo:** integrar en el despacho del paso 1; independiente
del ajuste de frecuencia.

**Análisis inicial:** `create_drop()` y `advance_drop()` usaban `HEAD_COLOR` /
`TRAIL_COLOR` globales. Cambiar solo esas referencias por un selector
global recolorearía las gotas antiguas al avanzar y violaría el requisito.
La cola ya guarda el atributo de cada escritura, por lo que debe conservarse.

**Cambios:**

1. Añadir `COLOR_BRIGHT_OFFSET` (`0x08`) en `config.h`. Mantener
   `HEAD_COLOR` como color inicial verde (`0x0A`); sustituir la definición
   independiente de `TRAIL_COLOR` por una expresión derivada para los usos
   que aún necesiten el color inicial.
2. Mantener en `drops.c` el selector de cabeza para nuevas gotas, con
   reinicio en `drops_init()`. Exponer `drops_cycle_color()`.
3. Avanzar por `0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x09` y vuelta a
   `0x0A`, sin pasar por `0x08`. Puede hacerse incrementando y volviendo a
   `0x09` después de `0x0F`, sin una tabla adicional.
4. Añadir `unsigned char head_color` a `struct drop` y capturarlo en
   `create_drop()`. Usarlo para cada nueva cabeza de esa gota y calcular
   su rastro restando `COLOR_BRIGHT_OFFSET`; no almacenar otro color
   independiente. La copia de estructura en `remove_drop()` lo conservará.
5. Despachar los ASCII `c` y `C` a la misma acción. No cambiar símbolos,
   escrituras pendientes, gotas anteriores ni el orden de solapamiento.

**Aceptación:** primera pulsación selecciona cian; siete cambios vuelven al
verde; comprobar los siete pares de atributos. Crear gotas antes y después
del cambio y verificar sus cabezas y rastros en pasos posteriores. Repetir
con una gota aún no dibujada y con eliminación por intercambio de estructuras.
El único aumento por gota previsto es el campo de color, más el posible
relleno de alineación; revisar mapa y tamaño del `.COM`.

## 4. Implementar espacio: lluvia ON/OFF

**Estado:** implementada. OFF omite solo la reposición, conservando el
avance, la eliminación natural y el dibujado pendiente. Las pruebas
incluyen el vaciado de población/pantalla, controles activos en OFF,
reactivación con ajustes conservados y reinicio del estado.
Builds limpios optimizado/depuración y las tres suites con `PASS` en
DOSBox-X. Prueba interactiva y Ctrl+C/Ctrl+Break por separado pendientes;
no se da por cerrada la validación completa del plan.

**Dependencia de trabajo:** integrar en el despacho del paso 1 y comprobar
su interacción con las tres funcionalidades anteriores.

**Análisis:** `drops_update()` tiene claramente separadas la actualización
de gotas y su reposición. El bloqueo debe situarse entre ambas, no en el
bucle principal ni en `drops_draw()`.

**Cambios:**

1. Añadir estado privado `int rain_enabled` en `drops.c`, inicializado a 1
   en `drops_init()`, y exponer `drops_toggle_rain()` en `drops.h`.
2. Tras avanzar y retirar las gotas existentes, omitir exclusivamente la
   creación si el estado es OFF. No usar densidad cero como sustituto:
   la densidad válida sigue siendo 1-200 y se debe conservar.
3. Despachar ASCII espacio a la alternancia. No reiniciar gotas, cola,
   frecuencia, selector de color ni generador aleatorio.
4. Mantener activos todos los controles y la salida con teclas no
   asignadas, también cuando no quede ninguna gota.

**Aceptación:** ON inicial; dos espacios devuelven a ON; en OFF no hay
nacimientos, pero las gotas siguen moviéndose y desaparecen. Las escrituras
ya encoladas se dibujan sin descartarlas. Cambiar densidad, Hz y color en
OFF y verificar sus efectos al volver a ON; reponer mediante el algoritmo
normal, no llenando la tabla obligatoriamente.

## 5. Implementar `r` / `R`: restablecer ajustes

**Estado:** implementado. `CONTROLS` verifica ambos casos ASCII, el retorno
sin salida, los cuatro valores iniciales, la conservación de gotas y
escrituras pendientes, y la fase del temporizador. También verifica que el
restablecimiento no reactive lluvia ni cancele la salida iniciada por `q`.
La prueba interactiva sigue pendiente.

`handle_key()` delega el restablecimiento de densidad, color y lluvia en
`drops_reset_settings()` y establece `TICK_HZ` mediante `timer_set_hz()`.
Así se mantienen encapsulados los ajustes de gotas y no se reinicia el
acumulador ni la referencia al último tick BIOS. Una salida ya solicitada
tiene prioridad y mantiene la lluvia desactivada.

**Aceptación:** `r` y `R` restauran la densidad, frecuencia, color y estado
de lluvia configurados sin provocar salida, borrar o recolorear gotas ni
reiniciar la fase del temporizador. Tras `q`, el restablecimiento no debe
crear gotas ni impedir que termine la salida gradual.

## Validación incremental e integración

En cada paso se añadirán primero sus casos lógicos y después se comprobará
su integración. Se reutilizarán Open Watcom, DOSBox-X y el patrón de
`tests\phase4.c` (inclusión del módulo y vídeo sustituido en memoria).

1. Ampliar las pruebas de gotas para densidad, colores y ON/OFF. Las pruebas
   actuales que escriben `density = 0` para evitar nacimientos pasarán a
   usar lluvia OFF cuando esté disponible. Inicializar explícitamente el
   color de las gotas construidas a mano y probar los reinicios de estado.
2. Añadir pruebas del despacho de `handle_key()` en un fichero 8.3, por
   ejemplo `tests\controls.c`, incluyendo `main.c` con su punto de entrada
   renombrado para la prueba y sustituyendo las dependencias necesarias.
   Comprobar acciones, argumentos y retorno para controles, extremos,
   `r`/`R`, ASCII no asignados, otras flechas, Esc, `0000h` y `2E03h`.
3. Añadir pruebas del módulo real del temporizador, por ejemplo
   `tests\timertst.c`, siguiendo la inclusión de módulo para observar su
   estado privado sin añadir getters de producción solo para pruebas.
   Comprobar saturación y conservación de fase, además de la integración
   con ticks BIOS en el emulador.
4. Ampliar `makefile` para construir y ejecutar las pruebas desde
   `target\`, exigir `PASS` y propagar fallos. Actualizar dependencias de
   cabeceras, incluidas las nuevas de `timer.c` y las usadas por `main.c`.
   Ejecutar los casos dirigidos tras cada funcionalidad y el conjunto
   integrado al terminar.
5. Realizar builds limpios optimizado y `DEBUG=1`; comprobar mapa, tamaño
   del `.COM` y ausencia de artefactos en `src\`. No tomar un build
   incremental con objetos de otra variante como validación.
6. En DOSBox-X CGA/8086, comprobar cada tecla y límites, repetición
   automática, población decreciente, convivencia de colores, vaciado
   natural en OFF y recuperación con ajustes cambiados. Incluir pulsaciones
   entre ticks a 1 Hz y salida tanto en ON como en OFF.
7. Probar Ctrl+C y Ctrl+Break por separado, además de una tecla normal y
   Esc: salida limpia, cursor visible y vectores restaurados. Documentar
   los resultados reales; no dar por validado hardware CGA físico.

## Cierre documental

Al implementar cada paso, actualizar su estado en `docs\diseno_tecnico.md`
y las instrucciones de `README.md`, sin anunciar controles todavía
inexistentes. Al finalizar, actualizar `AGENTS.md` con el estado y las
validaciones realmente realizadas. No modificar el historial de pruebas
de fase 6 para atribuirle verificaciones nuevas.

La implementación estará completa cuando se cumplan los criterios de la
iteración 2 del diseño y las validaciones anteriores dejen resultados
persistentes en la documentación correspondiente.
