# 6. Limitaciones y guía de port

## Límites del análisis

1. **REA sin conexión viva**: el registro MCP estaba alineado pero las
   herramientas no aparecían en la sesión. Se usó Ghidra headless directamente.
   No se cambió ninguna configuración.
2. **REA no pudo abrir el bin como raw x86 en Windows**: su proveedor Ghidra
   acepta PE y raw 6502, no raw x86. De ahí la vía directa.
3. **Base lineal 0 asumida**: coherente con el vector de reset, pero el OS parece
   usar segmentos; por eso faltan referencias cruzadas a las tablas.
4. **Boot no analizado**: Ghidra no sigue el `jmp far` de `0xFFFF0`. Hay código
   x86 real en `0xFC000`, pero no entró en el inventario de 1.865 funciones.
5. **Sin firmware del DSP**: el binario muestra el lado de control; no se
   identificó un blob correspondiente al procesador de audio.
6. **Sin esquemas/service manual**: no hay confirmación documental del modelo
   exacto de DSP. Los nombres `RCB_FXDSP` y los puertos `0x120`/`0x122` son la
   evidencia disponible.

## Por qué se paró aquí

Seguir desensamblando funciones de control podría añadir detalle sobre cómo se
computa cada parámetro, pero **no resolvería las dos incógnitas que importan
para un port**: (a) el algoritmo sample-a-sample del DSP y (b) la identidad de
las tablas de coeficientes. Para eso harían falta otros ROMs o hardware.

## Guía para el port limpio de la parte básica

### Alcance recomendado

- Reproductor de samples con zonas en teclado y capas.
- Filtro con `Cutoff Freq`, `Resonance` y `FILTER TYPE` propios.
- Tres envolventes: `AMP`, `FILT`, `AUX`.
- LFOs 1/2 con `Rate`, `Depth`, `Delay`, `Sync` y `Re-trigger`.
- FX: reverb (4 variantes), delay/echo estéreo, chorus (6 tipos reconocibles),
  time stretch como fase posterior.
- Modwheel, pitch bend y enrutado `FX1/FX2` como parte del modelo de modulación.

### Reglas

- **Clean-room**: implementar desde el comportamiento descrito en el manual y
  las cadenas del OS; no copiar tablas, ni desensamblado, ni presets.
- **Escala**: usar Q14 (`0x4000 = 1.0`) si se quiere reflejar la escala de
  control observada, o documentar otra elección. La escala externa debe
  convertirse explícitamente en los límites del motor.
- **Arquitectura**: separar claramente "parámetro → coeficientes" de "procesado
  por sample", igual que el hardware separa x86 y DSP. Eso facilita sustituir
  el DSP propio después.
- **Verificación**: pruebas con señales sintéticas (impulso, oscilador, ruido)
  y comparación perceptiva; no comparación byte a byte con el ROM.

### Fuentes públicas útiles

- Manual del operador S5000/S6000 (platinumaudiolab).
- Índice de documentación y OS 2.14 (`sounds.martinjanus.com/files/akai_s5000/`).
- Especificación reverse-engineered del formato AKP (`burnit.co.uk/AKPspec/`).
- Review de arquitectura de Sound On Sound (Wayback Machine).

## Estado final

| Entregable | Estado |
| --- | --- |
| Directorio `DOCS/AKAI_S5000_S6000` | Creado |
| Documentación generada | 6 ficheros + README |
| Cambios en código del plugin | Ninguno |
| Cambios en configuración / git | Ninguno |
