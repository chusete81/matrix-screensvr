# Plan de implementación

Plan por fases para implementar la versión inicial de `matrix-screensvr`.
La especificación funcional vigente está en
[`diseno_tecnico.md`](diseno_tecnico.md); si este plan y la especificación
discrepan, prevalece la especificación. Este documento describe el orden de
trabajo, no añade requisitos.

## Fase 1: Preparar estructura y compilación

- Crear los módulos fuente bajo `src\`, siguiendo los nombres 8.3 y las
  convenciones del diseño.
- Crear el `makefile` de `wmake` con compilación para 8088, modelo tiny y
  optimización de velocidad.
- Enviar objetos, mapa y `MATRIX.COM` a `target\`; asegurar que `target\`
  está excluido en `.gitignore` y que ningún artefacto se escribe en `src\`.
- Añadir objetivos `all`, `clean`, `run` y la opción `DEBUG=1`.
- Configurar DOSBox-X con `machine=cga`, `cputype=8086`, `cycles=fixed 240`.
  `run` montará el directorio apropiado y cerrará DOSBox-X al terminar el
  programa.

**Salida / comprobación:** `wmake` produce un `.COM` mínimo enlazable;
`wmake clean` elimina los artefactos generados; `wmake run` inicia DOSBox-X.

**Cierre de fase 1:** completada. Open Watcom C16 1.9 no admite `-mt`; se
usa `-ms` para el modelo pequeño y `wlink system com` para generar el
ejecutable `.COM`. El mapa y los objetos se mantienen en `target\`, y
`all`, `clean`, `run` y `DEBUG=1` están operativos. Se verificó la
compilación optimizada y de depuración, la limpieza y el lanzamiento mediante
DOSBox-X con el perfil CGA/8086.

**Evaluación de fases posteriores:** no cambia el alcance ni el orden de las
fases 2-6. La diferencia `-mt`/`-ms` es únicamente de toolchain; el formato
final sigue siendo `.COM` de modelo tiny mediante el enlazador. Los módulos
stub creados en esta fase mantienen previstos los puntos de integración
documentados, por lo que no requiere cambios de diseño.

## Fase 2: Vídeo y ciclo de vida

- Implementar el módulo de vídeo: modo BIOS 03h, cursor oculto, limpieza y
  escritura directa de carácter/atributo en `B800h`.
- Centralizar las escrituras de pantalla en las funciones del módulo de
  vídeo. Mantener el punto de extensión `CGA_NO_SNOW`, desactivado por
  defecto, para poder añadir la espera al retrazado posteriormente.
- Implementar inicialización y salida ordenadas: limpiar al salir y dejar
  el cursor visible, sin mensaje final.

**Salida / comprobación:** programa de prueba que limpia y escribe celdas
con los dos atributos verdes en las coordenadas previstas, y restaura la
visibilidad del cursor al salir.

**Cierre de fase 2:** completada. `video.c/.h` encapsula el modo BIOS 03h,
el cursor, la limpieza y las escrituras en `B800h`; `CGA_NO_SNOW` activa
opcionalmente la espera al retrazado horizontal y sigue desactivado por
defecto. La prueba mínima escribe dos celdas con los atributos verde intenso
y verde normal, luego limpia y restaura el cursor. Se verificaron builds
normal y de depuración y el lanzamiento en DOSBox-X.

**Evaluación de fases posteriores:** no cambia el orden ni el alcance de las
fases restantes. La fase 3 añadirá teclado e interrupciones sin cambiar las
funciones de vídeo; la fase 5 sustituirá la prueba mínima por el bucle de
animación.

## Fase 3: Teclado, interrupciones y temporizador

- Implementar consulta no bloqueante y lectura de teclas BIOS; vaciar el
  buffer al inicio.
- Implementar `handle_key`: cualquier tecla solicita salida en esta versión.
- Instalar manejadores temporales de INT 1Bh e INT 23h para que Ctrl+Break
  y Ctrl+C no aborten la limpieza; guardar y restaurar los vectores.
- Encapsular el temporizador en `timer.c/.h`. La primera implementación
  sondea los ticks del BIOS, usa frecuencia inicial de 12 Hz en rango 1–18
  y acepta intervalos irregulares. No reprograma el PIT.

**Salida / comprobación:** bucle que responde a teclado entre ticks,
descarta teclas previas al arranque y permite una salida limpia por tecla,
Ctrl+C o Ctrl+Break.

**Cierre de fase 3:** completada. El teclado usa INT 16h en modo no
bloqueante, consume la palabra AX completa y vacía las teclas previas al
inicio. Se guardan e instalan handlers para INT 1Bh e INT 23h, y se restauran
en la salida normal. El temporizador sondea el reloj BIOS con INT 1Ah y un
acumulador para 1–18 Hz, sin reprogramar el PIT. La prueba actual ejecuta el
ciclo de sondeo hasta una tecla y después limpia/restaura el vídeo. Se
verificaron los builds de depuración y optimizado. El handler no-op vive en
un stub `iret` 8086 (`kbdstub.asm`): así se evita una relocación de segmento
que el formato `.COM` no puede aplicar. En DOSBox-X se verificó que el
programa espera una tecla, sale al pulsar una tecla normal y retorna al
prompt con la pantalla limpia y el cursor visible. Ctrl+C y Ctrl+Break están
implementados, pero no se probaron de forma independiente.

**Evaluación de fases posteriores:** la fase 4 puede empezar sin cambios.
La fase 5 debe reemplazar el sondeo de prueba por el bucle de dibujo/actualización
y conservar el orden de apagado `timer_stop()`, `keyboard_exit()` y
`video_shutdown()`.

## Fase 4: Aleatoriedad y estado de gotas

- Implementar `rng.c/.h` sobre `rand()`/`srand()` de Watcom, sembrado desde
  el contador BIOS y con una función inclusiva `random_range(min, max)`.
- Declarar en `config.h` los valores iniciales y constantes documentados:
  densidad 50, tolerancia 10 %, velocidad mínima 50 %, longitud de rastro
  3–25 y colores `0x0A`/`0x02`.
- Implementar el array `symbols` con los ASCII imprimibles 33–126 y
  `symbol_count` igual a 94.
- Implementar las gotas en una tabla estática con capacidad para 110:
  posición inicial aleatoria en toda la pantalla, longitud y velocidad
  aleatorias, y acumulador inicial aleatorio entre 0 y 99.
- En cada actualización, avanzar las gotas según su velocidad, conservar
  cabeza y rastro según las reglas de diseño, retirar gotas que ya no tengan
  celdas visibles y crear entre 1 y `missing` gotas cuando falten respecto
  al máximo de densidad.
- Permitir solapamientos: cada escritura, incluido el espacio de borrado,
  sobrescribe lo que hubiera en la celda.

**Salida / comprobación:** pruebas de lógica para límites aleatorios,
velocidades, crecimiento y desaparición del rastro, capacidad de la tabla y
regla de reposición de gotas.

**Cierre de fase 4:** completada. `rng.c` siembra `rand()` con los ticks del
BIOS y ofrece rangos inclusivos; `drops.c` mantiene hasta 110 gotas con
velocidad/acumulador, símbolos de rastro, reposición de población y una cola
de escrituras diferidas para conservar el orden de solapamiento entre el
dibujo y la actualización. `wmake test` ejecuta en DOSBox-X comprobaciones de
rangos aleatorios, los 94 símbolos, límites/crecimiento, capacidad, formación
y borrado del rastro y desaparición de gotas. El test escribe `PASS` y el
objetivo comprueba ese resultado.

**Evaluación de fases posteriores:** fase 5 conectará `rng_seed()` y
`drops_init()` al inicio. En cada tick debe llamar primero a `drops_draw()` y
después a `drops_update()`; las escrituras generadas por la actualización
aparecen en el siguiente frame, respetando los solapamientos y el desfase de
creación definidos.

## Fase 5: Integración de la animación

- Conectar `main.c` con temporizador, teclado, gotas y vídeo.
- En cada tick, dibujar el estado actual y después calcular el siguiente
  estado. Las gotas creadas durante el cálculo aparecen en el siguiente
  redibujado.
- Mantener la consulta del teclado activa durante la espera entre ticks.
- Asegurar la secuencia de limpieza ante todas las salidas normales.

**Salida / comprobación:** `MATRIX.COM` completo que muestra lluvia verde,
continúa hasta una tecla y sale limpiando la pantalla y mostrando el cursor.

**Cierre de fase 5:** completada. `main.c` inicializa el generador aleatorio
y el estado de gotas, usa el temporizador para dibujar y actualizar cada tick,
y conserva el sondeo no bloqueante del teclado.

## Fase 6: Validación en DOSBox-X y documentación

- Ejecutar `wmake`, `wmake DEBUG=1`, `wmake clean` y `wmake run`.
- Probar en DOSBox-X con el perfil CGA/8086 establecido; verificar animación,
  teclas de salida, limpieza, cursor y que DOSBox-X se cierre al terminar.
- Corregir errores encontrados sin ampliar el alcance funcional.
- Actualizar `README.md`, `AGENTS.md` y `docs\diseno_tecnico.md` para que
  describan la implementación real, los comandos y las limitaciones conocidas.

**Criterio de finalización:** el objetivo inicial de que el programa funcione
en DOSBox-X queda satisfecho; metas de rendimiento y pruebas adicionales se
definirán en otra iteración.

**Cierre de fase 6:** completada. Los builds optimizado y de depuración, la
limpieza y `wmake test` (resultado `PASS`) se verificaron. `wmake run`
mostró la lluvia y confirmó salida con tecla normal, retorno al intérprete de
DOS y cierre de DOSBox-X. La captura del prompt fue demasiado breve para
confirmarlo inicialmente; una segunda ejecución con DOSBox-X abierto confirmó
pantalla limpia y cursor visible. Ctrl+C/Ctrl+Break y hardware CGA real no se
validaron y quedan como limitaciones conocidas.

## Dependencias entre fases

```text
Fase 1
  └── Fase 2
        ├── Fase 3
        └── Fase 4
              └── Fase 5 (requiere también fases 2 y 3)
                    └── Fase 6
```

La lógica pura de gotas de la fase 4 puede desarrollarse en paralelo con la
fase 3 una vez que la estructura de la fase 1 esté lista; la integración
espera a ambas.
