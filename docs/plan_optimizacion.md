# Plan de optimización de rendimiento

## Objetivo

Reducir los retrasos entre refrescos en un 8088 real con CGA, manteniendo el
modo texto 80x25, la compatibilidad 8088, la salida limpia y, siempre que sea
posible, el comportamiento visual y estadístico actual. Las mejoras se
priorizan por el trabajo que eliminan en el peor caso, no por una medición
que todavía no se ha realizado.

El coste crece con la población de gotas y la frecuencia. El límite actual es
220 gotas y 18 Hz. En cada tick se recorren todas las gotas; cada gota que
avanza genera un símbolo y prepara entre dos y tres escrituras de vídeo.
La mutación añade selección aleatoria y escrituras. Por tanto, las medidas
que reducen trabajo por gota o por avance tienen prioridad sobre
microoptimizaciones del bucle.

## Prioridad de las medidas

### 1. Reducir el coste del generador aleatorio

**Impacto teórico: muy alto. Riesgo de cambio visual: medio.**

**Estado: implementado.** Xorshift de 16 bits (7, 9, 8) y mapeo
`(estado * rango) >> 16` con una sola `MUL` (`#pragma aux mul_high`).
Builds y `wmake test` con `PASS`; ejecución en DOSBox-X correcta. Pendiente
de validación en el 8088 real. Detalle en «Generador aleatorio» de
`docs\diseno_tecnico.md`.

`random_range()` usa `rand()` y `% range`. En Open Watcom, el generador y la
división pueden implicar aritmética costosa para el 8088. La función se usa
varias veces al crear una gota, al avanzar cada cabeza y al seleccionar y
mutar rastros. En densidad máxima, estos usos se repiten muchas veces por
tick.

- Sustituir internamente `rand()` por un generador pseudoaleatorio compacto
  de 16 bits, compatible con C89 y 8088, manteniendo la interfaz
  `random_range(min, max)`.
- Reducir o evitar la división por módulo mediante un mapeo de rango que
  use operaciones de 16 bits. Documentar y comprobar el sesgo resultante;
  no asumir que el mapeo es uniforme sin demostrarlo.
- Conservar la semilla basada en el reloj del BIOS y validar que los
  extremos inclusivos y los rangos invertidos sigan funcionando.

La secuencia concreta de símbolos cambiará al cambiar el generador. Se debe
conservar la distribución práctica y no modificar las reglas de creación,
velocidad o mutación.

### 2. Evitar desplazar el rastro completo al avanzar una gota

**Impacto teórico: muy alto. Riesgo de cambio visual: bajo.**

**Estado: implementado.** Cada gota guarda el rastro en un buffer circular:
avanzar actualiza su índice y escribe el símbolo nuevo, sin desplazar los
demás bytes. Lectura, mutación y pruebas usan el orden lógico del rastro.
Builds y `wmake test` con `PASS`; pendiente de validación en el 8088 real.
Detalle en «Concepto de gota» de `docs\diseno_tecnico.md`.

Antes, `advance_drop()` copiaba cada símbolo del rastro una posición en cada
avance, hasta `TRAIL_MAX - 1` asignaciones. En el anillo, ese trabajo es
constante por avance, independiente de la longitud del rastro.

- Representar el rastro como un buffer circular por gota, con un índice de
  cabeza/posición de inserción.
- Al avanzar, insertar el símbolo anterior de la cabeza en una posición y
  actualizar el índice, sin mover los demás bytes.
- Ajustar la lectura y mutación del rastro para traducir índices lógicos a
  índices físicos del buffer.
- Mantener exactamente el orden visual de las celdas, el crecimiento inicial
  del rastro y la selección de la celda visible que se muta.

La lógica de solapamiento y la cola ordenada de escrituras no deben cambiar.
Validar especialmente longitudes mínima y máxima, el llenado del rastro, el
borrado de su extremo y las mutaciones en los bordes de pantalla.

### 3. Reducir el trabajo de selección de gotas a mutar

**Impacto teórico: alto. Riesgo de cambio estadístico: bajo.**

**Estado: implementado.** Fisher–Yates parcial simulado con un mapa disperso
de los intercambios realizados: solo se almacenan valores para los índices
consultados y un bitmap de presencia de 28 bytes se inicializa por tick, en
lugar de copiar 220 índices. Para la misma secuencia aleatoria, conserva el
mismo orden de selección que la versión anterior y sigue siendo uniforme sin
reemplazo. `PHASE4` comprueba todos los pares ordenados para una población de
10 gotas, además de los casos de población 0-220. Builds y `wmake test` con
`PASS`; pendiente de validación en el 8088 real.

### 4. Optimizar el acceso de vídeo, sin activar esperas de retrazado

**Impacto teórico: medio. Riesgo de cambio visual: bajo/medio.**

`video_put()` valida coordenadas, calcula el offset con multiplicaciones y
escribe carácter y atributo mediante dos accesos `far`. El código ya evita
redibujar la pantalla completa y accede directamente a `B800h`.

- Medir el tiempo de las escrituras antes de cambiar su implementación.
- Considerar una tabla constante de offsets de fila y una escritura de
  carácter/atributo empaquetada si Open Watcom y el modelo de memoria permiten
  generarla eficientemente para el 8088.
- Mantener la validación de coordenadas en la interfaz pública o demostrar
  que todos los llamadores garantizan límites antes de retirarla.
- Mantener `CGA_NO_SNOW` desactivado por defecto. Activarlo espera al
  retrazado por cada celda y puede añadir decenas de milisegundos cuando hay
  cientos de escrituras.

No usar una copia de pantalla completa como sustituto: aumentaría el tráfico
de memoria frente a la actualización dispersa actual.

**Estado: implementado.** Se descartó la tabla bidimensional columna×fila
(4000 bytes y reaparece una multiplicación para indexarla) en favor de una
tabla de 25 inicios de fila (50 bytes), con `VIDEO_COLUMNS`/`VIDEO_ROWS` en
`config.h`. Carácter y atributo se escriben empaquetados en una palabra de 16
bits con segmento inmediato `B800h` (un `__based` con constante no lo admite
Open Watcom 1.9; cargar el puntero `far` desde memoria costaba más). Medido
con `wmake bench` (`tests\vidbench.c`, 20000 escrituras con
`cycles=fixed 240`, mismo checksum de VRAM `55F5`):

| Versión | Ticks BIOS | `video_put` |
|---|---|---|
| Original (dos escrituras de byte) | 69 | 61 bytes |
| Tabla de filas + palabra, puntero en memoria | 64 | 53 bytes |
| Tabla de filas + palabra, segmento inmediato | 57 | 43 bytes |

Mejora de ~17 % en el banco (incluye el coste del bucle de llamada). `wmake
test` con `PASS`; pendiente de validación en el 8088 real.

### 5. Reducir la carga de trabajo por tick mediante configuración

**Impacto teórico: alto y predecible. Cambio de comportamiento: alto.**

La cantidad de actualizaciones y escrituras crece aproximadamente de forma
lineal con las gotas activas; la frecuencia aumenta el número de ticks por
segundo. Si las optimizaciones internas no bastan en un 8088 concreto:

- Medir combinaciones de densidad y frecuencia y definir un perfil recomendado
  para hardware lento.
- Si se decide introducir un límite automático, hacerlo como decisión de
  producto: documentar el límite, cómo afecta a los controles y si se aplica
  al valor pedido o a la población efectiva.
- No cambiar silenciosamente los valores actuales ni descartar gotas para
  ocultar un frame lento.

Reducir la mutación o la longitud del rastro también ahorra trabajo, pero
altera el aspecto. Considerarlo solo como una opción configurable y tras
medir su contribución.

### 6. Revisar la espera activa y la consulta del reloj BIOS

**Impacto teórico: bajo en el refresco; mejora el uso de CPU.**

El bucle principal sondea continuamente el reloj con INT 1Ah y consulta el
teclado. El coste puede consumir ciclos mientras espera, aunque no sustituye
el trabajo de actualización que determina el tiempo de cada frame.

- Medir llamadas al BIOS y latencia de respuesta del teclado.
- Evaluar una espera cooperativa o un sondeo menos frecuente solo si mantiene
  la respuesta del teclado y la temporización aceptables.
- No reprogramar el PIT como optimización inicial: modifica el alcance del
  temporizador y exige restaurar correctamente el estado DOS/BIOS.

## Plan de ejecución

1. **Establecer una referencia:** build optimizado, medir el tiempo de
   actualización/dibujado a densidades 70 y 200 y frecuencias 15 y 18 Hz.
   Registrar retrasos, carga de escrituras y configuración. Usar DOSBox-X
   con el perfil 8086/CGA y confirmar las conclusiones en el 8088 real.
2. **Implementar y medir por separado** la optimización del generador
   aleatorio y el buffer circular. Mantener la misma configuración y
   comparar cada cambio con la referencia.
3. **Medir la selección dispersa de mutaciones** frente a la referencia,
   separada del generador aleatorio, y confirmar el coste en hardware real.
4. **Optimizar vídeo** después de confirmar que las escrituras son un coste
   significativo. No sacrificar la actualización dispersa ni habilitar la
   espera `CGA_NO_SNOW` por defecto.
5. **Decidir sobre perfiles/límites** según los resultados en hardware real,
   documentando cualquier cambio visible o de controles.

## Verificación y criterios de aceptación

- Builds normal y `DEBUG=1` limpios con Open Watcom 1.9 y código C89/8088.
- Ejecutar `wmake test`; las pruebas lógicas y de temporizador deben seguir
  dando `PASS`.
- Añadir o ampliar pruebas para `random_range()` (límites y rangos
  invertidos), orden del rastro circular, mutaciones, cola de escrituras y
  límites de pantalla.
- Comparar las mismas cargas antes/después, incluyendo densidad máxima y
  frecuencia máxima. Registrar el tiempo de un tick o el máximo retraso
  observado; no aceptar una mejora basada únicamente en una carga ligera.
- Probar en DOSBox-X y en hardware 8088/CGA: animación fluida, comportamiento
  de controles, ausencia de escrituras fuera de pantalla y salida limpia con
  pantalla borrada y cursor visible.
- No considerar una mejora válida si altera el orden de solapamiento, la
  duración/forma de las gotas o la temporización sin documentar y probar el
  cambio.

Las estimaciones de coste de este plan son cualitativas. La implementación
actual no dispone de mediciones por función; los resultados de la referencia
deben determinar si se reordena alguna prioridad.
