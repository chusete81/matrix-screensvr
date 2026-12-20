# Diseño Técnico de MATRIXLD (Matrix Loader)

Estado: **análisis cerrado, pendiente de implementación**. Este documento
recoge los requisitos, las decisiones tomadas con el usuario, el diseño
propuesto y las hipótesis que hay que validar empíricamente antes de dar el
diseño por definitivo (ver [Fase 0](#fase-0-sonda-y-validación-de-hipótesis)).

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
| Entorno de pruebas | Imagen de disco con **MS-DOS 6.22** arrancada en DOSBox-X (ruta pendiente de localizar). |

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

Ambas afirmaciones se validan en la [Fase 0](#fase-0-sonda-y-validación-de-hipótesis).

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
datos, y una pila de 512 bytes).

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

Esta distinción es una hipótesis (H3) que se valida en la Fase 0. Si resulta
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

- `makefile`: nueva regla para `$(TARGET_DIR)\MATRIXLD.COM`, con
  `wasm -0 -ms -bt=dos -zq` y `wlink system com`, con mapa en
  `target\MATRIXLD.MAP`. `wmake` genera `MATRIX.COM` y `MATRIXLD.COM`, y
  copia ambos a `COPY_DIRS`.
- `wmake DEBUG=1` añade el registro de la Fase 0.
- Fuente con `org 100h`; solo instrucciones 8086 (`-0`); sin `push`
  inmediato ni desplazamientos con inmediato mayor que 1.

## Pruebas

El shell interno de DOSBox-X **no es** `COMMAND.COM` (no llama a
`INT 2Fh AX=4810h`), así que MATRIXLD no se puede validar con el perfil
`dosbox.conf` actual. Se arranca una imagen de MS-DOS 6.22 en DOSBox-X
(`imgmount` + `boot`, con `machine=cga` y `cputype=8086`). Los ficheros se
copian a la imagen antes de arrancarla, porque tras `boot` no se ven las
carpetas montadas del anfitrión. **Pendiente:** localizar la imagen y anotar
su ruta y tipo (disquete o disco duro) en este documento y en
`AGENTS.md`. La validación final se hace en el 8088 + CGA real.

### Fase 0: sonda y validación de hipótesis

Con `wmake DEBUG=1`, el residente registra en un anillo de 32 eventos cada
llamada `4810h` (entrada: PSP, padre, nombre MCB, consola, decisión; salida:
`AX`, longitud, `búfer[2]`), además de las detecciones del atajo y los
resultados de EXEC y descarga. `MATRIXLD -d` (solo en depuración) vuelca el
anillo. Hipótesis a confirmar en MS-DOS 6.22:

| Id | Hipótesis |
|----|-----------|
| H1 | `COMMAND.COM` llama a `4810h` antes de cada línea de órdenes, con y sin DOSKEY, y usa `0Ah` cuando `AX` vuelve distinto de 0. |
| H2 | `PAUSE`, `COPY CON`, la confirmación de `DEL *.*`, `DATE`/`TIME` y "Terminate batch job" **no** llaman a `4810h`. Si alguno lo hace, se documenta o se filtra. |
| H3 | Con DOSKEY, una macro deja el centinela en `búfer[2]` y un Enter vacío escribe `0Dh`. |
| H4 | Si `4810h` devuelve `AX=0000h` con una línea vacía, `COMMAND.COM` muestra un único prompt nuevo, con y sin DOSKEY. Si en cambio lo interpreta como macro y repite la llamada, MATRIXLD vuelve a esperar sin que se vea el prompt: es un defecto cosmético, nunca se ejecuta nada. Se resolverá tras la sonda **sin recurrir a inyectar teclas**. |
| H5 | El bloque de guarda impide sobrescribir el transitorio: `MATRIX` se carga por debajo de `B` (comprobar con `MEM /D` desde un hijo o en el registro). |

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
14. Fallo de memoria (por ejemplo, con un programa que reserve memoria y
    abra un shell): error y autodescarga.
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

## Riesgos y limitaciones

- **Hipótesis sobre `COMMAND.COM` 6.22** (H1-H4): no hay código fuente
  público, así que se confirman con la sonda antes de cerrar la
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
