# 3. Evidencia de DSP y cálculo de coeficientes

Esta es la parte más concluyente del análisis. Muestra **cómo el x86 prepara
parámetros para un DSP**, no cómo suena el DSP.

## Escritura en puertos de DSP

Dos funciones identificadas actúan como helpers de escritura:

- `FUN_000650B5`: escribe `out(0x122, índice)` y después `out(0x120, valor)`.
- `FUN_000650E7`: escribe `out(0x122, índice + offset)` y `out(0x120, valor)`.

Patrón clásico de **puerto de índice + puerto de datos** (`0x122` / `0x120`).
Escribir una lista de coeficientes consiste en seleccionar un registro con el
índice y mandar el valor de 16 bits al puerto de datos.

No se copia aquí el desensamblado; solo se registran las direcciones y el
comportamiento observado.

## Cálculo de coeficientes en el x86

`FUN_0001D756` (663 bytes, 15 multiplicaciones):

- Lee bytes de un bloque de parámetros.
- Convierte porcentajes y posiciones a valores de 16 bits.
- Ejecuta dos bucles que llaman repetidamente a `FUN_000650E7` con índices
  crecientes (`0x0C`, `0x10`, `0x18`, …) y valores dependientes de multiplicaciones.
- Usa desplazamientos y divisiones para mantener escala fija.

Lectura: **el x86 computa coeficientes y los carga en el DSP**. Es coherente con
la arquitectura típica de sampler de los 90: CPU de control + DSP de voz/FX.

## Escala interna observada

`FUN_0007C525` (1.528 bytes, 14 multiplicaciones):

- Lee un bloque de parámetros por bytes (`pbVar3[...]`).
- Convierte campos `0..100` a `<< 14` / `100`, es decir **Q14 con `0x4000 = 1.0`**.
- Satura a `0..0x4000` para niveles y a `0..100` para porcentajes.
- Calcula campos separados para izquierda/derecha y escribe resultados en un
  bloque de estado de voz (offsets `0x1E1`, `0x1E9`, `0x1ED`, `0x1F9`, `0x220`,
  `0x22F`, `0x233`, `0x237`, `0x23B`, …).

Esto da una semántica utilizable para el port: los parámetros de usuario son
porcentajes o desplazamientos en bytes, y la representación interna de control
es Q14. **No implica que el filtro del DSP use exactamente Q14**; solo que el
lado de control lo hace.

## Conteo global de aritmética

Sobre las 1.865 funciones identificadas:

| Operación | Total |
| --- | ---: |
| Multiplicaciones (`MUL`/`IMUL`) | 358 |
| Desplazamientos (`SHL`/`SHR`/`SAR`) | 792 |
| E/S (`IN`/`OUT`) | 309 |
| x87 (`FADD`/`FMUL`/`FSUB`) | 0 |

Concentración de multiplicaciones en dos franjas: `0x1D000–0x2D000` y
`0x7A000–0x82FFF`. No aparece código de coma flotante: todo escoma fija.

## Veredicto

| Pregunta | Respuesta |
| --- | --- |
| ¿Está en el bin la lógica que interpreta parámetros de filtro/envolvente/FX? | **Sí** |
| ¿Está en el bin la rutina que calcula y sube coeficientes al DSP? | **Sí** |
| ¿Está en el bin el bucle sample-a-sample del filtro/efecto? | **No demostrado**; muy probablemente en el DSP externo |
| ¿Es posible un port bit-exacto solo con este bin? | **No** |
| ¿Es posible un port limpio por comportamiento? | **Sí** |

Esta es la línea a partir de la cual se detuvo el desensamblado profundo: seguir
bajando no cambiaría la conclusión arquitectónica sin el firmware del DSP o el
hardware.
