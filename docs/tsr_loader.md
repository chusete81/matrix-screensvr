# Diseño y plan de MATRIXSS.COM

**Estado:** diagnóstico de viabilidad iniciado: `MATRIXSS.COM` implementa
argumentos, ruta absoluta del protector, detección de instancia, observación
de lectores de entrada e interfaz manual de descarga por `INT 2Fh`.
Complementa el
[diseño técnico de MATRIX.COM](diseno_tecnico.md).

**Estado de entrega:** la combinación `Ctrl+Alt+F10` está habilitada
(`SS_LAUNCH_ENABLED=1`) y certificada en hardware real (8088 + CGA,
MS-DOS 6.22, COMMAND principal y Enhanced DOSKEY 2.8): `EXEC` desde el
prompt, recuperación de línea, pantalla y memoria, salidas (tecla, Esc,
Ctrl+C, Ctrl+Break), sin lanzamiento en `PAUSE`/`COPY CON`, BAT y
redirecciones. No está implementada la activación por inactividad ni la
descarga automática. `SSCHAIN.COM` comprueba que `ss_prepare()` arma el
residente según `SS_LAUNCH_ENABLED`.

**Corrección de convivencia:** la versión actual instala `INT 2Fh`,
`INT 21h` e `INT 16h`; lanza MATRIX solo desde el lector autorizado de
DOSKEY con la ventana de prompt abierta.
El intento anterior con captación de teclado y lanzamiento desde `INT 28h`
no está validado y no debe usarse en hardware.
Los servicios ajenos se encadenan mediante un salto lejano con prefijo
`CS`, sin alterar registros, segmentos ni banderas. El código y los datos
del manejador residen juntos en `_TEXT`, entre `ss_resident_start`
(`ssbeg.asm`) y `ss_resident_end`; al instalar se reubican sobre el PSP
(ver «Memoria residente»).

Debe convivir con DOSKEY mejorado y PMINIT de PicoMem: no se exige
retirarlos para instalar MATRIXSS. Si otro TSR captura después uno de sus vectores,
la descarga no rompe su cadena. La activación futura necesita validar el
lector de comandos con esos TSR presentes y respetar la lectura del BIOS,
sin leer el puerto `60h` antes de él.

Regresión focalizada: `wmake target\SSCHAIN.COM` genera una prueba de
encadenamiento con un manejador simulado. Comprueba registros de entrada
y salida, segmentos y banderas, también con `DS=ES=0` y `DF=1`.
En DOSBox-X debe escribir `PASS` en `target\SSCHAIN.TXT`; se incluye
también en `wmake test`. El ciclo instalar/detectar/descargar/reinstalar
con redirección ha terminado sin salida corrupta en el shell interno
del emulador. La prueba incluye encadenamiento de lectura DOS y de
`INT 2Fh/AX=4810h`, además de la copia del historial con segmentos ajenos.
Esto no certifica aún DOSKEY mejorado ni PMINIT reales.

### Diagnóstico de lectores de entrada

La traza de lectores y la cadena de MCB solo se incluyen en el residente
al compilar con `wmake SSDIAG=1` (macro `SS_DIAG`, unos 1,8 KB más). En
la compilación por defecto, `-d` informa de que no hay traza y muestra
solo el estado de activación y la etapa (servicios 6 y 7).

La opción provisional `-d` imprime una instantánea de las últimas 64
llamadas observadas: `INT 21h/AH=01h`, `AH=07h`, `AH=08h`,
`AH=06h` con `DL=FFh`, `AH=0Ah`, `AH=0Ch` y lectura `AH=3Fh`
con cualquier handle, además de `INT 2Fh/AX=4810h`.
La ampliación cubre el lector de caracteres de Enhanced DOSKEY y las
lecturas de `CON` abierto con un handle distinto de 0; estas últimas
no aparecían en el primer diagnóstico.
No se presupone que un DOSKEY alternativo use esa interfaz.
Cada fila contiene el contador, AX, CS:IP de retorno del llamador,
DS:DX, BX, CX y las banderas del llamador. No se copia el contenido de
los buffers ni se llama a DOS, BIOS o código C desde los observadores.
No se abre ninguna ventana de activación: estas llamadas todavía no
identifican por sí solas el prompt.

El historial es circular y el contador vuelve a cero tras 65535;
`-d` imprime las filas de más antigua a más reciente. El PSP padre que
se muestra pertenece a la instancia que consulta, no a cada evento.
Consultar no borra el historial. `-d` sin residente informa y no instala;
si el residente no ofrece la traza (compilación sin `SSDIAG` o versión
anterior), lo indica y muestra el resto del estado disponible.
La instantánea ampliada usa el servicio multiplexado 4, con respuesta
`AX=FF55h`. El servicio antiguo 2 ya no copia datos: una instancia
transitoria anterior, con buffer para 16 entradas, no puede recibir
por accidente las 64 entradas nuevas. Se debe descargar la instalación
anterior antes de instalar el nuevo ejecutable.
`-u` verifica ambos vectores antes de restaurarlos y liberar el bloque.
El shell interno de DOSBox-X puede no utilizar estos lectores en su
prompt; un historial vacío no certifica ni invalida el perfil MS-DOS real.

Secuencia de recogida en cada equipo, con DOSKEY y PMINIT cargados:

1. Descargar la versión anterior con `MATRIXSS -u`, copiar el nuevo
   ejecutable e instalar con `MATRIXSS`.
2. Desde el prompt, escribir `echo PRUEBA`, probar autocompletado/edición,
   confirmar la línea y ejecutar `MATRIXSS -d > PROMPT.TXT`.
3. Ejecutar `pause`, salir con una tecla y guardar
   `MATRIXSS -d > PAUSE.TXT`.
4. Ejecutar `copy con NUL`, escribir una línea y terminar con Ctrl+Z
   y Enter; guardar `MATRIXSS -d > COPYCON.TXT`.
5. Ejecutar `ver > DOSVER.TXT` y anotar el nombre/versión exactos del
   DOSKEY mejorado. Finalmente descargar con `MATRIXSS -u`.

Los tres historiales y la versión del DOS permitirán comparar los
puntos de llamada; no constituyen aún una prueba de `EXEC` seguro.

### Primer perfil observado: MS-DOS 6.22 español

El usuario identifica Enhanced DOSKEY 2.8 de Paul Houle y Wengier (2018),
con PMINIT de PicoMem cargado. En las primeras trazas del equipo real:

- El prompt registra `AX=4810h` desde `ACB2:02D1`, con buffer
  `ACB2:A621`. No aparece `AH=0Ah`.
- `PAUSE` añade `AX=0C08h` desde `ACB2:0642` y `AX=0C00h` desde
  `ACB2:0647`.
- La captura posterior a `COPY CON` solo añade nuevas llamadas `4810h`.
  El observador antiguo no cubría lectores de caracteres ni handles
  distintos de 0, así que esto no certifica el rechazo de `COPY CON`.

`ACB2` no se fija en configuración: corresponde a esa ejecución y puede
cambiar al recargarse la parte transitoria de COMMAND.COM. El PSP padre
de las consultas fue `11DE`; no equivale al segmento de código observado.

El fuente publicado de DOSKEY 2.8 (`dkint.asm`, `dkres.asm`) confirma que
su interfaz `4810h` llama al editor de comandos, pero también puede
devolver comandos de una macro sin esperar teclado. Su lector espera
mediante `INT 28h` y `INT 2Fh/AX=1680h`, consulta disponibilidad con
`INT 21h/AH=0Bh` y lee con `AH=08h`. Por ello, ni `4810h` por sí solo
ni cualquier `INT 28h` autorizan la activación.

Con el binario publicado de Enhanced DOSKEY 2.8 cargado antes de MATRIXSS,
DOSBox-X ha devuelto intacta una línea de prueba por `4810h`, registrado
sus lecturas `08h` y completado dos ciclos de instalación/descarga.
También se ha verificado el orden del historial tras 65 lecturas y el
rechazo de la consulta antigua sin sobrescribir su buffer. Esto valida
la observación, no el lanzamiento ni el perfil real completo.

Quedan pendientes la comparación de BAT, macros, redirección y shell
secundario y la demostración de un punto seguro para `EXEC`.

Las capturas ampliadas posteriores ya aportadas por el usuario muestran:

- Lectura de DOSKEY: `AH=08h` desde `14EF:06F1`, y segundo byte de
  teclas extendidas desde `14EF:06FA`.
- `PAUSE`: conserva los puntos de llamada `ACB2:0642` y `ACB2:0647`.
- `COPY CON`: lecturas `AH=3Fh` desde `ACB2:43DA`, handle 5 y buffer
  `2000:0000` (la segunda lectura avanza a `2000:000D`).

Esto distingue los lectores observados, pero no mide `InDOS`, error
crítico, propiedad de los bloques de memoria ni protección de la parte
transitoria de COMMAND.COM ante `EXEC`. La configuración local existente
usa el shell interno de DOSBox-X, no un arranque de MS-DOS 6.22.
Por tanto, no se habilita el lanzamiento basándose solo en esos offsets.

Conclusiones de las capturas aportadas:

- El prompt registra `4810h` desde `ACB2:02D1` con buffer `ACB2:A621`.
- `PAUSE` usa `0C08h` y `0C00h` desde `ACB2:0642h`/`ACB2:0647h`.
- `COPY CON` usa `3Fh` con handle 5 y buffer `2000:0000h`.
- Los segmentos `ACB2` y `14EF` pertenecen a partes distintas del perfil;
  el segmento absoluto del lector no debe fijarse como identidad global.

La fase 2 endurece la ventana con llamadas `0Ah`, `0Ch` y `3Fh`, que cierran
la espera antes de encadenar al lector instalado. La apertura `4810h`
conserva la comprobación de PSP y de segmentos del buffer. La activación
se habilitó tras validar `EXEC` en hardware real.

Estado de implementación:

- `4810h` abre la ventana y conserva el estado hasta el cierre por una lectura
  negativa o hasta el retorno de la activación.
- La salida de MATRIX restablece `window`, `latched` y `filter`, de modo que
  una nueva pulsación exige una nueva ventana abierta por el lector.
- Los errores confirmados `2h` y `3h` marcan el residente desactivado, sin
  confundirlos con otros errores de `EXEC`.
- `EXEC` fija `DS` y `ES` al segmento residente antes de llamar a INT 21h;
  `SSCHAIN.COM` verifica el caso de archivo inexistente con el bloque de
  ejecución preparado.

Habilitado tras la validación real descrita a continuación.

Diagnóstico de `00008` (resuelto en hardware real, `docs\tmp\ok.txt`): el
error 8 lo devolvía `EXEC`, no `ss_guard()`. Las hipótesis previas
(estrategia de asignación, `command_seg == start`) no eran la causa. En el
perfil real COMMAND (PSP `11DE`) es propietario del último MCB, que abarca
toda la memoria libre hasta `B800h` e incluye su parte transitoria
(`ACB2h`); DOS solo veía `17h` párrafos libres. Corrección en `ss_guard()`:
si el bloque que contiene la transitoria pertenece al PSP autorizado, se
marca libre temporalmente, se reserva la transitoria (`0A73h` párrafos) y se
lanza `EXEC`. Al terminar se libera la reserva, se fuerza la fusión de
bloques (`48h` con `FFFFh`) y, solo si el MCB vuelve a tener el tamaño
original, se devuelve a COMMAND; si no, se informa el error propio `83`.
Durante `EXEC` se fuerza la estrategia de asignación 0 y luego se restaura.
`MATRIXSS -d` muestra etapa, paso de la guardia, mayor bloque libre antes
y después de `EXEC` (servicio `2Fh` 7) y, con `SSDIAG=1`, la cadena de
MCB (servicios 8-10).

Resultado real: `EXEC: 0`; el usuario validó `MEM /D` tras salir, las
cuatro salidas, línea a medio escribir, `PAUSE`/`COPY CON` sin lanzamiento,
BAT y redirecciones. `SS_LAUNCH_ENABLED` pasa a `1`.

Se corrigió además la retención del entorno de instalación: se comprueba
su propietario, se libera antes de quedarse residente y se pone a cero
PSP:2Ch. También se cierran los handles estándar que los observadores
no utilizan. Los vectores solo se instalan en el último paso, tras copiar
el bloque residente, por lo que un error previo no deja ninguno cambiado.
La prueba `SSCHAIN -l` realiza cinco ciclos de instalación/descarga y
compara el mayor bloque convencional libre tras cada uno; ha terminado
con `PASS` en DOSBox-X. El final TSR puede devolver el estado DOS `0300h`
al padre, distinto de la terminación normal.

## Objetivo y alcance

`MATRIXSS.COM` será un cargador residente (TSR) para MS-DOS de 16 bits en modo
real, 8088 y CGA. Lanzará el `MATRIX.COM` existente al pulsar una combinación
de teclas, **solo mientras el intérprete autorizado esté esperando un comando
interactivo en la consola**. Al terminar MATRIX, el usuario recuperará el
prompt y podrá volver a activar el protector. `MATRIX.COM` conservará su
ejecución manual y no se integrará en el residente.

El primer perfil propuesto es MS-DOS 6.22 con su `COMMAND.COM` principal,
consola local sin redirección y vídeo estándar en modo `03h`, página 0. La
versión, la variante del intérprete y el BIOS concretos se verificarán en
la fase 0. No se presupone compatibilidad con otros DOS, shells secundarios
o alternativos, gestores de tareas ni modos de vídeo personalizados. Si no
se reconoce el perfil de instalación, se informa y no se instala. Si
falla una comprobación durante la sesión, no se toma el control.

## Interfaz y comportamiento

| Acción o situación | Resultado |
| --- | --- |
| `MATRIXSS` y `MATRIX.COM` accesible junto al cargador | Se instala una sola instancia e informa de la combinación activa. |
| `MATRIXSS` con una instancia ya presente | Informa de que ya está instalada, o de que sigue residente pero desactivada. No instala otra ni reactiva la anterior. |
| `MATRIXSS` sin `MATRIX.COM` junto al cargador | Informa de la ausencia y no deja nada residente. |
| `MATRIXSS -u` sin residente | Informa y termina sin modificar nada. |
| `MATRIXSS -u` con residente | Solicita la descarga e informa si se liberó la memoria o si no se pudo hacerlo con seguridad. No depende de que exista `MATRIX.COM`. |
| `MATRIXSS -d` | Muestra el historial provisional de lectores de entrada sin activar MATRIX ni instalar otra instancia. |
| Combinación en el prompt autorizado | Lanza MATRIX una vez; al salir restaura el prompt y vuelve a esperar. |
| Combinación fuera del prompt autorizado | No activa MATRIX, no captura la combinación y no deja trabajo pendiente. |
| Archivo o directorio confirmado como ausente al activar | Desactiva el residente inmediatamente, intenta la misma descarga que `-u` e informa tanto de la causa como del resultado. |
| Otro error de lanzamiento | Informa del error, restaura el contexto y permanece disponible para otro intento. |

Las opciones actuales son `-u` y el diagnóstico provisional `-d`;
los argumentos no admitidos se rechazan
con un mensaje de uso. Los textos, incluidos los errores, y la combinación
se centralizarán en la configuración del cargador en tiempo de compilación,
sin un fichero que leer al activar. Se propone `Ctrl+Alt+F10`, pendiente
de comprobar en teclado XT y DOSBox-X. Una pulsación aceptada se consume
una sola vez: mantener la combinación no relanza MATRIX y la repetición
de esa misma pulsación no debe hacer que termine nada más arrancar.

## Diseño técnico

### Instalación y parte residente

1. La instancia transitoria consulta la interfaz del residente antes de
   comprobar archivos. Esto permite detectar una instalación duplicada y
   efectuar `-u` incluso si el protector se ha borrado.
2. En una instalación nueva, obtiene la ruta de su propio ejecutable a
   partir de la información de lanzamiento del DOS admitido —en el perfil
   previsto, la ruta al final del entorno del proceso, referenciado por el
   PSP— y sustituye el nombre por `MATRIX.COM`. Valida y guarda la ruta
   absoluta con unidad. No hay búsqueda en `PATH`, ni recurso al directorio
   actual si la ruta no puede determinarse. Solo se admite almacenamiento
   local en esta primera versión.
3. Comprueba que el archivo es accesible, identifica el intérprete
   autorizado y prepara una interfaz multiplexada (`INT 2Fh` como
   candidato) con identificador disponible, firma propia y versión.
   Cierra los recursos innecesarios y conserva solo código, datos, pila y
   buffers residentes. Se propone un único bloque persistente, terminado
   con `INT 21h/AH=31h`. Si algo falla antes de completar la instalación,
   restaura los vectores que haya cambiado.

La parte transitoria podrá usar C89; las entradas de interrupción, el
cambio de pila y la salida de descarga necesitarán rutinas 8086/8088.
El mapa del enlace deberá demostrar qué queda dentro del bloque y que
ninguna ruta residente llama a código que ya se liberó.

### Memoria residente

Antes se retenía todo desde el PSP hasta `ss_resident_end` (unos
15,7 KB), incluidos el arranque de C, `ssmain.c`, una copia de pantalla de
4.000 bytes, una pila de 3 KB y la traza. Ahora se retienen 4.448 bytes
(278 párrafos) en la compilación por defecto y unos 6,3 KB con `SSDIAG=1`:

- **Reubicación.** El enlace ordena `ssmain`, `ssbeg`, `ssrun` y `ssstub`.
  `ss_go_resident()` (fuera del bloque) copia
  `[ss_resident_start & FFF0h, ss_resident_end)` sobre `PSP:0100h` y usa
  `CS = PSP + 10h - inicio/16`, de modo que todos los desplazamientos
  del bloque se conservan. Con interrupciones inhibidas instala
  `INT 2Fh`, `21h` y `16h` con ese segmento y termina con
  `INT 21h/AX=3100h`. El código residente no llama a la biblioteca ni a
  `ssmain.c`; `ssrun.c` no tiene datos fuera de `_TEXT`.
- **PSP y segmento de código separados.** `ss_run_state.psp` guarda el PSP
  real, usado para seleccionar el proceso, la DTA (`PSP:80h`), la tabla
  de handles y los FCB de `EXEC`. La detección (servicio 0) devuelve en
  `DX` el segmento de los manejadores y en `BX` el PSP que libera `-u`.
- **Pantalla temporal.** Las 2.000 celdas se copian en un bloque DOS de
  250 párrafos reservado con primer ajuste **después** de la guardia (para
  no ocupar la parte transitoria de COMMAND) y propiedad del PSP de
  MATRIXSS. Se restaura y libera justo tras `EXEC`, antes de la fusión
  que comprueba el MCB de COMMAND. Si no hay memoria, no se lanza MATRIX
  y se informa del error DOS 8 sin tocar la pantalla.
- **Pila privada** de 1.024 bytes (`SS_STACK_BYTES` en `ssstub.asm`).
- **Diagnóstico opcional** con `SSDIAG=1` (ver arriba).

Los desplazamientos de `struct ss_run_state` usados en ensamblador están
definidos como `ST_*` en `ssstub.asm` y se comprueban con `offsetof` en
`ssrun.c`.

### Detección del prompt y teclado

Un PSP identifica el contexto de proceso de DOS, no lo que está haciendo
ese proceso. El PSP del intérprete también puede estar activo durante
`PAUSE`, un BAT o un comando interno. Tampoco `InDOS` ni `INT 28h` indican
por sí solos que el prompt esté disponible.

La vía a prototipar es observar la llamada de entrada de línea del
intérprete (`INT 21h/AH=0Ah`, si se confirma en el perfil). Se abre una
ventana de activación solo para el **PSP y el punto de llamada del lector de
comandos interactivo verificados**, con consola real y sin redirección.
Hay que identificar el punto de llamada aunque la parte transitoria del
intérprete se recargue; no basta con guardar una dirección absoluta de
una sesión. La ventana se cierra tanto al devolver la línea como al
abortar la lectura.

El manejador de teclado no ejecuta código DOS: encadena al BIOS, filtra
solo la combinación reconocida y asocia como máximo una solicitud a esa
ventana. En un XT se probará `INT 09h` observando la entrada recién
producida por el BIOS, sin arrebatarle la lectura del teclado ni eliminar
otras entradas del búfer. No se presupone `INT 15h/AH=4Fh`, propio de
BIOS posteriores. Ya fuera del IRQ, se comprueba que la solicitud aún
pertenece a la misma espera, que no hay teclas ajenas pendientes de esa
espera, que DOS admite la operación y que el vídeo sigue en el modo
admitido. Si alguna comprobación falla, la solicitud expira en ese momento
o al cerrar la ventana; nunca pasa a la siguiente.

### Lanzamiento y vuelta al prompt

- `EXEC` (`INT 21h/AX=4B00h`) cargará la **ruta guardada** como programa
  hijo, sin pasar por el parser de `COMMAND.COM` ni inyectar comandos en
  el teclado. Se contemplarán una pila propia, parámetros de `EXEC` y
  entorno válidos, y el guardado y restauración del PSP, la DTA y el
  estado DOS que se toque. No se cambiará de unidad ni de directorio.
- Se evaluará `INT 28h` como oportunidad de despacho dentro de la espera
  ya identificada, nunca como autorización genérica. Hay que comprobar
  `InDOS`, el estado de error crítico y todas las llamadas DOS que hace
  el hijo, incluidas las de arranque y cierre de Open Watcom. Además, hay
  que demostrar que `EXEC` no pisa el código, el búfer de entrada ni la
  pila a los que volverá `COMMAND.COM`: su parte transitoria puede
  ocupar memoria que DOS considera disponible. **Si no se demuestra un
  punto seguro, no se habilita el lanzamiento en ese perfil.**
- Antes del primer cambio de vídeo se guardan las 2.000 celdas visibles
  (carácter y atributo), la posición y forma del cursor y la página
  activa. Al volver, el cargador recompone el modo admitido y restaura
  esa imagen y el cursor. El editor de línea de DOS debe conservar su
  propio estado: copiar la pantalla no recupera por sí solo un comando
  a medio escribir. Se comprobará que se puede continuar editando y
  ejecutar exactamente la línea que el usuario confirme.
- Durante la activación y la vuelta se bloquea una segunda solicitud.
  La salida de MATRIX, incluida la salida gradual, devuelve al residente
  a espera tras restaurar el contexto. Se comprobarán también Esc,
  Ctrl+C y Ctrl+Break. El registro de un fallo no debe usar E/S desde
  el IRQ ni llamadas de consola prohibidas durante `INT 28h`; el aviso
  se dará por una vía probada que no rompa el prompt ni su línea en curso.
- La comprobación al activar no sustituye el tratamiento del resultado de
  `EXEC`: el archivo puede desaparecer entre ambas operaciones. Solo una
  ausencia confirmada activa la descarga; unidad no disponible, error
  crítico, acceso denegado, formato inválido y falta de memoria reciben
  sus propios diagnósticos. Una prueba de disco no debe abrir un diálogo
  de error crítico de DOS en mitad del prompt.

### Descarga manual y automática

Las dos vías comparten la política. La descarga desarma nuevas
activaciones y verifica, antes de tocar ningún vector, que no se vaya a
romper ninguna cadena. En la primera versión se requiere que todos los
vectores instalados sigan apuntando a los manejadores propios; si uno fue
capturado después, **no se fuerza su retirada**. Se conserva la interfaz de
control para que `-u` pueda reintentarse después de retirar el otro TSR.
Se distingue «descargado» (vectores restaurados y bloque liberado) de
«desactivado, pero aún residente» (sin nuevas activaciones).

Con `-u`, la nueva instancia transitoria obtiene los datos de descarga,
sale del servicio residente y, ya desde su propio código y pila, restaura
los vectores y libera el bloque. El compromiso de descarga no se inicia
con una activación en curso. Las comprobaciones y el cambio de estado
deben impedir una entrada nueva entre validar y desenganchar.

Si falta `MATRIX.COM`, no hay una segunda instancia disponible por
defecto. La vía automática requiere una salida transitoria fuera del
bloque residente: al liberarlo, ni el código, ni la pila, ni las direcciones
de retorno, ni los datos todavía necesarios para informar pueden depender
del bloque liberado. Se prototipará esa salida y se comprobará que su
memoria temporal también se recupera. Si no hay un camino seguro en ese
momento, queda desactivado e informa de que sigue residente y de que se
puede reintentar con `-u`. No se inyectará un comando de descarga en la
línea del usuario. Demostrar la descarga automática con las cadenas libres
es requisito de entrega, no una mejora opcional.

## Plan por fases

### 0. Probar la viabilidad en el DOS objetivo

Arrancar la versión real de MS-DOS en DOSBox-X y dejar identificado el
`COMMAND.COM` de referencia. Trazar las lecturas de entrada desde el prompt,
los comandos internos, los BAT y los programas externos. Probar el punto
de despacho con un hijo mínimo y con el `MATRIX.COM` actual; medir la
ocupación de la parte transitoria del intérprete frente a las reservas de
`EXEC`, también con poca memoria. Verificar que se conservan la línea en
curso y el estado DOS al regresar. Probar también con un residente
mínimo la salida de descarga fuera de su bloque, antes de acoplarla al
lanzador real.

**Criterio de paso:** distinguir el prompt de los casos negativos y
demostrar un lanzamiento y retorno seguros, así como una descarga
automática mínima sin fuga de memoria. Si no se puede certificar uno de
los dos mecanismos, revisar el diseño antes de acoplarlo al residente;
no sustituir la detección del prompt por un temporizador.

### 1. Instalación, ruta y descarga manual

Construir `target\MATRIXSS.COM` por separado con Open Watcom, sin cambiar
`MATRIX.COM`. Incorporar el analizador de argumentos, la tabla de mensajes,
la ruta absoluta, la detección de instancia y la descarga manual. Reservar
solo lo necesario y comprobar el mapa del enlace.

**Criterio de paso:** probar instalación desde otra unidad o directorio y
mediante `PATH`, presencia de un `MATRIX.COM` señuelo en el directorio
actual, instalación duplicada, archivo ausente y `-u` con y sin residente.
Tras ciclos de instalación y descarga, comparar los vectores y la memoria
convencional libre con la línea base.

### 2. Detección del prompt y captación de la combinación

Implementar el filtro confirmado en la fase 0, aún sin lanzar MATRIX.
Instrumentar aceptación y rechazo con contadores de diagnóstico fuera de
la ruta de salida de producción.

**Criterio de paso:** una solicitud por gesto en el prompt y ninguna
solicitud diferida al regresar de un BAT (incluido `PAUSE`), `COPY CON`,
una sesión redirigida, un shell secundario o un programa de prueba que
espere con BIOS o con DOS. Confirmar que la combinación no se consume
fuera del contexto autorizado y que el resto del teclado sigue intacto.

### 3. Lanzamiento real y recuperación del prompt

Integrar `EXEC`, el aislamiento del estado DOS y la copia de pantalla.
Comprobar tanto una salida normal como el fallo de `EXEC` y la salida por
las teclas que afectan a los manejadores de MATRIX.

**Criterio de paso:** repetir activaciones sin perder memoria ni alterar
el directorio, la pantalla, el cursor o la edición de comandos. Verificar
con una línea a medio escribir y una edición posterior, no solo con un
prompt vacío. Mantener la combinación pulsada no cierra ni relanza MATRIX.

### 4. Desaparición del ejecutable y descarga automática

Integrar el desmontaje automático, la salida fuera del bloque y los
mensajes. Forzar una pérdida del archivo entre la comprobación y `EXEC`,
además de borrarlo o moverlo después de instalar el TSR.

**Criterio de paso:** con cadenas libres, el residente desaparece y
`MATRIXSS -u` informa después de que ya no está instalado. Con un TSR de
prueba que capture uno de sus vectores, ambas vías dejan las cadenas
intactas, informan de que sigue residente y permiten reintentar con `-u`.
Los demás errores de `EXEC` no se confunden con un archivo desaparecido.

### 5. Regresión y validación en hardware

Conservar `wmake test` para la regresión de `MATRIX.COM`. Ejecutar la
matriz del cargador en DOSBox-X arrancando el MS-DOS objetivo, no solo
con el shell interno del emulador. Repetir en 8088/CGA real los casos
de teclado XT, restauración de pantalla, activaciones repetidas y las dos
vías de descarga. Documentar el perfil probado, el coste medido en memoria
y los límites de convivencia con otros TSR antes de distribuir.

## Referencias

- [Enhanced DOSKEY 2.8: página del autor y paquete con fuentes](http://www.paulhoule.com/doskey/index.php).
- [Ralf Brown's Interrupt List: DOS Idle Interrupt (`INT 28h`)](https://www.ctyme.com/intr/rb-4122.htm).
- [Microsoft Knowledge Base: recarga de la parte transitoria de COMMAND.COM](https://msarchive.pcjs.org/kb/Q60967/).
