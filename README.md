# matrix-screensvr

Protector de pantalla estilo *Matrix* para MS-DOS en modo texto: símbolos
ASCII caen por la pantalla como gotas de lluvia verde.

> **Estado:** fase 6 completada. La animación se ha validado en DOSBox-X;
> consulta las limitaciones de las pruebas más abajo.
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
- Se ejecuta indefinidamente hasta que se pulsa una tecla.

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
wmake test       # pruebas de lógica de la fase 4 en DOSBox-X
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

Pulsa cualquier tecla para salir. La pantalla se borra al terminar.

## Validación

Se verificaron los builds optimizado y de depuración, `wmake clean`, las
pruebas lógicas (`PASS`) y `wmake run`: la lluvia se ve, una tecla normal
devuelve el control al intérprete de DOS, la pantalla queda limpia con el
cursor visible y DOSBox-X se cierra. Ctrl+C/Ctrl+Break no se probaron por
separado y no se ha validado en hardware CGA real.

## Configuración

Los parámetros se ajustan en el código fuente (`src\config.h` y las
variables de estado) y requieren recompilar:

| Parámetro | Valor inicial | Descripción |
|-----------|---------------|-------------|
| `DENSITY` | 50 | Número objetivo de gotas simultáneas (1-100) |
| `TICK_HZ` | 8 | Frecuencia de animación en Hz (1-18) |
| `head_color` | `0x0A` | Atributo de la cabeza (verde intenso) |
| `trail_color` | `0x02` | Atributo del rastro (verde) |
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
