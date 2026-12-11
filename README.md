# matrix-screensvr

Protector de pantalla estilo *Matrix* para MS-DOS en modo texto: símbolos
ASCII caen por la pantalla como gotas de lluvia verde.

> **Estado:** fase 6 completada. La animación se ha validado en DOSBox-X;
> consulta las limitaciones de las pruebas más abajo.
> Iteración 2: fase 1 implementada (densidad con flechas arriba/abajo).
> La especificación está en
> [`docs/diseno_tecnico.md`](docs/diseno_tecnico.md).

## Características previstas

- Modo texto CGA 80x25, fondo negro, dos intensidades de verde (cabeza y
  rastro de cada gota).
- Gotas con velocidad y longitud de rastro aleatorias.
- Densidad (número de gotas simultáneas) y frecuencia de animación
  configurables.
- Pensado para un IBM PC con CPU 8088 y CGA: escritura directa en la memoria
  de vídeo y temporización basada en el reloj del BIOS.
- Ejecutable `.COM` pequeño.
- Se ejecuta indefinidamente hasta pulsar una tecla distinta de arriba/abajo.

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
wmake test       # pruebas de gotas y controles en DOSBox-X
wmake run        # compila y ejecuta en DOSBox-X
wmake clean      # elimina target\
```

Todo lo generado (objetos, mapa de enlazado y ejecutable) se guarda en
`target\`, que está excluido de git. El directorio `src\` solo contiene
código fuente.

## Uso

```
MATRIX
```

Usa arriba/abajo para subir/bajar la densidad en pasos de 5, entre 1 y 100
(inicial: 50). Los límites saturan y las gotas existentes terminan su
recorrido normalmente. Se acepta la repetición automática del teclado.
Pulsa cualquier otra tecla para salir. La pantalla se borra al terminar.

### Controles planificados (iteración 2)

Solo arriba/abajo está implementado. Los controles de frecuencia, color y
espacio siguen pendientes y actualmente provocan la salida.

| Tecla | Comportamiento previsto |
|-------|-------------------------|
| Arriba / abajo | Subir / bajar densidad de 5 en 5, saturando entre 1 y 100, sin eliminar gotas existentes |
| `+` / `-` | Subir / bajar frecuencia de 1 en 1 Hz, saturando entre 1 y 18 Hz |
| `c` / `C` | Cambiar el color de nuevas gotas: verde, cian, rojo, magenta, amarillo, blanco, azul y vuelta al verde |
| Espacio | Alternar lluvia ON/OFF (ON inicial); OFF impide crear gotas, pero las existentes siguen cayendo |
| Cualquier otra | Salir con limpieza normal, incluidos Esc, Ctrl+C y Ctrl+Break |

Las cabezas usarán colores brillantes y el rastro se calculará restando
`0x08` al atributo de su cabeza. Cada gota conservará su color de nacimiento.
Los controles seguirán funcionando en OFF y sus ajustes se conservarán al
volver a ON.

Requisitos detallados en `docs\diseno_tecnico.md` y plan por funcionalidad
en [`docs/plan2.md`](docs/plan2.md).

## Validación

Se verificaron los builds optimizado y de depuración, `wmake clean`, las
pruebas lógicas (`PASS`) y `wmake run`: la lluvia se ve, una tecla normal
devuelve el control al intérprete de DOS, la pantalla queda limpia con el
cursor visible y DOSBox-X se cierra. Ctrl+C/Ctrl+Break no se probaron por
separado y no se ha validado en hardware CGA real.

La fase 1 de la iteración 2 tiene builds limpios optimizado y de depuración
y pruebas lógicas de gotas y despacho de controles con `PASS` en DOSBox-X.
La comprobación interactiva de flechas sigue pendiente.

## Configuración

Los valores iniciales y constantes se ajustan en `src\config.h` y requieren
recompilar. La densidad también puede cambiarse durante la ejecución:

| Parámetro | Valor inicial | Descripción |
|-----------|---------------|-------------|
| `DENSITY` | 50 | Número objetivo de gotas simultáneas (1-100) |
| `DENSITY_MIN` / `DENSITY_MAX` | 1 / 100 | Límites de densidad |
| `DENSITY_STEP` | 5 | Paso de ajuste con arriba/abajo |
| `TICK_HZ` | 8 | Frecuencia de animación en Hz (1-18) |
| `HEAD_COLOR` | `0x0A` | Atributo de la cabeza (verde intenso) |
| `TRAIL_COLOR` | `0x02` | Atributo del rastro (verde); en la iteración 2 se derivará de la cabeza |
| `DENSITY_TOLERANCE_PCT` | 10 | Exceso permitido sobre la densidad (%) |
| `SPEED_MIN_PCT` | 50 | Velocidad mínima de una gota (% de la máxima) |
| `TRAIL_MIN` / `TRAIL_MAX` | 3 / 25 | Longitud del rastro (filas, sin la cabeza) |
| `CGA_NO_SNOW` | 0 | 1 = esperar al retrazado para evitar "nieve" en CGA real |

### Cambiar los símbolos

Los caracteres que caen están en el array `symbols`, acompañado de la
variable `symbol_count` con su número de elementos. Inicialmente contiene los
94 caracteres ASCII imprimibles del 33 (`!`) al 126 (`~`).

Para cambiarlos, elimina o añade elementos en `symbols` y actualiza
`symbol_count` con el número **exacto** de elementos. Un valor mayor provoca
accesos fuera del array; uno menor deja símbolos sin usar. No incluyas el
espacio: se usa para borrar el final del rastro.

## Estructura

```
src\      código fuente (C, Open Watcom)
docs\     documentación de diseño
target\   salida del build (generado)
```
