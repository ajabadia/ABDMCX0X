# Parámetros EIII / EIIIX / ESi / EOS

Los nombres y rangos siguientes son **descripción de interfaz** tomada de manuales y de la estructura pública de `emu3bm`. No son coeficientes, curvas ni tablas de conversión; esos quedan fuera del repo.

## 1. Familias

| Familia | Identificador de banco | Modelo de voz |
|---|---|---|
| EIII / EIIIX / ESi | `E3B`, `E3X`, `ESI`, disk image propietario | Preset → zonas Primary/Secondary por nota; Parameters por zona |
| EOS E4 / E5 / E4 Ultra / EXB | `E5B0TOC2` con bloques `E5P1` / `E5S1` | Preset → Voices → Samples; voice con filter/amp/env/LFO/cords |

Los `.ebl/.exb` locales son de la segunda familia. No hay bancos con identificador `EMULATOR THREE`, `EMULATOR 3X` ni `EMU SI-32 v3` en el corpus revisado.

## 2. EIII / EIIIX / ESi

### 2.1 Nivel preset

- Nombre del preset.
- Rangos de velocity de las capas Primary y Secondary.
- Preset enlazado (`link preset`), para construir splits de velocity más allá de dos capas.
- Mapa nota→zona; rango MIDI documentado 21–108 (`A-1`…`C7` en notación E-mu).
- Pitch bend range (el manual indica hasta ±7 semitones; `emu3bm` usa 2 por defecto al crear).
- Controles realtime: Pitch Control, Mod Control, Pressure Control, Pedal Control, MIDI A, MIDI B, Footswitch 1, Footswitch 2.
- Arpeggiator con ajustes almacenados por preset.
- Curva de velocity: 14 curvas, la última (`Trigger`) ignora la dinámica.

### 2.2 Nivel zona / capa

- Sample ID y `original key`.
- Tuning: −100…+100 cents.
- Note-on delay: 0…1,53 s.
- Chorus on/off (duplica y desafina la muestra; consume canales; no con stereo).
- Disable Loop y Disable Side (off/left/right).
- Env mode: gate/trigger.
- Solo y Nontranspose.
- `rt_enable_flags`: habilita/deshabilita por zona Pitch, VCF Cutoff, VCA Level, LFO→Pitch, LFO→Cutoff, LFO→VCA, Attack y Pan.

Nota de implementación (2026-11-28): `E3BankParser.ts` conserva el mapa nota→zona, las dos capas y los rangos de velocity del preset; sigue la cadena de `link preset` y trata los slots de muestra vacíos como teclas silenciosas. El rango de cada note zone se deriva de las teclas contiguas que apuntan a ella. Cutoff, AHDSR, nivel y panorama se convierten con fórmulas propias declaradas como `derived`/`measured=false`; no se usan tablas ROM ni valores de hardware medido.

### 2.3 VCA

- Level 0…100 % y Pan −100…+100.
- Envolvente AHDSR: Attack, Hold, Decay, Sustain, Release (tiempos hasta ~163,69 s en EIIIXP).
- Nota de diseño: si Level está al 100 %, las modulationes positivas no aumentan el nivel; conviene dejar headroom.

### 2.4 VCF

- Cutoff y Q.
- Tracking bipolar: −2,00…+2,00 (0 = timbre constante, +2 = doble velocidad de subida de cutoff con la nota).
- Envelope Amount bipolar: −100…+100 %, con inversión permitida.
- Envolvente AHDSR dedicada.
- Tipos documentados: 2/4/6-pole lowpass, highpass 2.º/4.º, bandpass 2.º/4.º, contrary bandpass, swept EQ (1 oct / 2→1 / 3→1), Phaser 1/2, Bat-Phaser, Flanger Lite, Vocal Ah-Ay-Ee, Vocal Oo-Ah, Bottom Feeder y ESi/E3x Lopass.

### 2.5 LFO y Aux Envelope

- LFO rate: 0,08…18,14 Hz.
- LFO shape: triangle, sine, sawtooth, square.
- LFO delay: 0…21,69 s.
- LFO variation: 0…100 % (desfase de rate por nota, efecto ensemble).
- Destinos LFO: Pitch, Cutoff, VCA y Pan, con depth 0…100 %.
- Aux Envelope: AHDSR con amount bipolar y destino conmutable entre Off, Pitch, Pan, LFO rate, LFO→Pitch, LFO→VCA, LFO→VCF y LFO→Pan.

### 2.6 Modulación por velocity

El EIII/EIIIX permite enrutar velocity a:

- Aux envelope
- VCA level
- VCA attack
- Pitch
- Pan
- VCF cutoff
- VCF Q
- VCF attack
- Sample start

### 2.7 Realtime destinations

`Off`, `Pitch`, `VCF Cutoff`, `VCA Level`, `LFO→Pitch`, `LFO→Cutoff`, `LFO→VCA`, `Pan`, `Attack`, `Crossfade` y `VCF NoteOn Q`.

Footswitch destinations: `Off`, `Sustain`, `Cross-Switch`, `Preset Increment`, `Preset Decrement`.

### 2.8 Crossfade / Switch

- Off
- Velocity Crossfade (entre Primary y Secondary según dynamics)
- Positional Crossfade (según nota)
- Realtime Crossfade (según control asignado)

### 2.9 Sample / Digital Processing

- Loop start/end y loop on/off.
- Crossfade Loop con tipos `EqPwr` y `Linear`.
- Truncation, Copy/Cut/Paste, Sample Rate Conversion.
- Digital Effects del módulo propio del EIII.

## 3. EOS / E4 / E5 / EXB

### 3.1 Voice

Una voice contiene:

- Uno o más samples con `original key`, tune, volume, pan, key range/fades y velocity range/fades.
- Dynamic Filter y Dynamic Amplifier.
- **3 envolventes rate/level de 6 etapas**: Attack 1/2, Decay 1/2, Release 1/2.
  - Amp Envelope: niveles positivos, atenúa hasta el depth configurado.
  - Filter Envelope y Aux Envelope: niveles **firmados**, pueden bajar el cutoff por debajo del valor inicial.
- **2 LFO** multi-wave.
- **24 cords** de modulación.

Dos cords están fijos por diseño: `Amp Env → Amplifier` y `Key → Pitch`.

### 3.2 Envolventes rate/level

Secuencia: A1 → A2 → D1 → D2 → (sustain implícito hasta Note Off) → R1 → R2.

- Cada etapa tiene `rate` y `level`.
- Un ADSR clásico se obtiene igualando los niveles “1” y “2” y poniendo a 0 las rates “2”.
- Las rates de Amp/Filter/Aux pueden modularse desde cords (`All Rates`, `Attack`, `Decay` o `Release`).

### 3.3 Amplificador

- Volume: −96 dB … +10 dB (0 dB = headroom por defecto).
- Pan inicial; la modulación se suma/resta.
- Amp Envelope Depth: −96 dB … −48 dB.
- Submix de salida por voice.

### 3.4 Filtro

- Filtros paramétricos (LP/HP/BP/Notch) y Z-Plane / morph.
- Cutoff, Q y morph.
- Filter Envelope con niveles negativos.
- El manual de X3 enumera 55 tipos, pero eso es software posterior; para hardware EOS conviene declarar `sin medir` salvo las formas básicas.

### 3.5 LFO y lag processors

- Rate, Delay 0…20 s, Shape (16 formas + random/S&H), Variation, Sync `Key Sync` / `Free Running`.
- LFO 2 incluye dos Lag Processors con tiempo 0…10 para suavizar sources en los cords.

### 3.6 Modulation Cords

Sources documentados:

- Off, Crossfade Random
- Key, Velocity, Release Velocity, Gate
- Pitch Wheel, Mod Wheel, Pressure, Pedal, MIDI A–H, Footswitch 1/2, Flip-Flop Footswitch
- MIDI Volume (CC7), MIDI Pan (CC10), Key Glide
- Volume Env, Filter Env, Aux Env (con polaridad +, −, abs)
- LFO 1/2, White/Pink Noise, Random 1/2
- Lag 0/1 in, Lag Processor 0/1, Clock Divisors
- DC Offset, Summing Amp, Switch, Absolute Value, Diode, Flip-Flop, Quantizer, Gain 4x

Destinations documentados:

- Off, Key Sustain, Fine Pitch, Pitch, Glide
- Chorus Amount, Chorus Position ITD
- Sample Start, Sample Loop, Sample Retrigger
- Filter Freq, Filter Resonance
- Amplifier Volume, Amp Pan, Amplifier Crossfade
- Volume/Filter/Aux Env Rates y etapas Attack/Decay/Release
- Envelope Triggers, LFO 1/2 Rates y Triggers
- Lag Processor In 0/1, Summing Amp, Switch, Abs, Diode, Flip-Flop, Quantizer, Gain 4x
- Cord 0–23 Amount (modulación de la modulación)

Cada cord tiene `Source`, `Destination` y `Amount ±`.

### 3.7 Procesadores de modulación

- Switch: salida digital 1 cuando la entrada > 0.
- Summing Amp: mezcla varias fuentes antes de aplicarlas.
- Absolute Value, Diode, Flip-Flop, Quantizer, Gain 4x.

## 4. Emulator X3 (solo referencia)

- Voice = samples + dynamic filter/amplifier + 3 envolventes de 6 etapas + **3 generadores de 64 etapas** + 2 LFO + **36 cords**.
- Añade TwistaLoop, key-switching, controller-switching, release triggers y streaming desde disco.
- Es posterior al hardware EIII/EOS: útil para entender la intención de diseño, no para derivar parámetros del DSP.
