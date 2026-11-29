# 5. Tablas / LUTs candidatas

## Región candidata

`0xEC000–0xEE000` (bloque de entropía baja, 4,109 bits/B en `0xE0000`) contiene
7.549 unidades de datos definidas por Ghidra, en su mayoría `undefined` de 1
byte. En `0xED000` aparecen grupos regulares de 4 bytes con patrón de coma fija:
pares de valores positivos y negativos que crecen de forma monótona, seguidos de
tablas de enteros pequeños. Visualmente recuerdan coeficientes o curvas, pero
**el patrón por sí solo no identifica su función**.

Hechos comprobables:

- No hay referencias de código Ghidra hacia `0xEC000–0xEE000` (`LUTREF_COUNT=0`).
- Sí hay 22 punteros de 32 bits hacia esa región en el binario. El más repetido
  es `0xEDC45`, 7 veces, en `0x6E96E`, `0x6E981`, `0x6E994`, `0x6E9A7`,
  `0x6E9BA`, `0x6E9CD`, `0x6E9E0` — espaciados 0x13 bytes, con aspecto de array
  de descriptores, no de código.
- La función identificada más cercana está a 0x1570 bytes antes y la siguiente
  a 0x20BE después; esos punteros no caen dentro de una función reconocida.
- Hay 6.169 constantes de 16 bits en `0xEC00–0xEFFF`, compatibles con
  direccionamiento segmentado (`segmento:offset`).

Interpretación: los datos pueden ser tablas del OS, tablas para el DSP, o
descriptores; **no se ha podido enlazar ninguna tabla con una rutina de filtro**.

## Otras zonas con aspecto de tabla

- `0xED000` en adelante: grupos de 32 bits y luego enteros pequeños.
- `0xF0000`: patrones de 16 bits repetidos (`0x59 0x44 0x00 0xF4 ...`), con
  aspecto de microcódigo o tabla de control.
- `0xF0B72` en adelante: nombres de sistemas de ficheros (`FAT12`, `FAT16`,
  `FAT32`, `S5000DISK-A`) y etiquetas de tipo de archivo (`AKM`, `AKP`, `WAV`,
  `MID`), es decir, tablas de strings del subsistema de disco.

No se han encontrado tablas de coseno clásicas de 256/512 entradas como las que
se usan en otros samplers; tampoco hay pruebas de una tabla de cutoff de 36 o 96
palabras.

## Decisión: no copiar

Aunque se pudiera adivinar una curva a partir de los bytes, hacerlo sería
equivalente a copiar datos del ROM. Para un port limpio:

1. Derivar las propias curvas (p. ej. `cos`, `exp2`, log de frecuencia) con
   precisión y rango documentados.
2. Verificar el resultado contra el comportamiento audible o contra
   especificaciones públicas, no contra bytes del binario.
3. Registrar la decisión en la documentación del motor, con la escala elegida.

## Estado

| Pregunta | Respuesta |
| --- | --- |
| ¿Hay tablas en la imagen? | **Sí, claramente** |
| ¿Son LUTs del filtro? | **No demostrado** |
| ¿Se pueden usar como fuente para el port? | **No**, por clean-room |
| ¿Sigue el análisis con más desensamblado? | **No**: no cambiaría la conclusión sin el DSP |
