# 2. Mapa de memoria y carga en Ghidra

## Carga

Ghidra 12.1.4 headless, sin MODIFICAR el repo:

```text
-loader BinaryLoader -loader-baseAddr 0x0
-processor x86:LE:32:default
```

Se asumió **base lineal 0**, porque el vector de reset en `0xFFFF0` contiene
un salto lejano a `0xFC00:0000`, que con esta base cae en `0xFC000`, donde hay
código x86 real. Resultado del autoanálisis: **1.865 funciones y 78.788
instrucciones**. No se encontraron instrucciones x87 (`FPU=0`).

## Distribución de código por bloque de 64 KiB

| Bloque | Funciones | Instrucciones |
| --- | ---: | ---: |
| `000000–00FFFF` | 173 | 6.328 |
| `010000–01FFFF` | 262 | 7.040 |
| `020000–02FFFF` | 299 | 12.629 |
| `030000–03FFFF` | 120 | 4.011 |
| `040000–04FFFF` | 208 | 8.018 |
| `050000–05FFFF` | 253 | 10.100 |
| `060000–06FFFF` | 126 | 6.477 |
| `070000–07FFFF` | 168 | 13.679 |
| `080000–08FFFF` | 147 | 7.006 |
| `090000–09FFFF` | 109 | 3.497 |
| `0A0000–0FFFFF` | 0 | ~3 aisladas |

Conclusión observacional: **casi todo el código reconocible está por debajo de
`0x0A0000`**. La mitad alta son tablas, cadenas de interfaz y datos; no es
código x86 reconocible en este análisis.

## Zona de arranque

- `0xFFFF0`: `EA 00 00 00 FC` → salto lejano a `0xFC00:0000` (= `0xFC000`
  con base 0).
- `0xFC000`: prólogo x86 (`mov ebp,...`, `jmp`, `call`, `ret`) y mensaje
  `Self-loading MSDOS-compatible AKAI S4000/S6000 recovery disk.`
- `0xFC080` en adelante: secuencias de E/S (`mov dx,...`, `out dx,al`), típicas
  de Initialization de hardware.
- `0xFE000`: `*Protected-Mode*`, `Jump to m...`.
- Ghidra **no creó funciones** en `0xFC000–0xFFFFF`: no sigue el salto lejano
  del vector de reset en una imagen raw. Es una limitación de la herramienta,
  no indica ausencia de código.

## Direccionamiento segmentado

Ghidra no encontró referencias automáticas del código a las tablas en
`0xEC000–0xEE000`. La explicación más probable es que el OS usa **punteros
segmento:offset** (constantes de 16 bits tipo `0xED00`), que Ghidra no convierte
en referencias planas con base 0.

Evidencia de búsqueda de bytes:

- 22 valores little-endian de 32 bits en el rango `0xEC000–0xEE000`; el más
  repetido, `0xEDC45`, aparece 7 veces en `0x6E96E`, `0x6E981`, … (bloque de
  descriptores, no dentro de función identificada).
- 6.169 valores little-endian de 16 bits en `0xEC00–0xEFFF`, con picos en
  `0xEC83`, `0xEC45`, `0xEC75`, `0xEF66`.

Esto refuerza la lectura de "datos con punteros segmentados", pero **no basta
para asignar ninguna tabla a una función concreta**.

## Consecuencia para el port

El mapa útil es: OS de control en la mitad baja, parámetros/tablas en la alta,
DSP externo detrás de puertos de E/S. No hace falta replicar el mapa de
memoria para un port limpio; solo la semántica.
