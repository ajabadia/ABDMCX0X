# 10 — Curvas, escala Q14 y equivalencia (Fase 0/0.5)

Este documento cierra la Fase 0 y define la Fase 0.5 del port. **No contiene
ningún valor leído de la ROM**: las curvas son fórmulas propias, elegidas antes
de mirar el binario, y el oráculo usado para validarlas es una referencia
matemática independiente escrita en el arnés de tests.

El único punto de ajuste en código es
`ABDShared/Code/SynthEngines/AkaiS56/AkaiS56Curves.h/.cpp`. El contrato
`ABDShared/Contracts/akai_s5000_parameter_spec.json` declara la forma, la
unidad, la tolerancia y si cada parámetro está medido. Ningún otro módulo del
motor debe repetir estas conversiones.

## Escala interna

El OS de control usa Q14 con `0x4000 = 1.0` (16384). El port conserva esa
escala como representación de parámetro, no como prueba de bit-exactitud:

```
x = q14 / 16384          q14 = round(x * 16384)
```

El valor `x` es siempre el parámetro normalizado en `[0,1]`. Una curva lo
convierte al dominio físico (Hz, s, cents, semitonos, frames). Las curvas
bipolares interpretan `x = 0.5` como el cero físico.

### Porcentaje de panel → Q14

| Panel % | normalizado | Q14 |
| ---: | ---: | ---: |
| 0 | 0.0000 | 0 |
| 1 | 0.0100 | 164 |
| 10 | 0.1000 | 1638 |
| 25 | 0.2500 | 4096 |
| 50 | 0.5000 | 8192 |
| 70 | 0.7000 | 11469 |
| 75 | 0.7500 | 12288 |
| 90 | 0.9000 | 14746 |
| 99 | 0.9900 | 16220 |
| 100 | 1.0000 | 16384 |

### Byte MIDI de 7 bits → Q14

Un byte **unipolar** (`0..127`) cubre todo el rango con `127 = 1.0`:

| Byte | Q14 unipolar | Uso típico |
| ---: | ---: | --- |
| 0 | 0 | mínimo |
| 1 | 129 | primer paso |
| 32 | 4128 | ~25 % |
| 64 | 8257 | ~50 % (no es el centro exacto) |
| 96 | 12385 | ~75 % |
| 126 | 16255 | penúltimo paso |
| 127 | 16384 | máximo |

Un byte **bipolar** (`0..127`, centro `64`) se mapea primero a `[-1,+1]` con
`(byte - 64) / 63`, se recorta al rango y después se lleva a `[0,1]`:

| Byte | bipolar | Q14 bipolar |
| ---: | ---: | ---: |
| 0 | -1 | 0 |
| 1 | -1 (recortado) | 0 |
| 32 | -0.5079 | 4031 |
| 64 | 0 | 8192 |
| 96 | +0.5079 | 12353 |
| 126 | +0.9841 | 16254 |
| 127 | +1 | 16384 |

**Regla del centro:** `byte 64` es el cero exacto en bipolar. Convertirlo con
`64/127` daría `8257` y desplazaría el centro 65 unidades (0.4 %). Está corregido
en `bipolarWireByteToQ14()` y cubierto por un test.

## Curvas derivadas

| Curva | Unidad | Rango | Ley | Tolerancia declarada | Medida |
| --- | --- | --- | --- | --- | --- |
| `cutoffFreq` | Hz | 20…20000 | `20 * exp(x * ln 1000)` | ≤ 1/24 octava (~3 %), media < 1 % | no |
| `resonance` | normalizado | 0.7…20 | `0.7 + 19.3 * x²` | ≤ 5 % o ±0.3 dB | no |
| `envelopeTime` (AMP/FILT/AUX) | s | 0.001…20 | `0.001 * exp(x * ln 20000)` | ≤ 10 % (≤ 15 % en etapas largas) | no |
| `lfoRate` (1/2) | Hz | 0.05…20 | `0.05 * exp(x * ln 400)` | ≤ 3 % | no |
| `reverbDecay` | s | 0.2…12 | `0.2 * exp(x * ln 60)` | ≤ 10 % | no |
| `delayTime` | s | 0.001…2 | `0.001 * exp(x * ln 2000)` | ≤ 5 % | no |
| `modFxRate` | Hz | 0.1…12 | `0.1 * exp(x * ln 120)` | sin medir | no |
| `linear01` (sustain, envíos FX, niveles) | normalizado | 0…1 | `x` | ≤ 2 % | no |
| `fineTune` | cents | -50…+50 | lineal simétrica | sin medir | no |
| `reverbPan` | pan | -1…+1 | lineal simétrica | sin medir | no |
| `pitchBend` | semitonos | -2…+2 | lineal simétrica | sin medir | no |
| `rootNote` | MIDI | 21…127 | `21 + x * 106` | exacto | sí (editor) |
| `loopFrames` | frames | 0…65535 | `x * 65535` | exacto en frames | no |

`EXP` se evalúa con `abd::dsp::exp2(x * lnRatio * log2(e))`, determinista entre
MSVC, GCC y Emscripten. El oráculo del test usa `std::exp` con el mismo
`lnRatio` del contrato: son dos implementaciones distintas de la misma ley, no
una copia de la ROM.

### `sin medir` no es cero

`readNormalized()`, `readQ14()` y `readBipolarQ14()` devuelven
`CurveReading { std::optional<float> value, bool measured, const char* tolerance }`.

- Una curva derivada devuelve `value` con `measured = false`: es usable, pero
  nadie ha medido el hardware.
- Un identificador desconocido, un Q14 fuera de `0..16384`, un `NaN` o un `x`
  fuera de `[0,1]` devuelven `value` **vacío**, nunca `0.0f`.
- Un motor que reciba `value` vacío debe conservar el valor anterior o usar su
  defensiva declarada; no debe interpretarlo como "parámetro a cero".

Esto evita el fallo silencioso de S950: un ataque "no medido" convertido en `0 s`
suena como un click y nadie sospecha porque `0` es un número válido.

## Oráculo offline y decisión sobre LUT

El arnés `ABDShared/Code/SynthEngines/Tests/AkaiS56EquivalenceTests.cpp` barre
101 puntos por curva, compara la curva del motor contra `std::exp`/`std::pow` e
informa de error máximo, media y percentil 95. No lee la ROM, no versiona tablas
y no copia datos del fabricante.

Informe obtenido con MSVC 19.51, configuración `Release`, 101 muestras por curva
(`80 passed, 0 failed`):

| Curva | Error máx. | Media | p95 | Tolerancia |
| --- | ---: | ---: | ---: | ---: |
| `cutoff` | 5.232e-07 | 9.117e-08 | 2.928e-07 | 3.000e-02 |
| `envolvente` | 4.695e-07 | 1.023e-07 | 3.209e-07 | 1.000e-02 |
| `LFO rate` | 3.199e-07 | 6.945e-08 | 2.188e-07 | 1.000e-02 |
| `reverb decay` | 2.595e-07 | 5.537e-08 | 1.954e-07 | 1.000e-02 |
| `delay time` | 4.340e-07 | 9.850e-08 | 3.044e-07 | 1.000e-02 |
| `mod fx rate` | 3.184e-07 | 7.211e-08 | 1.925e-07 | 1.000e-02 |
| `resonancia` | ≤ 1e-02 | — | — | 1.000e-02 |

El error es relativo. Está entre cuatro y cinco órdenes por debajo de la
tolerancia declarada, así que **no se crea ninguna LUT en esta fase**.
Si una medición futura muestra que la ley real no encaja, se sustituye la
referencia del arnés y se ajusta la fórmula (o se genera una LUT propia con
codigo de este repo) sin tocar el DSP ni los bancos.

## Criterio de cierre de la Fase 0.5

- Contrato JSON parseable, con 46 parámetros y `curveP1` coherente con
  `curveFormula` (`ln` del ratio, no `log2`).
- Tabla de curvas y enum sincronizados por `static_assert`.
- Conversiones de escala y centro bipolar cubiertas por tests.
- Todas las curvas derivadas consultables; lo no medido nunca devuelve cero.
- Barrido de equivalencia dentro de la tolerancia declarada, con informe de
  error máximo/medio/p95 en la salida del test.

El target de test es `ABDShared_AkaiS56Equivalence_Tests`, dentro de la opción
`ABDSHARED_BUILD_SYNTHENGINES_TESTS=ON`. `ABDShared/CMakeLists.txt` habilita
`enable_testing()` para que CTest lo registre también al configurar el repo
de forma aislada (`ctest -R AkaiS56`).

## Cierre de la Fase 1 (motor DSP)

Con las mismas curvas se construyó `ABDShared_AkaiS56SoundEngine_Tests`
(44 checks en verde). Cubre identidad, las 46 claves del contrato, presets
propios, zonas/root key, PCM con bucle y guarda de 15 frames, one-shot con
zona específica, tres envolventes, LFO sync, sustain, JSON, silencio y ausencia
de NaN/Inf. `ctest -R AkaiS56`
ejecuta los tres targets y queda **3/3 en verde**.

Ningún fichero nuevo supera las 300 líneas (máximo real: 267) y `renderBlock`
no asigna memoria. La WebUI sigue sin tocarse: el catálogo del host se alimenta
del registro del motor en el slot 13.
