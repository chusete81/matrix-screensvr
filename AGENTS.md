# AGENTS.md

Guía rápida para agentes de IA que trabajen en este repositorio (matrix-screensvr, un protector de pantalla estilo Matrix)

## Contexto

- Programa en C para **MS-DOS de 16 bits** (modo real), CPU **8088** y
  adaptador **CGA**, modo texto 80x25. Ejecutable `.COM`.
- La especificación completa y vigente está en `docs\diseno_tecnico.md`.
  Léela antes de cambiar código y mantenla actualizada con cada decisión.
- Fase actual: fase 6 completada; animación integrada y validada en DOSBox-X.
  La salida deja pantalla limpia y cursor visible; Ctrl+C/Ctrl+Break y\n  hardware CGA/8088 real validados por el usuario (salida limpia).
- Iteración 2: controles de densidad, frecuencia, color y lluvia ON/OFF
  implementados; arriba/abajo ajustan la densidad con
  saturación (1-200, paso 5) y `+` / `-` la frecuencia (1-18 Hz, paso 1),
  sin reiniciar el temporizador. `c`/`C` ciclan el color de nuevas gotas
  (cada gota conserva el suyo y deriva el rastro restando `0x08`).
  Espacio alterna creación ON/OFF sin detener gotas; `r`/`R` restablece
  densidad, frecuencia, color y lluvia ON sin alterar gotas existentes;
  cualquier otra tecla sale.
  Plan en `docs\plan2.md`. Builds limpios normal/depuración y pruebas de
  gotas/despacho/temporizador con `PASS` en DOSBox-X; pruebas interactivas
  de todos los controles pendientes.
- Optimización de rendimiento: plan en `docs\plan_optimizacion.md`. Punto 1
  (generador xorshift de 16 bits sin `rand()` ni división) implementado y
  validado en DOSBox-X; pendiente de prueba en el 8088 real. Punto 4
  (tabla de filas y escritura de celda de 16 bits en `video_put`) medido con
  `wmake bench`: 69 → 57 ticks; pendiente de prueba en el 8088 real.
- Lanzador residente `MATRIXLD.COM` (TSR, Ctrl+Shift+F10 en el prompt):
  diseño en `docs\diseno_matrixld.md`; fuente `src\matrixld.asm` (WASM).
  Plan en 7 fases verificables (0: infraestructura de pruebas ... 6:
  hardware real) y estrategia de pruebas en el mismo documento. Se prueba
  arrancando el disquete MS-DOS 6.22 `D:\Dropbox\Utilidades\Dos6.22.img`
  (copia; el original no se modifica) en DOSBox-X, con disco de datos
  `IMGMAKE`, teclas por `keybd_event` y cierre por APM (el shell interno de
  DOSBox-X no es `COMMAND.COM`). Fase 0 completada: `tests\ld\` (driver
  `ldtest.ps1`, perfiles, `ldmapper.map` imprescindible para que llegue
  Ctrl+Shift+F10, utilidades `APMOFF`/`SCRDUMP`/`KEYMON`) y `wmake ldtest`
  con `PASS` en `F0SMOKE` y `F0KEYS`. Fase 1 completada: instalación,
  comprobación multiplex (INT 2Fh, firma `MATRIXLD`) y descarga `-u`;
  residente mínimo de 464 bytes (INT 09h solo encadena, `4810h` aún no se
  atiende); escenarios `F1INST`, `F1NOMTX`, `F1HOOK`, `F1LH` (perfil 386) y
  `F1VER` (shell interno) con `PASS`. No usar teclado ni ratón mientras
  corre un escenario interactivo.

## Convenciones

- Identificadores en **inglés**; comentarios y documentación en **español**.
- C89 (declaraciones al principio del bloque, sin `//`).
- Nombres de fichero 8.3.
- Nada de instrucciones posteriores al 8086/8088 ni de dependencias de
  EGA/VGA. Evitar coma flotante y aritmética de 32 bits en bucles críticos.
- Parámetros configurables centralizados en `src\config.h` y documentados.
- Acceso al hardware aislado por módulos: vídeo (`video.c`), temporizador
  (`timer.c`), teclado (`keyboard.c`), aleatorio (`rng.c`).

## Estructura

```
src\       solo código fuente; nunca generar ficheros aquí
target\    salida del build (obj, map, MATRIX.COM); en .gitignore
docs\      diseño técnico
makefile   wmake
dosbox.conf perfil de pruebas de DOSBox-X
```

## Build

Open Watcom 1.9 está en el `PATH` (`wcc`, `wlink`, `wmake`).

```
wmake            # target\MATRIX.COM
wmake DEBUG=1    # depuración
wmake clean
```

Opciones de compilación: `-0 -ms -bt=dos -s -zq` más optimización para
velocidad. Enlace con `wlink system com`.

## Pruebas

- DOSBox-X en `C:\DOSBox-X\dosbox-x.exe` (**no** está en el `PATH`).
- Perfil: `machine=cga`, `cputype=8086`, `cycles=fixed 240`.
- `wmake run` compila y lanza el programa en DOSBox-X.
- Validado: builds normal/depuración, limpieza, pruebas lógicas (`PASS`),
  lluvia visible, salida con tecla normal, pantalla limpia/cursor visible y
  cierre de DOSBox-X.
- Validado por el usuario en hardware real (8088 + CGA): funcionamiento y\n  salida limpia con Ctrl+C/Ctrl+Break. Con cierta densidad/frecuencia la\n  animación se atasca levemente en el 8088 real.
- Para pruebas automatizadas puede usarse el agente `dosbox-x-tester`.
