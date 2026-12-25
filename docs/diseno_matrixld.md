# Diseño Técnico de MATRIXLD (Matrix Loader)

Estado: **en implementación; fases 0 y 1 completadas** (ver el
[plan](#plan-de-implementación-por-fases)). Este documento recoge los
requisitos, las decisiones tomadas con el usuario, el diseño propuesto, el
[plan de implementación](#plan-de-implementación-por-fases), la
[estrategia de pruebas](#estrategia-de-pruebas-en-dosbox-x) y las hipótesis
que hay que validar empíricamente antes de dar el diseño por definitivo (ver
[fase 2](#fase-2-sonda-y-validación-de-hipótesis)).

## Objetivo

`MATRIXLD.COM` es un programa residente (TSR) para MS-DOS 6.22 con
`COMMAND.COM` como shell que lanza `MATRIX.COM` cuando el usuario pulsa
**Ctrl+Shift+F10** en el prompt de DOS.

## Requisitos

1. Al ejecutarse sin parámetros:
   - comprueba que `MATRIX.COM` está en el mismo directorio que
     `MATRIXLD.COM`; si no, muestra un error informativo y no se instala;
   - si ya estaba residente, muestra un error informativo y no se instala;
   - en otro caso, queda residente.
2. `MATRIXLD -u` descarga el residente. Si no estaba cargado, o la descarga
   no es posible, muestra un error informativo.
3. El residente detecta Ctrl+Shift+F10. Al detectarla carga `MATRIX.COM`
   desde el directorio de `MATRIXLD.COM`. Si no está disponible o falla la
   carga, muestra un error informativo y se descarga de memoria.
4. Cuando `MATRIX.COM` termina, el control vuelve al prompt de DOS.
5. La combinación solo está activa en el prompt de DOS; no lo está durante
   la ejecución de programas en primer plano, `PAUSE` ni `COPY CON`.
6. La detección no debe interferir con las combinaciones de teclas de otros
   programas residentes.

## Decisiones acordadas con el usuario

| Tema | Decisión |
|------|----------|
| Estado de la línea de órdenes | El atajo solo funciona con la línea **vacía** (antes de teclear nada). Con texto a medio escribir se ignora hasta el siguiente prompt. |
| Pantalla al volver de MATRIX | Se queda limpia (como la deja MATRIX) y aparece un **nuevo prompt arriba**. No se guarda ni restaura el contenido previo. |
| Cómo se obtiene el nuevo prompt | **Prohibido inyectar teclas** (por ejemplo, un `CR`) en el búfer del teclado: podría ejecutar un comando no confirmado. MATRIXLD responde a `4810h` con una línea vacía construida por él y vacía el búfer del BIOS al volver de MATRIX. |
| Shells admitidos | Solo el **COMMAND.COM primario**: es la opción más sencilla y robusta. |
| Lenguaje | **Ensamblador WASM** (Open Watcom) para todo `MATRIXLD.COM`. |
| Autodescarga imposible tras un error | El residente **sigue cargado y activo**; solo se informa del error. |
| Idioma de los mensajes al usuario | **Inglés**, como la ayuda de `MATRIX -v`. |
| Entorno de pruebas | Disquete de arranque **MS-DOS 6.22** (`D:\Dropbox\Utilidades\Dos6.22.img`) arrancado en DOSBox-X; ver [Estrategia de pruebas](#estrategia-de-pruebas-en-dosbox-x). |

## Fuentes consultadas

- Ralf Brown's Interrupt List (RBIL), release 61:
  - [INT 2Fh AX=4810h](https://fd.lod.bz/rbil/interrup/keyboard/2f4810.html)
    (DOSKEY, lectura de línea).
  - [INT 28h](https://fd.lod.bz/rbil/interrup/dos_kernel/28.html) (DOS idle).
  - [INT 21h AH=0Ah](https://fd.lod.bz/rbil/interrup/dos_kernel/210a.html)
    (entrada con búfer).
  - [INT 21h AH=4Bh](https://fd.lod.bz/rbil/interrup/dos_kernel/214b.html)
    (EXEC).
- TECH Help!:
  [INT 2Fh, interrupción multiplex](http://www.techhelpmanual.com/681-int_2fh__multiplex_interrupt.html)
  y [INT 2Fh 4810h](http://www.techhelpmanual.com/703-int_2fh_4810h__get_keyboard_input_with_doskey_editing.html).
- Microsoft KB Q60967
  ([copia](https://msarchive.pcjs.org/kb/Q60967/)): porción transitoria de
  `COMMAND.COM`, sobrescritura y recarga por suma de comprobación.

## Análisis de los problemas de fondo

### Reentrada de DOS

DOS no es reentrante. Un TSR que reacciona a una tecla (INT 09h) no puede
llamar a DOS en ese momento porque podría haber una llamada en curso. La
técnica clásica es esperar a INT 28h (DOS idle), que DOS invoca mientras
espera teclado en las funciones de entrada. Pero RBIL es explícito: desde
INT 28h **no** se pueden usar las funciones `00h`-`0Ch`, porque comparten la
pila de E/S de DOS con la llamada interrumpida. Un EXEC desde INT 28h es
inviable: el hijo (o el propio DOS al terminarlo) podría usar esas funciones
y corromper la pila de la función `0Ah` en curso del prompt. La alternativa
completa (intercambiar el SDA de DOS con `INT 21h AX=5D06h`) es compleja y
frágil, y se descarta.

### Cómo lee COMMAND.COM la línea de órdenes

Desde DOS 5, `COMMAND.COM` llama a **`INT 2Fh AX=4810h`** (`DS:DX` apunta a
un búfer de entrada con primer byte `80h`) antes de leer cada línea. Si
DOSKEY está instalado, DOSKEY la atiende y devuelve `AX=0000h`. En otro caso
nadie la atiende, `AX` vuelve distinto de cero y `COMMAND.COM` usa
`INT 21h AH=0Ah`.

Esta llamada es la **marca de "prompt"** que buscamos:

- la hace `COMMAND.COM` directamente con `INT 2Fh`, **fuera de DOS**
  (InDOS = 0). En ese punto se puede llamar a cualquier función de DOS,
  incluido EXEC, con la misma seguridad que si lo hiciera `COMMAND.COM`;
- `PAUSE` y `COPY CON` no la usan (leen con funciones de carácter o con
  `AH=3Fh` sobre `CON`), y tampoco los programas en primer plano.

Ambas afirmaciones se validan en la [fase 2](#fase-2-sonda-y-validación-de-hipótesis).

### Porción transitoria de COMMAND.COM

La porción transitoria de `COMMAND.COM` (código del prompt y el búfer de la
línea) reside en la parte alta de la memoria convencional, en memoria que
DOS considera **libre**. Normalmente la parte residente comprueba su suma al
volver de un hijo y la recarga si hace falta (KB Q60967). En nuestro caso
`MATRIX.COM` se ejecuta *dentro* de la llamada `4810h`, así que al volver se
retorna directamente al código transitorio sin esa comprobación: si se
hubiera sobrescrito, el sistema se colgaría. EXEC asigna a un `.COM` el
**mayor bloque libre**, que normalmente incluye esa zona. Hace falta un
**bloque de guarda** (ver [Lanzamiento](#lanzamiento-de-matrixcom)).

### Detección de la tecla sin interferir con otros TSR

- **INT 15h AH=4Fh** (intercepción de teclado) no existe en las BIOS de
  PC/XT de 8088, así que se descarta.
- Se usa un **observador pasivo en INT 09h**: lee el puerto `60h`, que es una
  lectura no destructiva, consulta los indicadores de mayúsculas del BIOS y
  **siempre encadena** al manejador anterior. No consume teclas, no envía EOI
  y no escribe en puertos. Los demás TSR siguen viendo todas las pulsaciones.
- La única tecla que MATRIXLD retira es el código BIOS `6700h` (Ctrl+F10;
  con Ctrl pulsado el BIOS ignora Shift) generado por el atajo, y solo cuando
  está esperando en el prompt vacío. En cualquier otro contexto la tecla
  llega intacta al programa en curso.
- Si otro TSR cargado después usa la misma combinación y se la queda, ese TSR
  tiene prioridad. Es el comportamiento habitual y esperable.

## Arquitectura

Un único fuente `src\matrixld.asm` (WASM, solo instrucciones 8086) genera
`target\MATRIXLD.COM`. El fichero tiene dos partes:

```
PSP (100h bytes)
+-----------------------------+  100h: jmp install
| Parte residente             |  datos, manejadores INT 09h / INT 2Fh,
|                             |  rutina de lanzamiento, pila propia
+-----------------------------+  resident_end (se conserva con INT 21h/31h)
| Parte transitoria           |  instalación, descarga (-u), mensajes
+-----------------------------+  (se descarta al quedar residente)
```

Tamaño residente estimado: unos 1,5 KB (PSP, unos 600-900 bytes de código y
datos, y una pila de 512 bytes). Medido con `MEM /C` en la fase 1 (solo
firma, vectores, `indos_ptr`, `matrix_path` y los dos manejadores): 464
bytes.

### Datos residentes

| Dato | Uso |
|------|-----|
| Firma `"MATRIXLD"` y versión | Identificación en la comprobación de instalación. |
| `mux_id` | Identificador multiplex de INT 2Fh asignado (`C0h`-`FFh`). |
| `old_int09`, `old_int2f` | Vectores anteriores, para encadenar y descargar. |
| `matrix_path[128]` | Ruta completa ASCIIZ de `MATRIX.COM`. |
| `indos_ptr` | Puntero al indicador InDOS (`INT 21h AH=34h`); el indicador de error crítico es el byte anterior. |
| `busy` | Evita reentradas durante un lanzamiento. |
| `hotkey_seen` | Lo activa INT 09h al detectar el atajo. |
| `skip_next` | Se salta la siguiente llamada `4810h` (expansión de macros de DOSKEY). |
| Bloque de parámetros EXEC, cola vacía (`00h, 0Dh`), dos FCB en blanco | Para `INT 21h AX=4B00h`. |
| `saved_ss_sp`, DTA, INT 23h/24h y estrategia de memoria guardados | Estado que se restaura tras el EXEC. |
| Pila propia (512 bytes) | Pila de la rutina de lanzamiento. |

## Instalación (`MATRIXLD` sin parámetros)

1. **Versión de DOS** (`INT 21h AH=30h`): se exige DOS 5.0 o posterior
   (`4810h`, nombre en el MCB y ruta del programa en el entorno). Si no, se
   muestra un error.
2. **Línea de órdenes** (`PSP:80h`): vacía instala; `-u` o `-U` descarga;
   cualquier otra cosa muestra la sintaxis y termina con error.
3. **Comprobación de instalación** por INT 2Fh multiplex, como recomiendan
   RBIL y TECH Help!: se recorren los identificadores `FFh` a `C0h` llamando
   con `AL=00h` y `BX=CX=DX=0`. Si alguno devuelve `AL=FFh` y `ES:DI` apunta
   a la firma `"MATRIXLD"`, el programa ya está residente: se muestra un error.
   Se anota el primer identificador libre (`AL=00h` al volver); si no hay
   ninguno libre, también se muestra un error.
4. **Ruta de `MATRIX.COM`**: se toma la ruta completa del programa en curso
   del bloque de entorno (`PSP:2Ch`, tras el doble NUL y el contador de
   cadenas), se sustituye el nombre que sigue a la última `\` o `:` por
   `MATRIX.COM` y se comprueba que cabe en 128 bytes.
5. **Existencia de `MATRIX.COM`** (`INT 21h AX=4300h`, leer atributos): debe
   existir y no ser un directorio ni una etiqueta de volumen. Si no, se
   muestra un error indicando la ruta buscada.
6. Se obtiene `indos_ptr` (`INT 21h AH=34h`).
7. Se guardan y sustituyen los vectores INT 09h e INT 2Fh
   (`INT 21h AH=35h/25h`).
8. Se libera el bloque de entorno (`INT 21h AH=49h`) y se pone `PSP:2Ch = 0`.
   El MCB conserva el nombre `MATRIXLD`, visible con `MEM /C`.
9. Se muestra el mensaje de instalación y se termina con
   `INT 21h AX=3100h` y `DX` = párrafos de la parte residente.

Se admite cargarlo en memoria superior (`LH MATRIXLD`).

## Descarga (`MATRIXLD -u`)

1. Se localiza el residente con la misma búsqueda multiplex. Si no se
   encuentra, se muestra un error ("not resident").
2. Se comprueba que INT 09h e INT 2Fh siguen apuntando exactamente
   (segmento y desplazamiento) a los manejadores del residente y que `busy`
   vale 0. Si no es así, se muestra un error: otro TSR enganchó esas
   interrupciones después; hay que descargarlo primero.
3. Se restauran los vectores originales, leídos de los datos del residente.
4. Se libera el bloque del residente (`INT 21h AH=49h` con `ES` = su PSP).
   Si falla, se informa (los vectores ya están restaurados, así que el
   sistema queda estable y solo se pierde esa memoria).
5. Se muestra el mensaje de descarga.

## Residente

### Manejador INT 09h (observador pasivo)

```
push ax / ds
al = in(60h)
si al es un código de pulsación (bit 7 = 0) y no es de modificador
(1Dh Ctrl, 2Ah/36h Shift, 38h Alt, E0h/E1h prefijos):
    flags = byte 0040:0017
    hotkey_seen = (al == 44h F10) y Ctrl (bit 2) y Shift (bits 0|1)
                  y no Alt (bit 3)
pop
jmp far old_int09
```

`hotkey_seen` refleja siempre la última tecla no modificadora pulsada, así
que no puede quedar un valor obsoleto de una pulsación antigua.

### Manejador INT 2Fh

- `AH = mux_id`: con `AL=00h` devuelve `AL=FFh` y `ES:DI` apuntando a la
  firma; con otros valores de `AL` vuelve sin cambios. No encadena.
- `AX = 4810h`: ver la [espera en el prompt](#espera-en-el-prompt).
- Cualquier otra llamada: `jmp far old_int2f`, sin tocar registros.

### Espera en el prompt

Al recibir `AX=4810h`, MATRIXLD solo actúa si se cumplen **todas** estas
condiciones; si falla alguna, encadena sin más:

1. `busy = 0`.
2. `skip_next = 0`. Si vale 1, se pone a 0 y se encadena.
3. InDOS y el indicador de error crítico valen 0. Es una salvaguarda, porque
   `COMMAND.COM` llama desde fuera de DOS.
4. El PSP actual (`INT 21h AH=62h`) es el del **COMMAND.COM primario**: su
   campo de PSP padre (`PSP:16h`) apunta a sí mismo y el nombre de su MCB
   (`(PSP-1):08h`) es `COMMAND`.
5. La entrada estándar es la consola: `INT 21h AX=4400h` sobre el handle 0
   devuelve los bits 7 (dispositivo) y 0 (entrada de consola). Así se excluye
   `CTTY AUX`.
6. El búfer de teclado del BIOS está **vacío**. Si el usuario tecleó por
   adelantado, esas teclas son para la línea de órdenes y no se espera.

Si se cumplen, MATRIXLD retiene la llamada:

```
hotkey_seen = 0
sti
bucle:
    INT 16h AH=01h          ; ¿hay tecla? (sin consumirla)
    si no hay tecla:  INT 28h; volver al bucle   ; mantiene vivos PRINT, etc.
    si hay tecla y es 6700h y hotkey_seen:
        INT 16h AH=00h      ; consumir el atajo
        lanzar MATRIX.COM   ; ver siguiente apartado
        vaciar el búfer de teclado del BIOS
        devolver línea vacía: búfer[1]=0, búfer[2]=0Dh, AX=0000h; iret
    encadenar a old_int2f con los registros originales
```

Cualquier otra tecla, incluidos `Ctrl+C`/`Ctrl+Break` (código `0000h`),
termina la espera sin consumirse y la llamada sigue su curso normal hacia
DOSKEY o hacia DOS (`0Ah`). Por eso el atajo solo funciona con la línea
vacía.

**Nuevo prompt sin inyectar teclas.** Tras lanzar MATRIX (con o sin éxito)
MATRIXLD **no encadena** la llamada `4810h`. La atiende él mismo, igual que
haría DOSKEY, y devuelve `AX=0000h` con una línea vacía escrita por él
(`búfer[1] = 0`, `búfer[2] = 0Dh`). `COMMAND.COM` recibe una orden vacía y
muestra un nuevo prompt en la parte superior de la pantalla que MATRIX dejó
limpia.

**Nunca se insertan teclas** (como un `CR`) en el búfer del BIOS. Esa técnica
se descarta por peligrosa: si quedara texto pendiente, el `CR` insertado
ejecutaría un comando que el usuario no ha confirmado. Con la respuesta
directa, la línea entregada es vacía por construcción, así que es imposible
ejecutar nada. Además, la línea de órdenes ya estaba vacía al pulsar el
atajo, porque la espera solo empieza con el búfer del BIOS vacío y antes de
que DOSKEY o DOS lean ningún carácter.

**Vaciado del búfer de teclado.** Al volver de MATRIX (y tras un fallo de
lanzamiento) se vacía el búfer del BIOS con `INT 16h AH=01h/00h`. Así se
descartan las repeticiones automáticas de la tecla de salida de MATRIX y
cualquier pulsación hecha durante la transición: ninguna tecla dirigida a
MATRIX acaba en el prompt.

**DOSKEY y macros.** Si la línea es una macro, DOSKEY devuelve `AX=0000h`
con longitud 0 y `COMMAND.COM` debe repetir la llamada inmediatamente para
obtener la expansión. Esa segunda llamada **no debe retenerse**, porque
bloquearía la macro hasta la siguiente tecla. Para distinguirla, MATRIXLD no
encadena con `jmp`, sino con `pushf` + `call far` (devolviendo los flags del
manejador anterior). Antes de encadenar escribe un centinela en `búfer[2]`;
al volver:

- `AX=0000h`, longitud 0 y centinela intacto: era una macro, y
  `skip_next = 1`;
- `AX=0000h`, longitud 0 y `búfer[2] = 0Dh`: era un Enter vacío, sin cambios.

Esta distinción es una hipótesis (H3) que se valida en la fase 2. Si resulta
falsa, se aplicará `skip_next = 1` siempre que la longitud devuelta sea 0, y
se documentará la degradación: con DOSKEY, tras un Enter vacío el atajo no
funcionaría en el siguiente prompt.

**Orden de carga con DOSKEY.** DOSKEY atiende `4810h` y no encadena. Por eso
MATRIXLD debe cargarse **después** de DOSKEY; si DOSKEY se carga después, el
atajo no funcionará y `MATRIXLD -u` fallará porque INT 2Fh ya no le
pertenece. Es una limitación documentada para el usuario.

### Lanzamiento de MATRIX.COM

Se ejecuta dentro de la llamada `4810h`, con InDOS = 0 y el PSP de
`COMMAND.COM` como PSP actual (MATRIX será su hijo y heredará su entorno y
sus handles estándar):

1. `busy = 1`; se guarda `SS:SP` y se cambia a la pila propia; `sti`.
2. Se guardan la DTA (`AH=2Fh`) y los vectores INT 23h/24h. Se instalan los
   manejadores propios: INT 24h devuelve `AL=03h` (*Fail*) e INT 23h hace
   `iret` (ignorar). Así, un *Abort* o un Ctrl+C durante la carga no puede
   terminar el proceso actual (`COMMAND.COM`) con MATRIXLD a medias. EXEC
   copia estos vectores al PSP del hijo y DOS los restaura al terminar.
   MATRIX instala sus propios 1Bh/23h y no accede a disco.
3. Se vuelve a comprobar que existe `MATRIX.COM` (`AX=4300h`).
4. **Bloque de guarda** para proteger el transitorio de `COMMAND.COM`:
   1. se guarda la estrategia de asignación (`AX=5800h`) y se fija primer
      ajuste en memoria baja (`AX=5801h`, `BX=0`);
   2. se calcula `A` = `1000h` párrafos (64 KB para el `.COM`) más el tamaño
      del bloque de entorno de `COMMAND.COM` más 1 párrafo de MCB. Si el
      mayor bloque libre (`AH=48h`, `BX=FFFFh`) es menor, se da un error de
      memoria insuficiente;
   3. se asigna `A` (queda en la zona baja por primer ajuste);
   4. se asigna `B` = todo el mayor bloque restante, que contiene el
      transitorio en la parte alta (se omite si no queda nada);
   5. se libera `A`.

   Así el mayor bloque libre es `A` y EXEC carga `MATRIX.COM` ahí, lejos del
   transitorio, que queda reservado en `B` sin tocarse.
5. `INT 21h AX=4B00h`: `DS:DX` = `matrix_path`; `ES:BX` = bloque de
   parámetros con entorno `0` (copia el de `COMMAND.COM`), cola vacía y FCB
   en blanco.
6. Al volver: se restauran `SS:SP` (guardados en variables de `CS`), se
   libera `B` y se restauran la estrategia, INT 23h/24h y la DTA.
7. Se vuelve a la pila de `COMMAND.COM`, `busy = 0`.
8. **Si el EXEC falló** (`CF=1`, o falló el paso 3 o el 4), se escribe el
   mensaje en `stderr` (`AH=40h`, handle 2) según el código: 2/3 no
   encontrado, 5 acceso denegado, 8 memoria insuficiente, 0Bh formato
   incorrecto, o genérico con el número. Después se intenta la
   **autodescarga**:
   - si INT 09h e INT 2Fh siguen apuntando a MATRIXLD, se restauran los
     vectores, se libera el bloque propio (`AH=49h`) y se informa
     ("MATRIXLD unloaded"). Las pocas instrucciones que quedan hasta el
     `iret` se ejecutan desde la memoria recién liberada, que nadie reasigna
     entretanto: es la técnica estándar;
   - si no, se informa de que no se pudo descargar y **sigue residente y
     activo**.

   En ambos casos se vacía el búfer de teclado y se devuelve la línea vacía
   (`AX=0000h`) para obtener un prompt nuevo, igual que tras una ejecución
   correcta.

### Interrupciones enganchadas

| Vector | Motivo | Comportamiento con lo ajeno |
|--------|--------|-----------------------------|
| INT 09h | Detectar Ctrl+Shift+F10 en el instante de la pulsación. | Siempre encadena, sin consumir ni modificar nada. |
| INT 2Fh | Comprobación de instalación y llamada `4810h` del prompt. | Encadena todo lo que no sea su ID multiplex. |
| INT 23h/24h | Solo durante el lanzamiento. | Se restauran al terminar. |

Se descarta AMIS (INT 2Dh) por simplicidad: la búsqueda multiplex con firma
en INT 2Fh es suficiente para un único TSR propio.

## Mensajes y códigos de salida

Los mensajes se escriben en inglés en `stderr`. Textos orientativos:

| Situación | Mensaje | ERRORLEVEL |
|-----------|---------|------------|
| Instalado | `MATRIXLD installed. Press Ctrl+Shift+F10 at the DOS prompt to run MATRIX.` | 0 |
| Descargado (`-u`) | `MATRIXLD unloaded.` | 0 |
| Parámetro inválido | `Usage: MATRIXLD [-u]` | 1 |
| DOS < 5.0 | `MATRIXLD requires MS-DOS 5.0 or later.` | 1 |
| `MATRIX.COM` ausente | `MATRIX.COM not found: <ruta>` | 2 |
| Ya residente | `MATRIXLD is already resident.` | 3 |
| Sin ID multiplex libre | `No free multiplex ID (INT 2Fh).` | 3 |
| No residente (`-u`) | `MATRIXLD is not resident.` | 4 |
| Vectores ajenos (`-u`) | `Cannot unload MATRIXLD: another resident program was loaded after it.` | 5 |
| Fallo al liberar (`-u`) | `Cannot free MATRIXLD memory.` | 5 |
| Fallo al lanzar | `Cannot run <ruta>: <motivo>.` y después `MATRIXLD unloaded.` o `MATRIXLD could not be unloaded and remains active.` | - |

## Construcción

- `makefile`: regla para `$(TARGET_DIR)\MATRIXLD.COM`, con
  `wasm -0 -bt=dos -zq` y `wlink format dos com` (no `system com`, que
  añade el arranque de C), con mapa en `target\MATRIXLD.MAP`. `wmake`
  genera `MATRIX.COM` y `MATRIXLD.COM`, y copia ambos a `COPY_DIRS`.
- `wmake DEBUG=1` añade el registro de la sonda (fase 2) y `MATRIXLD -d`.
- `wmake ldhelp`, `wmake ldtest` y `wmake ldrun`: utilidades y pruebas en
  MS-DOS 6.22 (ver [Órdenes de wmake](#órdenes-de-wmake)).
- Fuente con `org 100h`; solo instrucciones 8086 (`-0`); sin `push`
  inmediato ni desplazamientos con inmediato mayor que 1.

## Plan de implementación por fases

Principios:

- Cada fase termina con `MATRIXLD.COM` compilado sin avisos (normal y
  `DEBUG=1`), sin romper `wmake` ni `wmake test` de MATRIX, y con criterios
  de salida **comprobables** en DOSBox-X con MS-DOS 6.22 (ver
  [Estrategia de pruebas](#estrategia-de-pruebas-en-dosbox-x)). No se pasa a
  la fase siguiente sin cumplirlos.
- El orden sigue el riesgo: primero la infraestructura que permite observar,
  después lo que puede invalidar el diseño (hipótesis sobre `COMMAND.COM`) y
  por último lo que puede colgar el sistema (EXEC dentro de `4810h`).
- Al cerrar una fase se actualizan su estado en la tabla, las hipótesis
  afectadas, este documento y `AGENTS.md`.

| Fase | Contenido | Casos e hipótesis | Estado |
|------|-----------|-------------------|--------|
| 0 | Infraestructura de pruebas | T1-T6 | Completada |
| 1 | Instalación, comprobación y descarga | 1-7, 19, 21 | Completada |
| 2 | Sonda y validación de hipótesis | H1-H3, detección del atajo | Pendiente |
| 3 | Espera en el prompt y consumo del atajo, sin lanzar | H4, 9, 11, 12, 16-18, 20 | Pendiente |
| 4 | Lanzamiento con bloque de guarda | H5, 8, 10, 22, 23 | Pendiente |
| 5 | Errores de lanzamiento y autodescarga | 13-15 | Pendiente |
| 6 | Integración, regresión y hardware real | Todos | Pendiente |

### Fase 0: infraestructura de pruebas

**Objetivo.** Arrancar MS-DOS 6.22 en DOSBox-X, ejecutar un escenario,
enviar teclas y recuperar resultados sin intervención manual, antes de
escribir MATRIXLD.

**Entregables.**

- Perfiles `tests\ld\ld8086.conf` y `tests\ld\ld386.conf`, y fichero de
  mapper `tests\ld\ldmapper.map`.
- Driver de anfitrión `tests\ld\ldtest.ps1`.
- Utilidades del invitado `APMOFF.COM`, `SCRDUMP.COM` y `KEYMON.COM`.
- Reglas `ldhelp`, `ldtest` y `ldrun` en el `makefile`.
- Escenarios `F0SMOKE` y `F0KEYS`.

**Criterios de salida.**

| Id | Comprobación |
|----|--------------|
| T1 | La copia de la imagen arranca con el `CONFIG.SYS` y el `AUTOEXEC.BAT` de prueba y ejecuta `C:\RUN.BAT` desde el disco de datos. |
| T2 | Un fichero escrito por el invitado en `C:\OUT` llega al anfitrión tras la extracción. |
| T3 | `APMOFF` cierra DOSBox-X de forma ordenada, sin agotar el tiempo límite y sin perder datos de `DATA.IMG`. Si no funciona, se adopta el plan B (cerrar la ventana con `quit warning=false`) y se documenta. |
| T4 | `KEYMON` recibe Ctrl+Shift+F10, enviada desde el anfitrión, como `6700h` con Ctrl y Shift activos en `0040:0017` (`06h` o `05h`), y DOSBox-X no la intercepta (ni captura del ratón ni menú). También llegan Enter, Esc, letras, Ctrl+C (`2E03h`) y Ctrl+Break. |
| T5 | Una orden tecleada desde el anfitrión en el prompt se ejecuta (`ECHO OK>C:\OUT\T5.TXT`). |
| T6 | `SCRDUMP` vuelca las 25 filas y la posición del cursor. |

Además, el hash SHA-256 de la imagen base es el mismo antes y después.

**Resultado.** `wmake ldtest` (normal y `DEBUG=1`) da `PASS F0KEYS`,
`PASS F0SMOKE` y `PASS`; `wmake` y `wmake test` siguen funcionando. Detalles:

- T1: `VER` informa de MS-DOS 6.22 y `SET` muestra
  `COMSPEC=A:\COMMAND.COM` y `PATH=A:\;C:\`. Los pasos 2 y 3 del ciclo se
  mantienen separados.
- T2 y T3: `APMOFF` apaga DOSBox-X sin agotar el tiempo límite y una copia
  de `COMMAND.COM` (54 645 bytes) escrita justo antes llega completa. No hace
  falta el plan B.
- T4: con `ldmapper.map` llegan `6700h` (Shift izquierdo y Ctrl: `06h`),
  Enter, `a`, `2E03h`, Ctrl+Break (`0000h` y `INT 1Bh`) y Esc. **Control
  negativo:** con el mapper por defecto, Ctrl+Shift+F10 no llega al invitado
  (DOSBox-X lo toma como Ctrl+F10, capturar el ratón). El nibble alto del
  byte `0040:0017` refleja Bloq Num del anfitrión (`2xh`), así que las
  comprobaciones solo miran el nibble bajo.
- T5: `ECHO OK>C:\OUT\T5.TXT` tecleado en el prompt crea el fichero.
- T6: `SCRDUMP` produce 25 filas y `CURSOR 1,0`.
- Calibración: con `fixed 3000`, 6 s desde el arranque bastan para tener el
  prompt; 1,5 s tras lanzar un programa o una orden.
- Hash de la imagen base sin cambios.

### Fase 1: instalación, comprobación y descarga

**Objetivo.** Parte transitoria completa y residente mínimo: INT 2Fh
responde a la comprobación de instalación y encadena todo lo demás
(incluida `4810h`); INT 09h solo encadena.

**Entregables.** `src\matrixld.asm`; regla
`$(TARGET_DIR)\MATRIXLD.COM` con copia a `COPY_DIRS`; mensajes y
`ERRORLEVEL` de la [tabla](#mensajes-y-códigos-de-salida); utilidad
`HOOKTSR.COM`.

**Criterios de salida.** Escenarios por lotes, sin teclas:

- casos 1-7 (`F1INST`, `F1NOMTX`, `F1HOOK`);
- caso 19 con el perfil 386 (`F1LH`);
- caso 21 en el shell interno de DOSBox-X con `VER SET 4 0` (`F1VER`);
- diez ciclos de instalar y descargar seguidos sin pérdida de memoria
  (`MEM /C` idéntico al inicial);
- tamaño residente medido con `MEM /C` y anotado en
  [Arquitectura](#arquitectura).

**Resultado.** `wmake ldtest` (normal y `DEBUG=1`) da `PASS` en `F1INST`,
`F1NOMTX`, `F1HOOK`, `F1LH` y `F1VER`, además de los escenarios de la
fase 0. `wmake` compila `MATRIXLD.COM` sin avisos y `wmake test` sigue
pasando. Detalles:

- Casos 1, 3, 4, 5 y 7: `ERRORLEVEL` 0, 3, 1, 0 y 4 y los mensajes de la
  tabla, comprobados en pantalla con `SCRDUMP` (van a `stderr`, que
  `COMMAND.COM` no puede redirigir).
- Caso 2: `MATRIX.COM not found: C:\MATRIX.COM` y `ERRORLEVEL` 2; `MEM /C`
  no muestra MATRIXLD.
- Caso 6: con `HOOKTSR` cargado después, `-u` da `ERRORLEVEL` 5 y una nueva
  instalación responde "already resident": el residente sigue respondiendo a
  través de la cadena de INT 2Fh.
- Caso 19: con `LH`, `MEM /C` muestra MATRIXLD con 464 bytes en memoria
  superior y 0 en convencional; tras `-u` desaparece y la memoria libre
  vuelve a su valor inicial.
- Caso 21: con `VER SET 4 0`, `ERRORLEVEL` 1 y el mensaje de versión.
- Diez ciclos de instalar y descargar: todos con `ERRORLEVEL` 0 y el mismo
  "Largest executable program size" (588 400 bytes) antes y después.
- Tamaño residente de esta fase: **464 bytes** (PSP incluido; 480 con el
  MCB).

### Fase 2: sonda y validación de hipótesis

**Objetivo.** Confirmar H1-H3 con el `COMMAND.COM` real antes de programar la
espera.

**Entregables (solo `DEBUG=1`).** Anillo de 32 eventos y `MATRIXLD -d`. El
manejador de `4810h` funciona en **modo observación**: registra la entrada,
escribe el centinela, encadena con `pushf` + `call far` y registra la
salida. INT 09h registra cada detección del atajo. No retiene, no consume y
no lanza nada. El volcado es una línea de texto por evento, para poder
comprobarlo con expresiones regulares:

```
07 4810< psp=0A3C par=0A3C mcb=COMMAND con=1 kbd=0 dec=CHAIN
08 4810> ax=0000 len=00 b2=0D
09 HOTKEY
10 EXEC cf=0 ax=0000
11 UNLOAD ok=1
```

**Criterios de salida.** Escenarios interactivos `F2BASIC` (Enter vacío y
orden, sin DOSKEY), `F2DKEY` (con DOSKEY: macro, Enter vacío, historial),
`F2NOPRM` (`PAUSE`, `COPY CON`, `DEL *.*`, `DATE`, `TIME` y
"Terminate batch job"), `F2SEC` (`COMMAND.COM` secundario: padre distinto y
decisión de no actuar) y `F2HOT` (el atajo genera `HOTKEY` y `6700h` en el
búfer). El resultado de cada hipótesis se anota en la
[tabla de hipótesis](#hipótesis-a-validar). Si alguna resulta falsa, el
diseño se corrige aquí, antes de la fase 3.

### Fase 3: espera en el prompt y consumo del atajo

**Objetivo.** Lógica completa de la [espera](#espera-en-el-prompt):
condiciones 1-6, bucle `INT 16h`/`INT 28h`, `skip_next` y respuesta con
línea vacía. El lanzamiento es una operación vacía (en `DEBUG=1` registra
`LAUNCH`).

**Criterios de salida.**

- H4: tras el atajo aparece **un único** prompt nuevo, con y sin DOSKEY
  (`F3EMPTY`, `F3DKEY`); el atajo funciona varias veces seguidas.
- Casos 9 (`F3TEXT`), 11 (`F3FG`), 12 (`F3SEC`), 16 (`F3DKEY`), 17
  (`F3DKAFT`), 18 (`F3CTRLC`) y 20 (`F3KEYB`, si se dispone de `KEYB`).
- Las teclas normales, la edición de línea y el historial de DOSKEY se
  comportan igual que sin MATRIXLD.

### Fase 4: lanzamiento de MATRIX.COM

**Objetivo.** [Lanzamiento](#lanzamiento-de-matrixcom) completo: pila
propia, DTA, INT 23h/24h, nueva comprobación de existencia, bloque de
guarda, EXEC, restauración y vaciado del búfer de teclado.

**Criterios de salida.** Primero con `MTXSTUB.COM` copiado como
`MATRIX.COM` y después con el `MATRIX.COM` real:

- H5 (`F4FILL`): el stub en modo `FILL` rellena todo su bloque y, al volver,
  `COMMAND.COM` sigue ejecutando órdenes internas y externas. El registro
  del stub muestra su bloque por debajo del bloque `B` propiedad de
  `COMMAND.COM`. Como control negativo, una opción solo de depuración
  desactiva el bloque de guarda para comprobar que la prueba sí detecta el
  fallo (cuelgue o recarga del transitorio).
- Caso 8 con el stub (`F4STUB`) y con MATRIX real a `fixed 240`
  (`F4REAL`): pantalla limpia, prompt en la fila 0 y atajo reutilizable.
- Caso 10 (`F4KEYS`), caso 22 (`F4LOOP`) y caso 23 (`F4STUB`).

### Fase 5: errores de lanzamiento y autodescarga

**Objetivo.** Mensajes de fallo y autodescarga del paso 8 del lanzamiento.

**Criterios de salida.** Casos 13 (`F5NOMTX`), 14 (`F5MEM`, con
`TSRHOG.COM`) y 15 (`F5HOOK`). Tras una autodescarga, `MEM /C` no muestra
MATRIXLD, `MATRIXLD -u` responde "not resident" y una nueva instalación
funciona.

### Fase 6: integración, regresión y hardware real

- `wmake ldtest` completo con build normal y con `DEBUG=1` en el perfil
  8086 a `fixed 3000`, y `F4REAL` y `F4KEYS` a `fixed 240`.
- Caso 19 con el perfil 386.
- Exploración manual con `wmake ldrun`.
- Validación del usuario en el 8088 + CGA real, con DOS 5.0 o posterior:
  casos 1, 4, 8, 10, 11, 13, 16 y 18. Resultados anotados aquí.
- Estado del documento a "implementado" y actualización de `AGENTS.md`.

## Estrategia de pruebas en DOSBox-X

### Por qué no basta el perfil actual

El shell interno de DOSBox-X **no es** `COMMAND.COM` (no llama a
`INT 2Fh AX=4810h`), así que MATRIXLD no se puede validar con
`dosbox.conf`. Hay que arrancar un MS-DOS 6.22 real dentro de DOSBox-X
(`BOOT`). Tras arrancar, las carpetas del anfitrión montadas con `MOUNT` ya
no son visibles: todo lo que use el invitado tiene que estar en imágenes de
disco. La única excepción es el caso 21, que solo comprueba la versión de
DOS y se ejecuta en el shell interno con `VER SET 4 0`.

### Imagen base

- Ruta: `D:\Dropbox\Utilidades\Dos6.22.img`, configurable con la macro
  `DOS622_IMG` de `wmake` o el parámetro `-Image` del driver.
- Disquete de 1,44 MB, FAT12, etiqueta `BOOT622`, arrancable, con
  `COMMAND.COM` 6.22 (54 645 bytes), `DOSKEY.COM`, `MEM.EXE`, `SETVER.EXE`,
  `HIMEM.SYS`, `EMM386.EXE`, `FIND.EXE`, `XCOPY.EXE` y `ATTRIB.EXE`.
- **No** incluye `KEYB.COM` ni `KEYBOARD.SYS`. Para el caso 20 hay que
  copiarlos al disco de datos desde una instalación completa de 6.22; si no
  se dispone de ellos, el caso se valida solo en hardware real.
- Tiene 50 KB libres y su `CONFIG.SYS` carga `HIMEM.SYS` y un controlador
  de CD-ROM, que no sirven en un 8086. Por eso se sustituyen y los programas
  de prueba van en un disco aparte.
- **Nunca se modifica.** El driver trabaja con una copia y comprueba que el
  hash del original no cambia.

### Discos del invitado

| Unidad | Fichero | Contenido |
|--------|---------|-----------|
| `A:` | `target\emu\BOOT.IMG` | Copia de la imagen base con `CONFIG.SYS` y `AUTOEXEC.BAT` del perfil. |
| `C:` | `target\emu\DATA.IMG` | Disco duro de 16 MB, FAT16, creado nuevo en cada ejecución. Contiene `MATRIXLD.COM`, `MATRIX.COM` (real o stub), las utilidades, el `RUN.BAT` del escenario y `C:\OUT\` para los resultados. |

`CONFIG.SYS` del perfil 8086 (`tests\ld\CFG8086.SYS`):

```
FILES=20
BUFFERS=20
LASTDRIVE=E
SWITCHES=/F /N
SHELL=A:\COMMAND.COM A:\ /P /E:512
```

`SWITCHES=/F /N` quita la pausa de 2 s del arranque y desactiva F5/F8, para
que ninguna tecla enviada a destiempo cambie el arranque.

`AUTOEXEC.BAT` común (`tests\ld\AUTOEXEC.BAT`):

```
@ECHO OFF
PATH A:\;C:\
C:
IF EXIST C:\RUN.BAT CALL C:\RUN.BAT
```

Al terminar `AUTOEXEC.BAT` queda el prompt del `COMMAND.COM` primario, que
es donde se hacen las pruebas interactivas. El perfil 386
(`tests\ld\CFG386.SYS`) añade `DEVICE=A:\HIMEM.SYS`,
`DEVICE=A:\EMM386.EXE NOEMS` y `DOS=HIGH,UMB` para probar `LH` (caso 19).
El driver convierte estos ficheros y el `RUN.BAT` a fin de línea CRLF.

### Perfiles de DOSBox-X

`tests\ld\ld8086.conf` (todas las pruebas salvo el caso 19):

```
[sdl]
output=surface
autolock=false
showmenu=false
usescancodes=true

[dosbox]
machine=cga
memsize=0
memsizekb=640
quit warning=false
fastbioslogo=true
startbanner=false

[cpu]
cputype=8086
core=normal
cycles=fixed 3000
apmbios=true
apmbios allow realmode=true
```

- `cycles=fixed 3000` acelera las pruebas funcionales. Los casos sensibles
  a la temporización (8 con MATRIX real y 10) se repiten a `fixed 240`,
  como el perfil de MATRIX, con `-Cycles 240` o la directiva `cycles 240`.
- `memsizekb` se suma a `memsize`; por eso `memsize=0` deja 640 KB.
- `usescancodes=true` hace que DOSBox-X traduzca por código de rastreo,
  igual con teclado español o estadounidense en el anfitrión; el invitado
  usa siempre la disposición US.
- `mapperfile` lo añade el driver con ruta absoluta en un segundo `-conf`
  generado (`target\emu\RUN.CONF`), junto con `cycles` si se pide otro
  valor. `ldmapper.map` contiene solo las teclas por defecto de DOSBox-X
  (códigos SDL1, que es el build instalado) y los modificadores `mod_1` a
  `mod_3`; no asigna ningún atajo de DOSBox-X ni la tecla anfitrión. Es
  imprescindible: el mapper por defecto asocia Ctrl+F10 a capturar el
  ratón y, al elegir la asignación con más modificadores, se queda con
  Ctrl+Shift+F10 (validado en T4).
- `showmenu=false` evita que Windows active el menú con F10 o Shift+F10.
- `quit warning=false` permite el plan B de T3 sin diálogo.

`tests\ld\ld386.conf`: igual, con `cputype=386`, `memsize=4` (sin
`memsizekb`) y `cycles=fixed 10000`.

### Ciclo de una ejecución

`tests\ld\ldtest.ps1 [-Scenario <nombre>[,...]] [-Profile 8086|386]
[-Cycles n] [-Image ruta] [-Keep] [-DebugBuild] [-TimeLimit s]` ejecuta
cuatro pasos por escenario (sin `-Scenario`, todos los `F*.CHK` en orden
alfabético):

1. **Preparación en el anfitrión.** Regenera `target\emu\`: copia la imagen
   base a `BOOT.IMG` (sin atributo de solo lectura), deja en
   `target\emu\FILES\A\` el `CONFIG.SYS` y el `AUTOEXEC.BAT` del perfil, en
   `target\emu\FILES\C\` los binarios de `target\` que existan y el
   `RUN.BAT` del escenario, y en `target\emu\FILES\` un `PREP.BAT` con las
   órdenes del paso 2, para no anidar comillas en `-c`.
2. **Ejecución de preparación** (shell interno de DOSBox-X, con `-silent`,
   `MOUNT D target\emu\FILES` y `CALL D:\PREP.BAT`):

   ```
   IMGMAKE target\emu\DATA.IMG -t hd -size 16 -fat 16 -force
   IMGMOUNT A target\emu\BOOT.IMG -t floppy
   IMGMOUNT C target\emu\DATA.IMG -t hdd
   ATTRIB -R -H -S A:\CONFIG.SYS  y  ATTRIB -R -H -S A:\AUTOEXEC.BAT
   COPY D:\A\*.* A:\
   MD C:\OUT  y  COPY D:\C\*.* C:\
   IF EXIST C:\RUN.BAT ECHO OK>D:\PREP.OK
   ```

   Sin `PREP.OK` el escenario falla.
3. **Ejecución de arranque.** `IMGMOUNT A ... -t floppy`,
   `IMGMOUNT C ... -t hdd` (disco BIOS `80h`) y `BOOT A:`. El driver espera
   la ventana y ejecuta los pasos del `.KEY`. El escenario termina con
   `APMOFF`. Si se agota el tiempo límite (3 minutos por defecto), el
   driver mata el proceso y marca el escenario como `FAIL` (interrumpido).
   Con `-Keep` no hay tiempo límite ni se envían teclas: la ventana queda
   abierta hasta que se cierra a mano.
4. **Extracción y comprobación.** Otra ejecución del shell interno
   (`-silent`) monta `DATA.IMG` y copia `C:\OUT\*.*` a `target\emu\OUT\`.
   El driver evalúa las comprobaciones del escenario y añade a
   `target\LDTEST.TXT` (que recrea en cada invocación) una línea
   `PASS <escenario>`, `SKIP <escenario>` o
   `FAIL <escenario>: <comprobación o error>`. Si todo va bien, termina con
   una línea `PASS`, igual que `wmake test`, y código de salida 0.

Antes y después se calcula el SHA-256 de la imagen base; si cambia, se
añade `FAIL imagen base modificada`.

Los pasos 2 y 3 se mantienen separados (T1) para que DOSBox-X cierre y
vuelque las imágenes entre ambos.

`-Explore` (usado por `wmake ldrun`) prepara los discos con
`tests\ld\LDRUN.BAT` (carga `MATRIXLD` si existe), arranca sin tiempo
límite ni teclas y, al cerrar la ventana, extrae `C:\OUT`.

Los escenarios con la directiva `shell internal` (caso 21) no arrancan
MS-DOS: el driver monta `target\emu\FILES\C\` como `C:` en el shell interno
de DOSBox-X (`-silent`), ejecuta `CALL C:\RUN.BAT` y copia
`C:\OUT\` a `target\emu\OUT\`.

Además de los binarios, el driver copia a `C:\` el lote auxiliar
`tests\ld\ELOG.BAT`: `CALL ELOG <etiqueta>` añade a `C:\OUT\EL.TXT` una
línea `<etiqueta> <ERRORLEVEL>` (0-5, o `X` si es mayor). Los mensajes de
MATRIXLD van a `stderr`, que `COMMAND.COM` no redirige, así que se
comprueban en pantalla con `SCRDUMP` tras un `CLS`.

El driver se guarda en UTF-8 con BOM para que Windows PowerShell 5.1 lea
bien los acentos, y calcula los hashes con .NET (desde `wmake`,
`Get-FileHash` puede no cargarse).

### Escenarios

Cada escenario `<nombre>` (8.3) tiene hasta tres ficheros en `tests\ld\`:

- `<nombre>.BAT`: parte del invitado, copiada como `C:\RUN.BAT`. En los
  escenarios por lotes contiene toda la prueba y termina con `APMOFF`. En
  los interactivos prepara el estado (`DOSKEY`, `MATRIXLD`, `SET STUB=...`)
  y termina para dejar el prompt.
- `<nombre>.KEY`: pasos del anfitrión (solo escenarios interactivos).
- `<nombre>.CHK`: comprobaciones de resultados. Admite líneas vacías,
  comentarios con `#` y estas directivas: `build debug` (el escenario se
  marca `SKIP` con el build normal), `profile 386`, `cycles <n>` y
  `shell internal`. Los
  parámetros `-Profile` y `-Cycles` del driver tienen prioridad.

Pasos de `.KEY`:

| Paso | Efecto |
|------|--------|
| `wait <s>` | Espera `s` segundos (admite decimales). |
| `type <texto>` | Teclea el texto con la disposición US del invitado, sin Enter. |
| `enter`, `esc`, `key <nombre>` | Pulsa y suelta una tecla (`enter`, `esc`, `tab`, `backspace`, `space`, `ctrl`, `shift`, `alt`, `pause`, flechas, `f1`-`f12`, letras y dígitos...). |
| `combo <mod>+...+<tecla>` | Combinación, por ejemplo `combo ctrl+c` o `combo ctrl+pause` (Ctrl+Break). |
| `hotkey` | Ctrl+Shift+F10. |
| `hold <tecla> <ms>` | Mantiene pulsada una tecla para provocar repetición (caso 10). |
| `shot <nombre>` | Captura el área cliente de la ventana en `target\emu\OUT\<nombre>.PNG`. |

Las líneas vacías y las que empiezan por `#` se ignoran.

Comprobaciones de `.CHK` (sobre ficheros de `target\emu\OUT\`):

| Comprobación | Éxito si |
|--------------|----------|
| `exists <f>` / `missing <f>` | El fichero de `OUT` existe / no existe. |
| `size <f> <n>` | El fichero mide exactamente `n` bytes (datos completos tras `APMOFF`). |
| `contains <f> <regex>` / `lacks <f> <regex>` | Alguna línea cumple / ninguna cumple la expresión. |
| `line <f> <n> <regex>` | La línea `n` (desde 0, como las filas de pantalla) cumple la expresión. |
| `count <f> <regex> <n>` | Exactamente `n` líneas la cumplen (por ejemplo, prompts). |
| `samefree <f1> <f2>` | Dos salidas de `MEM /C` dan el mismo "Largest executable program size". |

### Oráculos

| Fuente | Qué demuestra |
|--------|---------------|
| `MATRIXLD -d > C:\OUT\RING.TXT` (solo `DEBUG=1`) | Llamadas `4810h` y sus decisiones, atajo, EXEC y descargas. |
| `SCRDUMP > C:\OUT\<n>.SCR` | Pantalla: nuevo prompt arriba, mensajes, ausencia de teclas sobrantes. |
| `IF ERRORLEVEL n ECHO n>>C:\OUT\EL.TXT` | Códigos de salida (de mayor a menor). |
| `MEM /C > C:\OUT\<n>.MEM` | Residente presente o ausente; memoria liberada. |
| `C:\OUT\STUB.TXT` | Si MATRIX se lanzó, con qué PSP y padre, dónde estaba su bloque (H5) y qué entorno heredó. |
| `ECHO ... > C:\OUT\...` tecleado al final | El prompt sigue vivo tras la prueba. |
| Capturas (`shot`) | Revisión humana; no deciden `PASS`/`FAIL`. |

La orden tecleada para lanzar `SCRDUMP` aparece en pantalla: las
comprobaciones la tienen en cuenta. Por ejemplo, en el caso 8 la fila 0
debe ser exactamente `C:\>SCRDUMP >C:\OUT\F4REAL.SCR` y la fila 1 debe
estar vacía; cualquier tecla sobrante aparecería antes de `SCRDUMP`.

### Utilidades del invitado

Fuentes WASM en `tests\ld\` (`apmoff.asm`, `scrdump.asm`, `keymon.asm`...),
solo 8086; `wmake ldhelp` las genera en `target\`. Se enlazan con
`wlink format dos com`: `system com` añade el arranque de C
(`cstart_t`) y wlink rechaza las dos direcciones de inicio.

| Utilidad | Función |
|----------|---------|
| `APMOFF.COM` | Vacía los búferes de DOS (`INT 21h AH=0Dh`) y apaga la máquina por APM: `INT 15h` `AX=5300h` (instalación), `AX=5301h` (conectar en modo real; `AH=02h` se acepta), `AX=530Eh` (versión 1.2) y `AX=5307h`, `BX=0001h`, `CX=0003h`. Si falla, lo indica y termina con `ERRORLEVEL 1`. Solo para emulación. |
| `SCRDUMP.COM` | Escribe en `stdout` las 25 filas de `B800:0000` sin espacios finales (los NUL como espacios) y una línea `CURSOR fila,columna` (decimal, `INT 10h AH=03h`). No escribe en pantalla. |
| `KEYMON.COM` | Escribe una línea `AX=hhhh SH=hh` por cada tecla leída con `INT 16h AH=00h` (`SH` = byte `0040:0017`) hasta Esc. Instala `INT 1Bh` (añade una línea `BREAK` tras la tecla `0000h` de Ctrl+Break) e `INT 23h` propios para no terminar con Ctrl+C ni Ctrl+Break. Solo fase 0. |
| `MTXSTUB.COM` | Sustituto de `MATRIX.COM`. Añade a `C:\OUT\STUB.TXT` su PSP, el PSP padre, el tamaño de su bloque, la cadena de MCB y el valor de `STUB`. Según `STUB` (heredada del entorno de `COMMAND.COM`): `NOW` termina al momento, `WAIT` espera una tecla y `FILL` rellena todo su bloque, salvo código y pila, antes de terminar. |
| `HOOKTSR.COM` | TSR que engancha INT 09h e INT 2Fh y solo encadena (casos 6 y 15). |
| `TSRHOG.COM n` | TSR que reserva memoria hasta dejar `n` KB libres (caso 14). |

### Envío de teclas

- Se usa `keybd_event` con VK y código de rastreo y la ventana en primer
  plano (`SendKeys` no llega a DOSBox-X). Antes de cada tecla el driver
  comprueba que DOSBox-X está en primer plano (con `AttachThreadInput` si
  hace falta); si no lo consigue, aborta el escenario y no envía nada a
  otra ventana.
- El texto se traduce a códigos de rastreo de la disposición US (tabla
  sensible a mayúsculas), con Shift cuando hace falta; el VK se obtiene con
  `MapVirtualKey`.
- `hotkey`: Ctrl abajo (`11h`/`1Dh`), Shift abajo (`10h`/`2Ah`), F10 abajo
  (`79h`/`44h`), 50 ms, y soltar F10, Shift y Ctrl, con 30 ms entre
  eventos.
- No hay sincronización con el invitado: los `wait` se calibraron en la
  fase 0 (ver su resultado). El búfer del BIOS admite 15 teclas, así que nunca se teclea
  antes de que aparezca el prompt. Antes de `hotkey` siempre hay un
  `wait` de al menos 1 s, para que MATRIXLD esté esperando con el búfer
  vacío.
- Riesgos en Windows: F10 activa el menú de la ventana, Shift+F10 abre el
  menú contextual y el mapper por defecto de DOSBox-X usa Ctrl+F10. Se
  mitigan con `showmenu=false`, `autolock=false` y `ldmapper.map`, y se
  validan con T4.
- Mientras corre un escenario interactivo no se debe usar el teclado ni el
  ratón del anfitrión, ni lanzar dos escenarios a la vez.

### Correspondencia de casos y escenarios

| Escenario | Fase | Tipo | Casos e hipótesis | Build |
|-----------|------|------|-------------------|-------|
| `F0SMOKE` | 0 | Lotes | T1-T3, T6 | - |
| `F0KEYS` | 0 | Interactivo | T4, T5 | - |
| `F1INST` | 1 | Lotes | 1, 3, 4, 5, 7, instalar/descargar x10 | Cualquiera |
| `F1NOMTX` | 1 | Lotes | 2 | Cualquiera |
| `F1HOOK` | 1 | Lotes | 6 | Cualquiera |
| `F1LH` | 1 | Lotes (perfil 386) | 19 | Cualquiera |
| `F1VER` | 1 | Shell interno | 21 | Cualquiera |
| `F2BASIC` | 2 | Interactivo | H1 | Depuración |
| `F2DKEY` | 2 | Interactivo | H1, H3 | Depuración |
| `F2NOPRM` | 2 | Interactivo | H2 | Depuración |
| `F2SEC` | 2 | Interactivo | Condición 4 de la espera | Depuración |
| `F2HOT` | 2 | Interactivo | Detección del atajo | Depuración |
| `F3EMPTY` | 3 | Interactivo | H4 | Cualquiera |
| `F3DKEY` | 3 | Interactivo | H4, 16 | Cualquiera |
| `F3TEXT` | 3 | Interactivo | 9 | Cualquiera |
| `F3FG` | 3 | Interactivo | 11 | Cualquiera |
| `F3SEC` | 3 | Interactivo | 12 | Cualquiera |
| `F3DKAFT` | 3 | Interactivo | 17 | Cualquiera |
| `F3CTRLC` | 3 | Interactivo | 18 | Cualquiera |
| `F3KEYB` | 3 | Interactivo | 20 (si hay `KEYB`) | Cualquiera |
| `F4STUB` | 4 | Interactivo | 8 (stub), 23 | Cualquiera |
| `F4FILL` | 4 | Interactivo | H5 | Depuración |
| `F4KEYS` | 4 | Interactivo, `fixed 240` | 10 | Cualquiera |
| `F4LOOP` | 4 | Interactivo | 22 | Cualquiera |
| `F4REAL` | 4 | Interactivo, `fixed 240` | 8 (MATRIX real) | Cualquiera |
| `F5NOMTX` | 5 | Interactivo | 13 | Cualquiera |
| `F5MEM` | 5 | Interactivo | 14 | Cualquiera |
| `F5HOOK` | 5 | Interactivo | 15 | Cualquiera |

### Órdenes de `wmake`

```
wmake ldhelp               # utilidades del invitado
wmake ldtest               # todos los escenarios automáticos (build normal)
wmake DEBUG=1 ldtest       # incluye los que necesitan el registro
wmake ldtest SCN=F3TEXT    # un único escenario
wmake ldtest DOS622_IMG=D:\otra\Dos6.22.img
wmake ldrun                # arranca MS-DOS 6.22 con MATRIXLD para explorar
```

`ldtest` y `ldrun` limpian `target\` (como `wmake test`), compilan
`MATRIX.COM` y las utilidades (y `MATRIXLD.COM` a partir de la fase 1) y
llaman a
`powershell -NoProfile -ExecutionPolicy Bypass -File tests\ld\ldtest.ps1`
con `-Scenario`, `-Image` y `-DebugBuild` según `SCN`, `DOS622_IMG` y
`DEBUG`. El resultado queda en `target\LDTEST.TXT`; `wmake` termina con
error si algún escenario falla.

### Limitaciones de la emulación

- La temporización del teclado y de la CPU no es la de un PC/XT: el caso 10
  y la fluidez de MATRIX se confirman en el hardware real.
- `APMOFF` no sirve en un XT real; allí las pruebas son manuales.
- La disposición de la memoria (sin controladores ni otros TSR, 640 KB) es
  más favorable que en una máquina real: el bloque de guarda se revisa
  también allí con `MEM /D`.

### Hipótesis a validar

Se validan en la [fase 2](#fase-2-sonda-y-validación-de-hipótesis), salvo
H4 (fase 3) y H5 (fase 4). La columna de resultado se rellena al cerrar la
fase correspondiente.

| Id | Hipótesis | Resultado |
|----|-----------|-----------|
| H1 | `COMMAND.COM` llama a `4810h` antes de cada línea de órdenes, con y sin DOSKEY, y usa `0Ah` cuando `AX` vuelve distinto de 0. | Pendiente |
| H2 | `PAUSE`, `COPY CON`, la confirmación de `DEL *.*`, `DATE`/`TIME` y "Terminate batch job" **no** llaman a `4810h`. Si alguno lo hace, se documenta o se filtra. | Pendiente |
| H3 | Con DOSKEY, una macro deja el centinela en `búfer[2]` y un Enter vacío escribe `0Dh`. | Pendiente |
| H4 | Si `4810h` devuelve `AX=0000h` con una línea vacía, `COMMAND.COM` muestra un único prompt nuevo, con y sin DOSKEY. Si en cambio lo interpreta como macro y repite la llamada, MATRIXLD vuelve a esperar sin que se vea el prompt: es un defecto cosmético, nunca se ejecuta nada. Se resolverá tras la sonda **sin recurrir a inyectar teclas**. | Pendiente |
| H5 | El bloque de guarda impide sobrescribir el transitorio: `MATRIX` se carga por debajo de `B`. | Pendiente |

### Casos de prueba

1. Instalación con `MATRIX.COM` presente: queda residente (`MEM /C`).
2. Instalación sin `MATRIX.COM`: error, no residente.
3. Segunda instalación: error "already resident".
4. `-u` instalado: se descarga y libera memoria (`MEM /C`).
5. `-u` sin instalar: error.
6. `-u` con otro TSR enganchado después a INT 2Fh o INT 09h: error, sigue
   funcionando.
7. Parámetro inválido: sintaxis.
8. Atajo en el prompt vacío: MATRIX se ejecuta; al salir aparece un nuevo
   prompt arriba y el atajo sigue funcionando.
9. Atajo con texto a medio escribir: se ignora y la línea sigue intacta.
10. Seguridad del nuevo prompt: salir de MATRIX manteniendo pulsada una
    tecla (Enter u otra) y teclear durante la salida. Ninguna tecla aparece
    en el prompt y no se ejecuta ninguna orden.
11. Atajo durante `PAUSE`, `COPY CON` y un programa en primer plano: no lanza
    nada y la tecla llega al programa.
12. Atajo dentro de un `COMMAND.COM` secundario: no lanza nada.
13. Borrar `MATRIX.COM` y pulsar el atajo: error, autodescarga y nuevo prompt.
14. Fallo de memoria (un TSR cargado después que deje menos de 64 KB
    libres): error y autodescarga.
15. Error de autodescarga con otro TSR enganchado después: mensaje y sigue
    activo.
16. Con DOSKEY cargado antes: historial, macros y atajo funcionan.
17. Con DOSKEY cargado después: el atajo no actúa (limitación documentada) y
    `-u` informa.
18. Ctrl+C y Ctrl+Break en el prompt con MATRIXLD cargado: comportamiento
    normal de DOS.
19. Carga en memoria superior (`LH`) y descarga.
20. Coexistencia con otro TSR de teclado (por ejemplo, `KEYB SP`): sus teclas
    funcionan igual.
21. DOS anterior a 5.0: error de versión y no se instala.
22. Veinte lanzamientos seguidos: sin cuelgues y con la misma memoria libre
    que antes del primero.
23. Estado restaurado tras MATRIX: Ctrl+C, `DIR` (DTA) y las redirecciones
    funcionan, y MATRIX hereda el entorno de `COMMAND.COM`.

## Riesgos y limitaciones

- **Hipótesis sobre `COMMAND.COM` 6.22** (H1-H4): no hay código fuente
  público, así que se confirman con la sonda (fase 2) antes de cerrar la
  implementación.
- **DOSKEY debe cargarse antes** que MATRIXLD.
- **Bloque de guarda**: supone que el transitorio está en el mayor bloque
  libre (la zona alta), que es el caso normal. Con memoria muy fragmentada
  podría no cubrirlo.
- **Solo funciona con la línea vacía** y en el `COMMAND.COM` primario.
- **INT 24h propio durante MATRIX**: un error crítico de disco devolvería
  *Fail*. MATRIX no accede a disco, así que no tiene efecto práctico.
- No se contemplan Windows 3.x, DOSSHELL con el conmutador de tareas ni
  shells alternativos (4DOS).
