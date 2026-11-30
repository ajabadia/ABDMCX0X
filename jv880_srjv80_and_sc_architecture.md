# Arquitectura JV-880 / SR-JV80 / SC y especificación C++ para `ABDShared::Jv880Synth`

**Estado:** documento de trabajo (2026-11-24); §§1–4 redactados (SC‑VA y núcleo JV‑880 diferenciados), §5 cerrado con el banco regenerado y §6 con la geometría de las 19 tarjetas SR‑JV80.  
**Modo de trabajo:** solo lectura sobre código C++/TS; salidas escritas: este `.md`, `Scripts\extract_and_build_jv880_bank.py`, el banco regenerado y su entrada en `WebUI\public\banks\index.json`.  
**Convención de evidencia:** `CONFIRMADO` = citado de código/ROM en disco; `PROVISIONAL` = inferencia razonable; `NO DEMOSTRADO` = pendiente de prueba.

---

## 0. Alcance y fuentes

Este informe debe cerrar dos frentes abiertos en `rom_jv_mc303_u20_audit.md`:

1. el scrambling JV/SR-JV80 y el mapeo WAV ↔ WaveROM (§4.4), y
2. la ausencia de un motor dedicado JV-880 con param map y codec SysEx propios.

Fuentes examinadas o en examen:

| Fuente | Uso | Estado |
| :--- | :--- | :--- |
| `D:\desarrollos\ABDSynths\_RESOURCES\roland\mc303\gits\srscramble-master\descramble.c` | `descramble_addr8/data8` (JV-880, SR-JV80, JD-990) y `addr16/data16` (SC-88, SRX) | leído y verificado byte a byte (§5) |
| `D:\desarrollos\ABDSynths\_RESOURCES\roland\jv\jv880_rompack_v1.zip` | ROM1/ROM2, WaveROM1/2, NVRAM, RD500 y 19 tarjetas SR-JV80 | inventariado; WaveROM1/2 descrambled y decodificadas; 19 tarjetas analizadas (§6) |
| `D:\desarrollos\ABDSynths\_RESOURCES\roland\mc303\gits\spec-main\` | especificación inversa SC-55/VMX (sample DPCM, FIR, TVF, envolventes, FX) | analizada (LUTs `.bin` ausentes) |
| `D:\desarrollos\ABDSynths\_RESOURCES\roland\sc55\Nuked-SC55-master.zip` | núcleo PCM de referencia | analizado (§3.7) |
| `D:\desarrollos\ABDSynths\_RESOURCES\roland\jv\mini-jv880-main.zip`, `jv880_juce-main.zip` | mapa de parámetros y SysEx del emulador JV-880 | analizados (§§3.7–4.5) |
| `ABDShared\Code\SynthEngines\StructuredRompler\` | punto de comparación de DSP y pool de ondas | leído |
| `ABDShared\Code\SynthEngines\LinearArithmetic\` | patrón de integración de motor dedicado con `typeId` propio | leído |

> **Corrección de ruta:** `ABDShared` es repositorio hermano de `ABDMCX0X`, no subcarpeta. Todas las citas `ABDShared\...` de este documento son relativas a `D:\desarrollos\ABDSynths\ABDShared\`.

---

## 1. Patrón de integración en ABDShared (CONFIRMADO)

Un motor nuevo con `typeId` propio no debe colgarse del rompler genérico. El patrón existente es `ABDShared::LinearArithmetic` / `la50_synth`:

- `ABDShared\Code\SynthEngines\` contiene cuatro unidades: `LinearArithmetic`, `Mcs48`, `StructuredRompler` y `Tests` (listado de directorios).
- `ABDShared\Code\SynthEngines\StructuredRompler\StructuredRomplerEngine.h:62` devuelve `"structured_rompler"` desde `getEngineTypeId()`; `LinearArithmetic\La50SoundEngine.h:60-63` devuelve `"la50_synth"` o `"cm32_synth"` según perfil. Un `Jv880SoundEngine` debe devolver **`"jv880_synth"`** de forma análoga.
- `ABDShared\Code\SynthEngines\Tests\La50EngineTests.cpp:87` comprueba literalmente `getEngineTypeId() == "la50_synth"`; el test equivalente para JV debe comprobar `"jv880_synth"`.
- `ABDShared\Code\SynthEngines\LinearArithmetic\La50SoundEngine.h:38-42` expone `setDeferKernelUntilActive(bool)`, `ensureKernel()` y `attachWavePool(const RomplerWavePool*)`. En un host de 64 partes, `ABDMCX0X\Source\DSP\Core\McxEngineRegistry.cpp:233-248` mantiene acceso `la50(int)` / `cm32(int)`; el registro JV debe seguir la misma forma (`jv880(int)`), sin instanciar kernels hasta que la pista seleccione el motor.
- `ABDShared\Docs\integration\LINEAR_ARITHMETIC_ENGINE_INTEGRATION.md:45-49` documenta por qué el kernel diferido es obligatorio en WASM (`INITIAL_MEMORY` 32 MB) y cómo se dispara la carga del banco desde la WebUI.
- `ABDShared\Components\SynthEngines\enginePanelRegistry.js:11-18` es el registro `engineTypeId → panel`; `jv880_synth` requiere una entrada con `displayName`, `shortBadge`, `category`, `accentToken`, `iconSvg` y `defaultImage`. La UI dedicada vive en `ABDShared\Components\SynthEngines\LinearArithmetic\` para LA-50, de modo que la de JV debe vivir en `Components\SynthEngines\Jv880\`.
- `ABDShared\Code\SynthEngines\CMakeLists.txt:24-44` define un `add_library(ABDShared_StructuredRompler STATIC ...)` con alias `ABDShared::StructuredRompler` y `abd_structured_rompler`. El motor JV debe declarar su propio objetivo estático (`ABDShared_Jv880`, alias `ABDShared::Jv880` y `abd_jv880_synth`) y enlazar `ABDShared::SynthCore` + `ABDShared::StructuredRompler` para reutilizar `RomplerWavePool`.
- Reutilización transversal ya validada (`LINEAR_ARITHMETIC_ENGINE_INTEGRATION.md:19-40`): `DspMath.h`, `MiniJsonParser.h`, `SemanticRoleHash.h`, `SysEx/codec.ts` (checksum DT1 complemento a 2 módulo 128, `splitSysexMessages`) y `Code\DspEffects\` (`DspRolandMultiChorus.h`, `DspRolandBossReverb.h`, `DspRolandToneEq.h`). El módulo JV debe consumirlos, no duplicarlos.

### 1.1 Superficie mínima de la clase (CONFIRMADO por analogía estructural)

```cpp
namespace abd::engines {

class Jv880SoundEngine final : public ISoundEngine
{
public:
    enum class ControlInputId : std::uint16_t {
        None = 0, TvfCutoff, TvfResonance, TvaAttack, TvaRelease,
        ChorusMix, ReverbSend, PitchOffset, AmpLevel, kCount
    };

    void setDeferKernelUntilActive(bool) noexcept;
    void ensureKernel() noexcept;
    void attachWavePool(const abd::rompler::RomplerWavePool*) noexcept;
    void setPreferredBankId(std::string_view) noexcept;   // "roland_jv880"

    bool loadSysexBytes(const std::uint8_t*, std::size_t, int patchIndex = 0) noexcept;
    bool loadRawPatch(/* layout exacto pendiente de §3 */) noexcept;

    [[nodiscard]] const char* getEngineTypeId() const noexcept override { return "jv880_synth"; }
    [[nodiscard]] const char* getEngineDisplayName() const noexcept override { return "ABD Roland JV-880"; }
    // ... resto de ISoundEngine igual que La50SoundEngine.h:57-90
};

}
```

La lista completa de campos, rangos y direcciones DT1 se añadirá en §3 cuando terminen los análisis de emuladores y de `.syx`.

---

## 2. Decodificador de muestra del chip PCM Roland

### 2.1 Procedencia de la evidencia

**Advertencia de alcance (CONFIRMADO):** `spec-main` no modela la ROM del SC-55, sino `SCCore.dll` de **Sound Canvas VA**; el mapa SC-55 es uno de cinco mapas vintage (`spec-main\docs\SOUNDFONT_EXPORT.md:4-5,138-146`). Las ecuaciones de codec, FIR y TVF son del motor SC-VA compartido y sirven como **referencia de arquitectura**, no como prueba bit-exacta para JV-880. La confirmación JV llegará con los emuladores (`pcm.cpp`) y las ROMs.

Notación: `E` = `spec-main\scvx_engine.py`, `D` = `scvx_directory.py`, `F` = `docs\FINDINGS.md`, `S` = `docs\SIGNAL_FLOW.md`, `SO` = `docs\SOUNDFONT_EXPORT.md`, `M` = `tables\manifest.json`, `C` = `tools\compare_envelope.py`.

### 2.2 Descriptor y direccionamiento (CONFIRMADO en spec-main)

`D:19-32`, stride `0x16`:

```python
region = d[0] & 0x7f
loop   = ((d[1] & 0xf) << 16) | (d[2] << 8) | d[3]     # inicio de datos
end    = ((d[7] & 0xf) << 16) | (d[8] << 8) | d[9]     # punto de loop
start  = ((d[0xb] & 0xf) << 16) | (d[0xc] << 8) | d[0xd]  # fin físico
flags  = d[0xa]; root = d[6]; fine = u16(d, 4)
```

`E:43,360-370`: `bank = (region >> 4) & 1`; `base = kRomBase[bank] + (region - 16*bank) * 0x100000` con `kRomBase = {0x92700, 0x1092730}`. Alineación hacia abajo a 32 samples: `aligned = loop & ~0x1f`, `n = start - aligned`, `dbase = base + aligned`, `sbase = base + (aligned >> 5)`, `m = n + 1`. El campo `bank` de `D:29` (`flags & 1`, con comentario «refine if needed») está obsoleto para direccionamiento; usar el bit 4 de `region`.

### 2.3 Bloque DPCM / coma flotante (CONFIRMADO en spec-main)

`E:372-378`, `F:740`: un byte de delta con signo por sample y un nibble de escala por cada 16 samples → **8,25 bits/sample** (`SO:249-250` dice 10 bits/sample: contradicción documentada; priorizar el código).

```python
delta = np.frombuffer(dll, np.int8, count=m, offset=dbase).astype(np.int64)
scb   = np.frombuffer(dll, np.uint8, count=(m >> 5) + 4, offset=sbase).astype(np.int64)
sb    = scb[np.arange(m) >> 5]
scale = np.where(((np.arange(m) >> 4) & 1), (sb >> 4) & 0xf, sb & 0xf)
ds    = delta << (scale + 10)                       # predictor += ds
buf   = np.cumsum(ds[:n]).astype(np.float64) * (2 ** -27)   # CONST, E:42
```

C++ propuesto (Q15 = `buf * 32768`, es decir `acc >> 12`):

```cpp
struct ScvWave { std::vector<std::int16_t> pcm; };

ScvWave decodeWave(const std::uint8_t* dll, const WaveDesc& d) {
  const int bank = (d.region >> 4) & 1;
  const std::size_t base = kRomBase[bank]
      + static_cast<std::size_t>(d.region - 16 * bank) * 0x100000ull;
  const int aligned = d.loop & ~31;
  const int n = d.start - aligned;
  const auto* delta = dll + base + aligned;
  const auto* scb = dll + base + (aligned >> 5);
  std::int64_t acc = 0;
  std::vector<std::int16_t> out(n);
  for (int i = 0; i < n; ++i) {
    const std::uint8_t sb = scb[i >> 5];
    const int scale = ((i >> 4) & 1) ? ((sb >> 4) & 0xf) : (sb & 0xf);
    const auto d8 = static_cast<std::int8_t>(delta[i]);
    acc += static_cast<std::int64_t>(d8) << (scale + 10);
    out[i] = static_cast<std::int16_t>(std::clamp<std::int64_t>(acc >> 12, -32768, 32767));
  }
  return { std::move(out) };
}
```

**Crítico:** el predictor es un integrador sin fuga. El preamble entre `aligned` y `loop` genera un offset DC que recorre toda la onda (`SO:259-264,650-653`); no se debe empezar en `loop` redondeado hacia arriba ni omitir el preamble.

### 2.4 Modos de loop (CONFIRMADO con una salvedad)

`E:344-359,379-382,825-874`, `F:1124-1135`: `wave_ctrl = ((flags&4) + ((flags&1)+8)*8)*0x200 + region`; `run_flags&6` → `0 = sampler_pcm` (one-shot, pone a cero el predictor), `2 = sampler_adpcm4` (forward), `4 = sampler_fmt4` (ping-pong). Bit 2 de flags = reverso. No hay crossfade.

- **Forward inclusivo:** `L = loopE - loopS + 1`; el rewind reescribe el índice en modo delta y conserva el acumulador (`E:841-845`). Perder el `+1` causó +27 cents en un loop de 63 samples (`E:858-859`). La spec re-cosa los samples y elimina DC en cada pasada: **aproximación declarada** del DC blocker real, no localizado (`E:847-852`) → `PROVISIONAL` en fidelidad bit-exacta.
- **Ping-pong:** `P = 2 * (dataEnd - loopStart) + 2`. El índice no cambia en el turnaround (ese delta se integra dos veces) y el predictor **siempre suma**, nunca resta (`E:826-830`); la pierna descendiente es la onda invertida y revertida, no su espejo (`SO:621-638`, 612/612 ondas). Duplicar el sample de turnaround es obligatorio: un error de 2 samples eleva la diferencia de pasada de ~0 a 0,09–0,41 (`SO:640-643`).

```cpp
std::vector<std::int16_t> buildPingPong(const std::vector<std::int32_t>& ds,
                                        int loopS, int loopE, int cycles) {
  std::vector<int> head, cycle;
  for (int i = 0; i <= loopE; ++i) head.push_back(i);
  for (int i = loopE; i >= loopS; --i) cycle.push_back(i);
  for (int i = loopS; i <= loopE; ++i) cycle.push_back(i);
  std::vector<std::int16_t> out; std::int64_t acc = 0;
  for (int k : head) { acc += ds[k]; out.push_back(q15(acc)); }
  for (int c = 0; c < cycles; ++c)
    for (int k : cycle) { acc += ds[k]; out.push_back(q15(acc)); }
  return out;
}
```

### 2.5 FIR de 4 taps × 128 fases (CONFIRMADO en spec-main; contenidos no disponibles)

`E:387-404`, `F:1496-1501`, `M:245-256`:

- `g_interp_coef_table` @ VA `0x181a0f210`, `file_offset 0x1a0de10`, **ajuste de sección `−0x1400`** (no `−0x1000`), 128×4 `float32` = 2048 B.
- Fase = `phase >> 9` (7 bits altos del acumulador fraccionario de 16 bits); ventana `[i0-1, i0, i0+1, i0+2]`, sample más nuevo en tap 3.
- **Todas las filas suman 1.0; incluso `frac=0` es `[0.174, 0.653, 0.173, 0]`: lowpass suave siempre activo** (a fs/4 pasa 0,638 frente a 0,707 del lineal, `E:391-393`).
- Los seis samplers ejecutan la FIR; la variante `_alt` (bit 5 de `voice+0x48`) es solo playback inverso (`F:3848-3853`).

```cpp
alignas(16) static const float kInterp4[128][4] = { /* interp_coef_a0f210.bin */ };
float sample4(const std::int16_t* buf, int len, double pos) {
  const int i0 = std::clamp(static_cast<int>(std::floor(pos)), 1, len - 3);
  const int ph = std::clamp(static_cast<int>((pos - i0) * 128.0), 0, 127);
  const auto& c = kInterp4[ph];
  return c[0]*buf[i0-1] + c[1]*buf[i0] + c[2]*buf[i0+1] + c[3]*buf[i0+2];
}
```

La ventana alcanza `i0+2`: el buffer de loop debe extenderse con los samples del wrap (`E:862-867`). Un loop de 29 samples en la onda 217 producía buzz banda ancha por no hacerlo (`F:2444-2454`). **Bloqueo material:** los `.bin` no están en el checkout (`tables/` solo tiene `manifest.json`, `segments-*.json`, `versions.json`) y la DLL licenciada no está instalada. Los metadatos están `CONFIRMADO`; los contenidos quedan `PROVISIONAL` hasta exportarlos con `tools/ghidra_scripts/ExportLut.java:4-16`.

---

## 3. TVF y envolventes de 5 segmentos

> **Aviso de alcance:** §§3.1–3.6 describen el motor **SC‑VA** (`SCCore.dll`). En el núcleo PCM de los emuladores **JV‑880** el filtro tiene **2 polos / 2 estados**, no 4 etapas Chamberlin (§3.7), y no aparece el cutoff de 15 bits. No implementar la topología SC‑VA como hecho JV‑880; cada sección queda ligada a su fuente.

### 3.1 SVF Chamberlin de 4 etapas (CONFIRMADO en spec-main)

`F:1530-1544`, `E:173-208` (`FUN_18008d9a0`):

```c
low  += f * band;                 // tap LP
high  = in - (q * band + low);    // tap HP
band += f * high;                 // tap BP; notch = low - high
```

Taps según bits 10–11 de `g_filter_type_coef[block[0x31]]` (`E:155-171`, `F:1329-1347`): `0x000→low`, `0x400→band`, `0x800→in−q·band−low`, `0xc00→low−high`. Mapeo de `block[0x31]`: `0→LP`, `1→HP`, `2→BP`, `3→bypass`, `4→notch`, `5→LP`, `6→LP`, `7→bypass`. Conteo melódico: 2836 LP, 106 HP, 85 notch, 54 BP, 8 bypass (`F:1349`). Validez: `!(t>2 && ((t-4)&0xff)>2)`.

### 3.2 Cadena A→D y cutoff de 15 bits (CONFIRMADO en spec-main)

`F:1357-1381`, `E:958-987`:

```c
// A: resonancia y offset de parte (SysEx 40 1x 33 -> part+0x3e7)
p[0xEE] = clamp(2*(0x80 - part[0x456] - part[0x3E7]) + block[0x30], 0, 0x7f);
if (p[0xEE] < 4) p[0xEE] = 4;
// B: cutoff base 15 bits, mas LFO1/LFO2 y offset de parte (pre-warp)
cut = clamp((part[0x3E6] + part[0x455] - 0x80)*256 + p[0x1F0] + p[0xEC], 0, 0x7fff);
cut += lfo1_tvf + lfo2_tvf + part_cutoff_offset;
// C: warp + techo por resonancia
v   = interp(WARP[cut>>8], WARP[(cut>>8)+1], cut & 0xff);
cut = min(v, CEIL[p[0xEE]]);
// D: q por tipo
q_raw = (type==0 && reso==0x40) ? QLP[cut>>8]<<2
       : (type==6)               ? QT6[cut>>8]<<2
       :                           p[0xEE]<<11;
p[0xcc] = cut << 2;  p[0xdc] = q_raw;
```

- `block[0x30]` es la **resonancia**; `q = q_raw/0x20000 = reso_byte/64` (`F:1376-1381,1404-1414`). Neutro `0x40` → `q = 1` → `Q = 1` (convención Chamberlin `q = 1/Q`): **menor `q` = más resonancia**. La vieja fórmula `Q = 0.707·2^((v−64)/18)` es inventada y `block[0x4a]` **no** es resonancia (`E:1015-1017`, `F:1383-1386`).
- `block[0x4a]` escala la **profundidad de la envolvente TVF** vía `g_reso_curve` (`E:77-85`, `F:1383-1385`).
- `CEIL[0x40]*4 = 245760`: el antiguo «fully open» era el techo a resonancia neutra, no saturación (`E:969-970`).
- Modulación pre-warp ≈ 6,1442 unidades de cutoff por cent (~737/semitono, `F:1398-1400`).

### 3.3 Conversión `f` y frecuencia (CONFIRMADO en spec-main)

`E:989-1013` (`ramp_exp_986420.bin`, 257×i32 = `2^17·2^(i/256)`):

```cpp
std::uint32_t C = std::min(units, 0x3ffffu);
int u = (C >> 6) & 0xff, fr = C & 0x3f;
std::int32_t v = (T[u]*(0x40-fr) + T[u+1]*fr) >> 6;
v >>= 0xf - ((C >> 14) & 0xf);
float f  = std::min(0x7fff, v >> 3) / 16384.0f;   // 2^(C/16384 - 15)
float fc = (32000.0f / pi) * std::asin(f / 2.0f);
```

La ley antigua `Fc = 10591·2^((C−245760)/14175)` daba ~2× alta (10591 Hz donde la verdad es 5333 Hz, `F:1556-1558`). `g_svf_f_ceil` (`M:607-618`, 1024 f32) existe pero `scvx_engine.py` no la usa; con la ley exponencial los parches dan `f=0,05…1,23`, estables (`F:1551-1554`) → su necesidad en C++ queda `PROVISIONAL`.

```cpp
class ScvTvf {
  float low_ = 0.f, band_ = 0.f, f_ = 0.f, q_ = 1.f;
  Tap tap_ = Tap::LP;
public:
  void setBlock(std::uint16_t cutoffUnits, std::uint8_t resoByte, std::uint8_t type) {
    const std::uint16_t cut = std::min(warpCutoff(cutoffUnits, resoByte), kCeil[resoByte]);
    const std::uint32_t C = std::uint32_t(cut) << 2;
    f_ = rampExpToF(C);
    const std::uint16_t qraw = (type == 0 && resoByte == 0x40) ? kQLp[cut>>8]<<2
                             : (type == 6) ? kQT6[cut>>8]<<2
                             : std::uint16_t(resoByte)<<11;
    q_ = qraw / float(0x20000);
    tap_ = tapFromType(type);
  }
  float process(float in) noexcept {
    low_ += f_ * band_;
    const float high = in - (q_ * band_ + low_);
    band_ += f_ * high;
    switch (tap_) { case Tap::LP: return low_; case Tap::HP: return high;
                    case Tap::BP: return band_; default: return low_ - high; }
  }
};
```

El motor **rampa** `f` y `q` en 2–40 ms (`E:188-190`, `F:1882-1895`): `setBlock` a 100 Hz es simplificación; interpolar sample a sample con `voice_ctrl_ramp_c/d`.

### 3.4 LUTs SC-VA (metadatos CONFIRMADO / contenidos PROVISIONAL)

| `.bin` (VA) | file offset | ajuste | forma | uso |
| :--- | ---: | ---: | :--- | :--- |
| `interp_coef_a0f210.bin` `0x181a0f210` | `0x1a0de10` | **`−0x1400`** | f32 128×4 | FIR |
| `tvf_warp_a83d0.bin` `0x1819a83d0` | `0x19a73d0` | `−0x1000` | u16 129 | etapa C |
| `tvf_ceil_a7ed0.bin` `0x1819a7ed0` | `0x19a6ed0` | `−0x1000` | u16 128 | etapa C |
| `tvf_q_lp_a7cd0.bin` `0x1819a7cd0` | `0x19a6cd0` | `−0x1000` | u16 256 | etapa D, tipo 0 |
| `tvf_q_t6_a7fd0.bin` `0x1819a7fd0` | `0x19a6fd0` | `−0x1000` | u16 256 | etapa D, tipo 6 |
| `curve_filttype_987b00.bin` `0x181987b00` | `0x1986b00` | `−0x1000` | u32 16 | tipo → tap |
| `curve_reso_2b88.bin` `0x1819a2b88` | `0x19a1b88` | `−0x1000` | s16 64 | `block[0x4a]` → env depth |
| `ramp_exp_986420.bin` `0x181986420` | `0x1985420` | `−0x1000` | i32 257 | exponencial de `f` |
| `svf_fceil_986860.bin` `0x181986860` | `0x1985860` | `−0x1000` | f32 1024 | techo SVF (no usado) |
| `curve_level_2a00.bin` `0x1819a2a00` | `0x19a1a00` | `−0x1000` | u16 256 | nivel → atenuación log |
| `curve_segrate_2900.bin` `0x1819a2900` | `0x19a1900` | `−0x1000` | u16 128 | rate byte → ms |
| `curve_rateout_3060.bin` `0x1819a3060` | `0x19a2060` | `−0x1000` | u16 512 | `env_rate_scale` 8.8 |
| `curve_scale_28e8.bin` `0x1819a28e8` | `0x19a18e8` | `−0x1000` | u8 256 | escalado 0x40-neutro |
| `env_shape_7a90.bin` `0x1819a7a90` | `0x19a6a90` | `−0x1000` | u16 256 (0x200 usado) | forma fast-approach |
| `env_startphase_7a30.bin` `0x1819a7a30` | `0x19a6a30` | `−0x1000` | u16 128 | semilla de fase |

Citas: `M:60-70,73-84,125-135,138-148,151-174,219-230,232-242,245-256,581-591,607-618,633-683`.

### 3.5 Envolventes de 5 segmentos (4 + release; CONFIRMADO en spec-main)

`P:20-33`: `BLK=0x6e`, `HDR=0x24`, `STRIDE=0x100`, `NPARTIALS=2`; bloque en `tone*0x100 + 0x24 + pi*0x6e`.

| Parámetro | TVF | TVA | Pitch |
| :--- | :--- | :--- | :--- |
| Niveles | `0x3a..0x3e` (4 + release) | `0x5a..0x5d` (4) | `0x1b..0x1f` (5 sesgos, centro `0x40`) |
| Rates | `0x3f..0x42`, release `0x43` | `0x5e..0x61`, release `0x62` | `0x20..0x24` |
| Depth / KF | `0x33`; keyfollow `0x32&0xf`; aux `0x38|0x39<<8` | vía `LVL[0x5a+i]`, `TVA_AMP_SCALE=2` | enable `0x18|0x19<<8`; depth `PBIAS/PDVS` |
| Vel / KF | vel `0x4b` (segs 0,1) y `0x4c` (segs 2,3,rel); rate KF `0x46/0x47`, mod `0x48/0x49` | vel rates `0x69/0x6a`; KF `0x65/0x66`, params `0x67/0x68` | KF `0x27`, params `0x29/0x2a`, vel `0x2c` |
| Forma | siempre lineal (`shape=0x4000`) | bit 7 del rate byte elige forma | siempre lineal |

Fuentes: `E:65-153,255-340,601-690,886-948`, `G:255-260`, `F:1050-1052,1195-1215,3003-3064`.

Máquina de segmentos (`E:255-340`):

```cpp
uint32_t idx  = clamp((rateByte & 0x7f) + bias, 0, 0x7f);
uint16_t T    = kRateCurve[idx]; if (T < 9) T = 0;
uint32_t u    = std::min<uint32_t>(0xffff, (rateMult * T) >> 8);
float ms      = float((velMult * u) >> 8);          // ambos factores 8.8
```

- `bias = (pch[0x457+k] + pch[0x3e8+k])*2 - 0x100` (`F:1200-1204`).
- Bit 7 del rate byte **no es tiempo**: `shape = ((int16_t)(int8_t)B >> 15) & 0x4000`; `0x4000` → lineal, `0` → curva `g_env_shape` fast-approach (~99,6 % del target a mitad de segmento, `F:1195-1215`, `E:316-324`). El 63,2 % de los partials mezcla formas (`SO:420-435`).
- La curva se **interpola** con el byte bajo de fase, no se indexa por 256 niveles; sin interpolación aparece suelo de ruido ~80 dB vs ~96 dB del DLL (`E:328-333`). `SHAPE[i]` con `i = 255-(phase>>8)` (`E:311-312,334-340`).
- TVF: `kfv = kKfTvf[(raw[0x32]&0xf)*0x80 + (key&0x7f)]`; `peak = (kfv*val)>>9` con signo según `raw[0x33] < 0x40`; `base = min(0x7fff, raw[0x2f]*0x100 + peak)` → `voice+0x1f0`; `cutoff15 = clamp(base + envOffset, 0, 0x7fff)`. Nivel de env arranca en **cero**, no en release, y los 5 targets se guardan relativos a `peak` (`E:129-133`, `F:1430`). Los dos factores de velocidad (`0x4b` vs `0x4c`) son obligatorios: usar solo `0x4b` hacía los segmentos 2/3 ~1,45× rápidos (`E:107-116`).
- TVA: `G[i] = 2*amp_of(base16 - LVL[0x5a+i])`, ataque real **0 ms** (salto en un tick, `E:877-884`, `F:2739-2751`), release `0x62`.
- Pitch: máquina A/B recuperada en `E:601-690`, `F:3003-3064`; 5 biases 0x40-centrados y `T<11 ? 0xffff : 0xa0000/T`.

**Validación** (`C:28-33,61-147,180-213,311-338`): RMS en ventanas 4/20/50/250/1000 ms; correlación con gates 0,91 (250 ms) y 0,93 (1000 ms); `envelope_psnr` ≥20 dB en 250 ms; PSD Welch 4096 con Hann, bandas de octava, ±2 dB; alineación limitada a ±32 ms. El criterio **no** es diferencia sample a sample (`SO:9`).

### 3.6 Comparación frente a `ABDShared\Code\SynthEngines\StructuredRompler\`

| Aspecto | Spec SC-VA | StructuredRompler actual | Veredicto |
| :--- | :--- | :--- | :--- |
| Fuente de sample | ROM DPCM block-floating `delta<<(scale+10)·2^-27` (`E:372-378`) | `WaveAsset` con `std::vector<float>` (`RomplerWavePool.h:27-50`) | **NO implementado**; falta `ScvRomDecoder` |
| Banco/ROM | 2 bancos, 1 MB por región (`E:43,364-365`) | `bankId` string + pool con refcount (`RomplerWavePool.h:29-31,56-99`) | Contenedor compatible, sin semántica Roland |
| Loop | Dominio delta; forward inclusivo `+1`; ping-pong `P=2Δ+2` (`E:825-874`) | `isLooping`, `isPingPong`, `loopStart/End` (`RomplerWavePool.h:35-42`) | Flags superficiales; falta trayectoria y periodo |
| Interpolación | FIR 4 taps × 128 fases, siempre activa (`E:387-404`) | `RomplerPartialExciter` armónicos/osciladores (`RomplerPartialExciter.cpp:15-30`, `RomplerVoice.cpp:229-230`) | **NO implementado** |
| Filtro | Chamberlin SVF 4 taps, `f=2^(C/16384−15)`, `q=reso/64`, warp/ceil | `RolandTc6116Tvf`: 2× oversample, `tcF=clamp(2 sin(π fc/(sr·2)),…)`, `tcQInv=clamp(1.414(1−0.94 res^1.15),…)`, `tanh` 20-bit (`RomplerFilterBank.cpp:116-122,131-158`); `FilterModel::RolandTvfZdf` es stub (`:125-127`) | **Topología y leyes distintas**; no hay `tanh`/oversample en SC-VA |
| Taps filtro | LP/HP/BP/notch por `block[0x31]` (`F:1329-1347`) | `filterMode_` 1=HP, 2=BP (`RomplerFilterBank.cpp:153-157`) | Parcial; falta notch y mapeo de tipos |
| Envolvente | 4+1 segments, rate machine 8.8, shape flag, curva interpolada | `scale=v(1+0.25 accent)`, `keyfollow=clamp(…,0.25,4)`, `accentSpeed=1+0.65 accent`, forma `1−(1−p)^2` (`RomplerEnvelope5Stage.cpp:34-40,133-136`) | **NO equivalente**; forma cuadrática ≠ `g_env_shape`/lineal |
| Ataque | 0 ms (`E:877-884`) | `delay T0` + rampa (`RomplerEnvelope5Stage.cpp:46-56`) | Distinto |
| LUTs | SC-VA `0x1819…`/`0x181a…` (`M`) | `kEnvRate2935`, `kLogAtten2D4D`, `kPanCurve2CCC`, `kTvfKfDepth2ECD`, `kTvfVelSens2EF7`, `kTvfEnvDepth2F0D` de **MC-303 IC7** (`RomplerLutTables.h:11-15`) | **ROM equivocada** para SC-55/SC-VA |
| Enrutado | partial → TVF → TVA → pan/mix, `voice+0x164` (`P:101-130`) | `exciter → filter → amp*level*vecWeights*lfoAmp` (`RomplerVoice.cpp:211-231`) | Análogo, escalado distinto |
| Validación | RMS/correlación/PSNR/bandas (`C`) | Sin harness equivalente en lo revisado | `PROVISIONAL` |

**Conclusión de esta sección:** las ecuaciones del codec, FIR, TVF y envolventes están cerradas y son explícitas, pero los contenidos numéricos de las LUTs requieren export desde una `SCCore.dll` licenciada (`ExportLut.java:4-16`). Todo lo que hoy hay en `StructuredRompler` para PCM/filtro/envolvente proviene de MC-303 y debe convivir como modelo separado, no sustituirse ciegamente. Los riesgos abiertos son: contenido real de LUTs, slew 2–40 ms de `f`/`q`, DC blocker del loop forward, `g_kf_tvfrate2` para `block[0x47]!=0` (`E:118-124`), tipo 5 de filtro sin implementar en la spec (`F:1360`, `E:951-952`) y `g_svf_f_ceil` sin uso.

### 3.7 Núcleo PCM JV-880: evidencia directa de los emuladores (CONFIRMADO en código)

Alias: **N** = `Nuked-SC55-master\src\pcm.cpp`, **M** = `mini-jv880-main\src\emulator\pcm.cpp`, **J** = `jv880_juce-main\Source\emulator\pcm.cpp`; **J.h/J.mcu/J.rom/J.proc/J.ds** = sus cabeceras, `mcu.cpp`, `rom.cpp`, `PluginProcessor.cpp` y `dataStructures.h`. Todos se extrajeron solo en `C:\Users\ajaba\AppData\Local\Temp\opencode\pcmcmp\`.

| Fuente | SHA-256 | Bytes | Líneas |
| :--- | :--- | ---: | ---: |
| N | `4809EACF1B1D7A40FBEA59FFAED1D126F3B9861AEFFE78F13FE2CD33589FF94E` | 51108 | 1564 |
| M | `7AA6F23DC2BDA746E8D9F14154B7A8EE7EEBDE9F1B67500F6D0DA858A738E13F` | 48738 | 1431 |
| J | `B7B20AD25BD61DBEF0472749BC52EC269C985CDF42078D82984ADBC0BC8E0C10` | 48879 | 1442 |

Similitud `difflib.SequenceMatcher`: N–M `0,8053`, M–J `0,9286`, N–J `0,8643`. Diffs: `diff_minijv_jvjuce.txt` (98 inserciones / 87 borrados), `diff_nuked_minijv.txt` (207 / 340). **CONFIRMADO:** mismo núcleo (nukeykt) especializado por modelo; M y J casi idénticos, N es el original con conmutadores `mcu_mk1`/`mcu_jv880`.

> **Licencia (CONFIRMADO):** N es GPL‑2.0‑or‑later (`nuked\LICENSE:1`, `README.md:9`); M y J son MAME license, que prohíbe redistribución vendida/uso comercial y exige fuente completa (`jv880_juce-main\LICENSE:3-19`, cabeceras `J:1-33`). **No transcribir** estas implementaciones en ABDShared si el producto es comercial: portar el comportamiento por clean‑room y atribuir los hechos algorítmicos, no el código.

**Registros y banca:** `J.h:37-64` define `ram1[32][8]` (20 bits), `ram2[32][16]`, `eram[0x4000]`, `accum_l/r`, `rcsum[2]`; `J:65-174` mapea `0x00-0x03` máscara de voz, `0x04-0x0f`/`0x24-0x2f` latches de `ram1` (3 bytes), `0x10-0x1f`/`0x30-0x37` `ram2` (2 bytes), `0x20-0x23` dirección wave de 24 bits, `0x3c/0x3d` config, `0x3e` canal. La MCU escribe vía `J.mcu:842-845` (`base|0x000..0x3ff` → `PCM_Write(address & 0x3f, value)`) o `J.mcu:870-873` (`0xe000..0xe03f`). Banca JV fija `(address >> 21) & 7`: 0/1 = WaveROM1/2, 2 = card, 3..6 = expansión (`J:43-63`); N es más general y enmascara 20 bits para mk1 (`N:35-58`).

**DPCM JV (CONFIRMADO, `J:1177,1180-1214,1298`):** el predictor es `ram1[5]`; por cada byte con signo `samp0..samp3` leído de ROM:

```cpp
int preshift = samp0 << 10;
int select_nibble = nibble_cmp2 ? old_nibble : newnibble;
int shift  = (10 - select_nibble) & 15;
int shifted = (preshift << 1) >> shift;
if (sub_phase_of >= 1)
    reference = addclip20(reference, shifted >> 1, shifted & 1);
```

Factor `2^(10−nibble)` con `nibble∈0..15` → exponentes `+10..−5`; el bit 0 del desplazamiento es el carry. `sub_phase_of >= k` integra solo las muestras alcanzadas por la fase fraccional (0..4 integraciones). `addclip20` **satura** en N/J (`N:265-273`, `J:265-273`) pero **no** en M (`M:245-248`); usar la variante saturada. `multi` satura a 25 bits en N (`N:275-287`) y no en J/M (`J:275-278`).

**Nibble de escala (CONFIRMADO, `J:1007-1026`):** un byte de escala cubre **32 direcciones** (`wave_address = nibble_address >> 5`); el bit 4 elige nibble alto/bajo; `nibble_address = (!b6 && nibble_cmp1) ? address_loop : address`. `nibble_cmpN = (cmp & 0xffff0) == (cmp2 & 0xffff0)` (`J:997,1045,1071,1100,1129,1156`) decide entre `old_nibble = (ram2[7]>>12)&15` y el nibble leído. Es distinto del esquema SC‑VA (16 direcciones/nibble): **no mezclar**.

**Fase e interpolación (CONFIRMADO, `J:1028-1036`):**

```cpp
int sub_phase = ram2[8] & 0x3fff;
int interp_ratio = (sub_phase >> 7) & 127;             // 7 bits fraccionarios
sub_phase += pcm.ram2[ram2[7] & 31][0];                // incremento de pitch
int sub_phase_of = (sub_phase >> 14) & 7;              // 3 bits de acarreo
ram2[8] = (ram2[8] & ~0x3fff) | (sub_phase & 0x3fff);
```

La LUT es `interp_lut[3][128]` (`J:280-307`), **no** la FIR de 4 taps × 128 fases de SC‑VA. Cálculo (`J:1216-1244`): `step0 = multi(interp_lut[0][ratio] << 6, samp0) >> 8`, se desplaza por el nibble y se integra con `addclip20`; igual para `samp1`/`samp2`. **`samp3` no entra en la LUT**, solo actualiza el predictor. Resultado `test` → TVF.

LUT completa de la variante **JV‑880/M/J** (`interp_lut[3][128]`, índices 0..127 por fila):

```cpp
// fila 0
3385 3401 3417 3432 3448 3463 3478 3492 3506 3521 3534 3548 3562 3575 3588 3601
3614 3626 3638 3650 3662 3673 3685 3696 3707 3718 3728 3739 3749 3759 3768 3778
3787 3796 3805 3814 3823 3831 3839 3847 3855 3863 3870 3878 3885 3892 3899 3905
3912 3918 3924 3930 3936 3942 3948 3953 3958 3963 3968 3973 3978 3983 3987 3991
3995 4000 4004 4007 4011 4015 4018 4022 4025 4028 4031 4034 4037 4040 4042 4045
4047 4050 4052 4054 4057 4059 4061 4063 4064 4066 4068 4070 4071 4073 4074 4076
4077 4078 4079 4081 4082 4083 4084 4085 4086 4086 4087 4088 4089 4089 4090 4091
4091 4092 4092 4093 4093 4094 4094 4094 4094 4095 4095 4095 4095 4095 4095 4095
// fila 1
710 726 742 758 775 792 809 826 844 861 879 897 915 933 952 971
990 1009 1028 1047 1067 1087 1106 1126 1147 1167 1188 1208 1229 1250 1271 1292
1314 1335 1357 1379 1400 1423 1445 1467 1489 1512 1534 1557 1580 1602 1625 1648
1671 1695 1718 1741 1764 1788 1811 1835 1858 1882 1906 1929 1953 1977 2000 2024
2048 2069 2095 2119 2143 2166 2190 2214 2237 2261 2284 2308 2331 2355 2378 2401
2425 2448 2471 2494 2517 2539 2562 2585 2607 2630 2652 2674 2696 2718 2740 2762
2783 2805 2826 2847 2868 2889 2910 2931 2951 2971 2991 3011 3031 3051 3070 3089
3108 3127 3146 3164 3182 3200 3218 3236 3253 3271 3288 3304 3321 3338 3354 3370
// fila 2
0 0 0 1 1 1 2 2 3 3 3 4 4 5 5 6
6 7 8 8 9 10 10 11 12 13 14 15 16 17 18 19
20 22 23 24 26 27 29 30 32 34 36 38 40 42 44 46
49 51 53 56 59 62 65 68 71 74 77 81 84 88 92 96
100 104 109 113 118 122 127 132 137 143 148 154 160 165 171 178
184 191 197 204 211 219 226 234 241 249 257 266 274 283 292 301
310 319 329 339 349 359 369 380 391 402 413 424 436 448 460 472
484 497 510 523 536 549 563 577 591 605 619 634 648 663 679 694
```

Diferencias respecto a N (verificadas sobre 384 entradas): índice global 10 (fila 0, columna 10) N=`3535` vs J/M=`3534`; índice global 193 (fila 1, columna 65) N=`2071` vs J/M=`2069`. Las filas 1 y 2 son ≈`2048·(1−ratio)` y ≈`694·ratio²` (interpolador cúbico de 4 muestras). Otras LUTs: `flip_nibble_lut[16] = {0,8,4,12,2,10,6,14,1,9,5,13,3,11,7,15}` (`J:309`), `tvc_lut[4] = {3,15,63,127}` (`J:310`).

**Desenredado de ROM (CONFIRMADO, `J.rom:196-214` = `J.mcu:1087-1112`):** permutación de 20 bits de dirección `aa[] = {2,0,3,4,1,9,13,10,18,17,6,15,11,16,8,5,12,7,14,19}` y de 8 bits de byte `dd[] = {2,0,4,5,7,6,3,1}`. SHA‑1 de 5 ROMs obligatorias en `J.rom:13-20,105-116`. Es la misma familia que `descramble.c` (§5).

**Loops (CONFIRMADO, `J:985-1005,1054-1065,1083-1094,1112-1123,1141-1152`):**

- `b6 = ram2[7]&0x40` → ping‑pong; `b7 = ram2[7]&0x80` → inversión de dirección; `b15 = ram2[8]&0x8000` → dirección interna del ping‑pong.
- `address = ram1[4]`, `address_end = ram1[0]`, `address_loop = ram1[2]`; `cmp1 = b15 ? address_loop : address_end`.
- Avance: `address_cnt2 = (kon || (!b6 && address_cmp)) ? cmp1 : address_cnt`; `address_add = (!address_cmp && b6 && !b15) || (!address_cmp && !b6)`; `address_sub = !address_cmp && b6 && b15`; `address_cnt = (address_cnt2 + (b7 ? -(add−sub) : (add−sub))) & 0xfffff`; `b15 = b6 && (b15 ^ address_cmp)`.
- Normal (`b6=0`): al end salta a `address_loop`; `b15=0`. Ping‑pong (`b6=1`): sin salto, se invierte `b15` al tocar el límite y cambia el límite entre end y loop. `b7` invierte el signo del paso.
- Envolvente de dirección de **20 bits**, no los 24 del descriptor BE24. IRQ: `active && (ram2[6]&1) && !(ram2[8]&0x4000) && !irq_assert && irq_flag` → `MCU_GA_SetGAInt(5,1)` (`J:1300-1307`); la fórmula de `irq_flag` está marcada `// fixme` (`J:998-1005`).
- Estado final (`J:1407-1414`): `ram2[7] &= ~0xf020; ram2[7] |= nibble<<12 | key<<5` → bits 5 key, 6 b6, 7 b7, 8..11 hiaddr, 12..15 nibble.

### 3.8 TVF y envolventes del núcleo JV-880 (CONFIRMADO en código; distinto de SC-VA)

**TVF (CONFIRMADO, `J:1240-1295`):** dos estados `ram1[3]` / `ram1[1]`, coeficientes `filter = ram2[11]` y `reg2_6 = (ram2[6]>>8)&127`. Rama activa (`if (false)` → `else`, con comentario `// hack: use 32-bit math to avoid overflow`, `J:1272`):

```cpp
int mult1 = reg1 * (int8_t)(filter >> 8);            // coeficiente A
int mult2 = reg1 * (int8_t)((filter >> 1) & 127);    // coeficiente B
int mult3 = reg1 * (int8_t)reg2_6;                   // keyfollow / Q
int v2 = reg3 + (mult1 >> 6) + ((mult1 >> 5) & 1);
int v1 = v2  + (mult2 >> 13) + ((mult2 >> 12) & 1);
int subvar = v1 + (mult3 >> 6) + ((mult3 >> 5) & 1);
ram1[3] = v1;
int tests = (test << 12) >> 12;                      // sign-extend 20 bits
int v3 = tests - subvar;
int v4 = reg1 + ((v3 * (int8_t)(filter >> 8)) >> 6) + (((v3 * (int8_t)(filter >> 8)) >> 5) & 1);
int v5 = v4  + ((v3 * (int8_t)((filter >> 1) & 127)) >> 13) + (((v3 * (int8_t)((filter >> 1) & 127)) >> 12) & 1);
ram1[1] = v5;
float sample = (ram2[6] & 2) == 0 ? float(ram1[3]) : float(v3);   // J:1320
```

La rama muerta (`J:1251-1268`) usa `addclip20` y `subvar ^ 0xfffff, 1` (resta con carry). **No hay evidencia de 4 etapas Chamberlin ni de cutoff de 15 bits en estos tres `pcm.cpp`**: `tvfCutoff` es `uint8_t` (`J.ds:70`). Tratar la ley SC‑VA de §3.3 como referencia de outro modelo, no como hecho JV‑880.

**Envolventes (CONFIRMADO, `J:318-413,514-521,1313-1315`):** tres generadores por voz:

```cpp
calc_tv(&pcm, 0, ram2[3], &ram2[9],  active, &volmul1); // TVP → pitch
calc_tv(&pcm, 1, ram2[4], &ram2[10], active, &volmul2); // TVF → cutoff
calc_tv(&pcm, 2, ram2[5], &ram2[11], active, NULL);     // TVA → nivel
```

`speed = adjust&0xff`, `target = (adjust>>8)&0xff`; `w1 = !(speed&0xf0)`, `w2 = w1 || (speed&0x10)`, `w3 = !0x80 || (!0x40 && (!w2 || !0x20))`; `type` codifica las ramas (`J:318-332`). Dither `flip_nibble_lut[...]` según `tv_counter` y `tvc_lut[type&3]` (`J:334-343`).

```cpp
// lineal, (type & 8) == 0, J:345-365
int shift = (10 - (speed & 15)) & 15;
int sum1 = (target << 11) - ((e != 2 || active) ? (*levelcur << 4) : 0);
int shifted = (sum1 >> shift) - sum1;
int sum2 = (target << 11) + addlow + shifted;
if (write) *levelcur = (sum2 >> 4) & 0x7fff;
if (e < 2) *volmul = (sum2 >> 4) & 0x7ffe;
```

La rama exponencial (`type&8`, `J:366-413`) usa `shift = (((speed>>4)&14) | w2)` y `preshift = (speed&15)<<9`, con limitación de sobreimpulso a `target<<7` (`J:391-400,408-411`). `tv_counter` decrementa 1 por tick mod `0x3fff` y se recarga desde `ram2[31][8]` cuando `!nfs` (`J:514-521`). `eram` empaqueta 14 bits de mantisa + 2 de shift (`J:416-445`). Mezcla final: `pan = ram2[1]` (L = `>>8`, R = `&0xff`), `rc = ram2[2]` (reverb `>>8`, chorus `&0xff`), `slot2 = (slot == reg_slots-1) ? 31 : slot+1`, `reg_slots = (config_reg_3d&31)+1` (`J:1323-1405,450`). M fija 28 en código y J lo restaura; oversampling M=`false`, J=`true`.

**Estructuras de patch del emulador (CONFIRMADO, `J.ds`):** `Tone` = **84 bytes** packed (`:16-102`): `flags` (bits 0–1 grupo de wave, bit 7 on/off) y `waveNumber` (`:18-19`), `tvpEnvTime1..4`/`Level1..4` (`:62-69`), `tvfCutoff` (`:70`), `tvfResonance` (`:71`), `tvfTimeKFKeyfollow` (`:72`), `tvfEnvTime/Level1..4` (`:77-84`), `tvaEnvTime1..4` (`:92-98`), `drySend/reverbSend/chorusSend` (`:99-101`). `Patch` = **362 bytes** (`:106-125`), `RhythmTone` = 44 bytes (`:129-177`), `Rhythm` = 61 tonos / 2684 bytes (`:181-185`). Son descriptores de patch, no de muestra: no contienen start/loop/end.

Nombres de multisample: BE16 para el contador y BE32 para la dirección de tabla, registros de 12 bytes a stride `0x3c`; ROM de fábrica JV‑880 (`romIdx==2`) fuerza `msCount=129`, `msTableAddr=4` (`J.proc:460-508`). Los descriptores BE24 de 18 B solo aparecen en scripts de esta sesión, **no** en estos `pcm.cpp` → no tratarlos como especificación del emulador sin cotejar ROM2 (§5).

**Receta clean-room para ABDShared (sin transcribir código):** módulos `abd::jv::PcmCore` con `PcmState`, `IRomBus` inyectado (banca fuera del DSP), `writeReg/tick/renderSlot`, y submódulos `FixedMath` (`sx20`, `addclip20` saturado, `multi` N), `SampleReader` (DPCM + LUT 3×128), `AddressGenerator` (b6/b7/b15, envolvente 20 bits), `Tvf` (2 polos), `Envelope` (`calc_tv` + `eram`), `Mixer` (pan/envíos/slot2). Usar LUT `3534/2069` (variante JV), `SaturatingMath::On`, `VoiceSlots` dinámico por `config_reg_3d`. Verificar con golden vectors sample‑a‑sample contra J con las 5 ROMs de fábrica, a 64 kHz y con block sizes pares/impares (`tools/blockdrop/blockdrop_test.cpp:8-16` documenta un off‑by‑one por oversampling), más casos límite de cruce de nibble, ping‑pong con `b7`, saturación y sobreimpulso exponencial. **No afirmar bit‑exact hasta que pasen.**

---

## 4. Mapa de parámetros y codec SysEx DT1 de `jv880_synth`

### 4.1 Formato DT1 de JV-880 (CONFIRMADO)

Trama Roland DT1: `F0 41 dev 46 12 aa bb cc dd <data> <checksum> F7`. **La dirección es de 4 bytes** (`aa bb cc dd`), no de 3. Model ID `0x46` confirmado en todos los `.syx` internos y de tarjeta, y en los builders de `jv880_juce` (`EditCommonTab.cpp:491-495`, `EditToneTab.cpp:1514`, `EditRhythmTab.cpp:822`) y Schwung (`jv880_sysex.mjs:4-5`). **`0x6A` NO es un Model ID alternativo**: en el material revisado aparece como offset SysEx de `AmpEnvLevel1` (`EditToneTab.cpp:1235`), opcode `MOVL // 6A` (`emulator/mcu_opcodes.cpp:1659`) y límite de NVRAM `0x6A80` (`jv880_plugin.cpp:70`). No implementar un segundo modelo.

| Bloque | Dirección DT1 | Longitud | Evidencia |
| :--- | :--- | ---: | :--- |
| Patch common | `00 08 20 00` | 34 B | `airwalk.syx` (`41 69 72 77 61 6c 6b 20 20 20 20 20 00 05 7f 66…`), manual `JV880_Manual.pdf.txt:10046` (`Total Size … 22`) |
| Tone 1..4 | `00 08 28 00`, `00 08 29 00`, `00 08 2A 00`, `00 08 2B 00` | 116 B c/u | manual `:10255` (`Total Size … 74`), `jv880_plugin.cpp:2469` |
| Rhythm (nota `n`) | `00 07 <nota> 00`, `nota = 0x40..0x7C` | — | manual `:10349-10401`, `drumset.syx` |

Checksum DT1 validado en todos los mensajes parseados, salvo **3 de 61** en `JV80_Sounds.zip!drumset.syx` (notas 98, 115, 117): hay que filtrarlos al cargar.

### 4.2 Mapa de Tone (offsets dentro del bloque de 116 B; CONFIRMADO)

| Parámetro | Offset | Codificación / evidencia |
| :--- | :--- | :--- |
| Wave Group | `+0`, bits 0..1 | `0=INT`, `1=EXP`, `2=PCM` (manual `:10059-10060`; plugin `:342`) |
| Wave Number | `+1,+2` | **nibblizado** `(b1<<4)|b2`, 0‑based (manual `:10061-10064`, ejemplo `:10293-10295`: `00 07 0F` → 127 → «128 REV Maracas» = ROM2[127]) |
| Tone Switch | `+3` | `1=on` (manual `:10065`) |
| FXM / modulación | `+0x04..+0x21` | manual `:10067-10188` |
| LFO1 | `+0x22` form, `+0x25` rate, `+0x26/+0x27` delay, `+0x2A` pitch depth, `+0x2B` TVF, `+0x2C` TVA | manual `:10186-10205`; plugin `:272-288` |
| LFO2 | `+0x2D..+0x37` | manual `:10208-10226` |
| Pitch | `+0x38` coarse, `+0x39` fine, `+0x3A` random, `+0x3C` key follow | manual `:10229-10234`; plugin `:304-307` |
| TVF | `+0x49` mode, `+0x4A` cutoff, `+0x4B` resonance, `+0x4D` key follow, env `+0x53..+0x5B` | manual `:10170-10207`; plugin `:264-339` |
| TVA | `+0x5C` level, `+0x5D` key follow, `+0x5E/+0x5F` pan, env `+0x69..+0x70` | manual `:10210-10252`; plugin `:270-325` |

Patch Common lleva el nombre ASCII en `+0`; 34 B en total. **Structure 1..10 NO aplica al JV‑880** (`NO DEMOSTRADO`): el mapa MIDI del manual (`:10055-10255`) no contiene ese parámetro; los cuatro tones son independientes y se acoplan por FXM. El enum `roland_struct_1..10` de `Scripts\abdbank_contract.py:34-46` pertenece a la familia JV‑1080. En el banco, `structure_mode="parallel"` es la representación correcta.

### 4.3 Rhythm set (CONFIRMADO)

`drumset.syx` contiene 61 bloques `00 07 <nota> 00`; el byte de dirección **es la nota** y `+0/+1` son Wave Group / Wave Number con la misma codificación nibblizada. Ejemplos reales:

```
nota 75 (0x4B): 00 05 09 01 3b ...  -> wave (5<<4)|9 = 89  = "Bright Kick"
nota 79 (0x4F): 00 05 0c ...        -> wave 92  = "808 Kick"
nota 124(0x7C): 00 07 0c ...        -> wave 124 = "REV Cow Bell"
```

La tabla de nombres del manual coincide 1:1 con ROM2 (`90 Bright Kick` = índice 89, `93 808 Kick` = 92, `125 REV Cow Bell` = 124; `JV880_Manual.pdf.txt:7570-7606`). Notas 64..73 usan todas la onda 99 `Power Tom Hi` con coarse tune 47/53/55/60/64 (escalera de toms desde una sola muestra). En `jv880_nvram.bin` hay patrones de tone/rhythm en `0x67F0..0x7260`, pero no se reprodujo byte a byte ningún bloque SysEx → **NO DEMOSTRADO**.

### 4.4 Mapa de parámetros para `ABDShared::Jv880Synth` (CONFIRMADO salvo nota)

- `typeId = "jv880_synth"`, `displayName = "ABD Roland JV-880"`, `supportsDrumMode() = true`, `supportsBankArchives = true` (§1).
- Claves `setParamByKey`: `common.name`, `common.chorusSend`, `common.reverbSend`; por tone `t{i}.on`, `t{i}.waveGroup`, `t{i}.waveNumber`, `t{i}.fxm`, `t{i}.lfo1.*`, `t{i}.lfo2.*`, `t{i}.pitch.coarse`, `t{i}.pitch.fine`, `t{i}.pitch.keyFollow`, `t{i}.tvf.mode`, `t{i}.tvf.cutoff`, `t{i}.tvf.resonance`, `t{i}.tvf.keyFollow`, `t{i}.tvf.env[0..4]`, `t{i}.tva.level`, `t{i}.tva.pan`, `t{i}.tva.keyFollow`, `t{i}.tva.env[0..4]`, `t{i}.send.dry/reverb/chorus`; rhythm `drum.{note}.waveGroup/waveNumber`. Los rangos exactos de cada byte están en la tabla §4.2 y en el mapa MIDI del manual (0..127 salvo coarse/fine con signo y env en 0..127).
- Codec DT1: `decodeDt1(const uint8_t*, size_t)` → `{modelId=0x46, address[4], payload, checksumOk}`; `encodeDt1` con checksum complemento a 2 módulo 128 (reutilizar `ABDShared\Code\BankManager\SysEx\codec.ts` en la capa TS; en C++ implementar el mismo rol semántico sin duplicar UI).
- Carga: `.syx` internos → Patch Common + 4 Tones; `.syx` de tarjeta → grupo EXP con onda de la tarjeta cargada (la asociación banco ↔ ROM SR‑JV80 concreta es **PROVISIONAL**).
- El motor no debe exponer `structure` 1..10: usar `structureMode="parallel"` y FXM para el acoplamiento.

Se decodificaron 29 patches internos y 896 de tarjeta. Verificación semántica de cinco casos: `Echo Bells` → wave 50 `Fanta Bell`; `FrontBass` → wave 17 `SYN Bass`; `Bright Lead` → wave 65 `Synth Saw 1`; `Daydreams` → waves 1/0 `SA Rhodes 1`/`Ac Piano 1`; `Helicopter 2` → waves 74/76/82 `White Noise`/`Metal Wind`/`Spectrum 1`.

### 4.5 Mapa completo de `jv880_juce` (COPIABLE: consta en C++ con offset/rango)

Alias **J** = `jv880_juce-main\Source\`, **S** = `schwung-jv880-main\`. Los índices SysEx y los offsets internos de NVRAM son **espacios distintos** (`S\PARAMETER_AUDIT.md:159-165`).

**Estructuras internas (`J\dataStructures.h`):** `Tone` = 84 B (`:16-102`), `Patch` = 362 B = `0x16A` con `name[12]`, common 12..25 y tones en 26/110/194/278 (`:106-125`), `RhythmTone` = 44 B (`:129-177`), `Rhythm` = 2684 B = `0xA7C` (`:181-184`). Espejos `DataToSave::patch`/`drums` (`J\PluginProcessor.h:88-89`). Patch temporal en `nvram[0x0D70]`, rhythm temporal en `nvram[0x67F0]` (`J\PluginProcessor.cpp:261-269,398-400`). ROM patches stride `0x16A`: Internal A `0x010CE0`, Internal B `0x018CE0`, expansion `0x008CE0` (`:36-79`); ROM rhythm `0x00E760/0x016760/0x01E760` (`:81-115`). NVRAM/CARDRAM/SRAM de `0x8000` cada una (`J\emulator\mcu.h:276-283`, `mcu.cpp:753-773,925-936`).

**Patch Common** (base `00 08 20`, nombre en `+0` relleno con `0x20`; `J\ui\EditCommonTab.cpp:436-485`):

| Offset | Parámetro | Codificación |
| ---: | :--- | :--- |
| `0x0C` | Velocity Switch | bool |
| `0x0D` / `0x0E` / `0x0F` | Reverb Type / Level / Time | `0..7` / `0..127` / `0..127` |
| `0x10` | Delay Feedback | `0..127`, activo si Reverb Type ≥6 |
| `0x11` | Chorus Type | `0..2` |
| `0x12..0x16` | Chorus Level / Depth / Rate / Feedback / Output | `0..127` / `0..127` / `0..127` / `0..127` / `0..1` |
| `0x17` / `0x18` / `0x19` | Analog Feel / Patch Level / Pan | `0..127` / `0..127` / `−64..63` (envía `+64`) |
| `0x1A` / `0x1B` | Bend Range Down / Up | `−48..0` (`+64`) / `0..12` |
| `0x1C` | Key Assign | enum |
| `0x1D` / `0x1E` / `0x1F` / `0x20` / `0x21` | Solo Legato / Portamento SW / Mode / Type / Time | bool / bool / enum / enum / `0..127` |

Bitfields (`EditCommonTab.cpp:168-194,282-285,317-326`): `revChorConfig = reverbType | chorusType<<4 | velocitySwitch<<7`; `chorusLevel = level | chorusOutput<<7`; `flags = bendUp | portaMode<<4 | soloLegato<<5 | portaSwitch<<6 | keyAssign<<7`; `portamentoTime = time | portaType<<7`. Globales: master tune `0x01`, reverb `0x04`, chorus `0x05` (`J\ui\SettingsTab.cpp:86-108`).

**Patch Tone** (base `00 08 (0x28+toneIdx)`, `toneIdx=0..3`):

| Bloque | Offsets → parámetro |
| :--- | :--- |
| Cabecera/matriz | `00` wave group; `01` waveform **2B**; `03` tone SW; `04` FXM SW; `05` FXM depth−1; `06/07` vel low/high; `08` CC7 recv; `09` sustain; `0A..21` MW/AT/EXP targets+depths alternados (depths `+64`) |
| LFO1 | `22` wave, `23` offset, `24` key sync, `25` rate, `26` delay 2B, `28` fade mode, `29` fade time, `2A` pitch, `2B` TVF, `2C` TVA (destinos `+64`) |
| LFO2 | `2D` wave, `2E` offset, `2F` key sync, `30` rate, `31` delay 2B, `33` fade mode, `34` fade time, `35` pitch, `36` TVF, `37` TVA |
| Pitch | `38` coarse `+64`, `39` fine `+64`, `3A` random, `3B` pitch KF, `3C` vel sens `+64`, `3D/3E` T1/T4 sens, `3F` time KF, `40` env depth `+64`, `41..48` env T1..T4 / niveles `+64` |
| TVF | `49` mode, `4A` cutoff, `4B` resonance, `4C` reso mode, `4D` KF, `4E` vel curve, `4F` vel sens `+64`, `50/51` T1/T4 sens, `52` time KF, `53` env depth `+64`, `54..5B` env T1..T4 / niveles |
| TVA | `5C` level, `5D` level KF, `5E` pan 2B `+64`, `60` pan KF, `61` delay mode, `62` delay time 2B, `64` vel curve, `65` vel sens `+64`, `66/67` T1/T4 sens, `68` time KF, `69..6F` env T1..T4 / niveles (`6A` = AmpEnvLevel1) |
| Sends/out | `70` dry, `71` reverb, `72` chorus, `73` output select |

Rangos (`J\ui\EditToneTab.h:192-378`): mayoría `0..127`; sensibilidades/depths `−63..63` o `−60..60`; coarse `−48..48`, fine `−50..50`, pan `−64..64`; FXM depth `1..16` → `depth−1`; LFO delay/fade `0..128` con `128 = Key Off`. Menús (`EditToneTab.cpp:203-205,339-361,442-464,575-579,678-679`): LFO wave `Triangle/Sine/Sawtooth/Square/Random1/Random2`; offset `−100/−50/0/+50/+100`; filter `Off/Lowpass/Highpass`; reso `Soft/Hard`; output `Main/Sub`; delay `Normal/Hold/Playmate`; 12 destinos MW/AT/EXP. La lista `TONE_PARAMS` de Schwung reproduce la secuencia y los huecos `0x02`, `0x27`, `0x2C`, `0x5F` (`S\src\jv880_sysex.mjs:44-161`).

**Rhythm Set** (61 tonos, notas 36..96; `toneCount = index`):

- Dirección `00 07 (0x40 + toneCount)` → `0x40..0x7C` (`J\ui\EditRhythmTab.cpp:803,843`), coincidente con `drumset.syx`. La variante de Schwung `nota+0x40` → `0x64..0xA0` produce bytes >`0x7F`: **PROVISIONAL / probablemente errónea**.
- Offsets (`EditRhythmTab.cpp:547-705,726-791`): `00` wave group, `01` waveform 2B, `03` tone SW, `04` coarse `+64`, `05` mute group, `06` env mode, `07` fine `+64`, `08` random, `09` bend range, `0A` pitch vel sens `+64`, `0B` pitch time sens, `0C` pitch env depth `+64`, `0D..14` env ×4, `15` filter mode, `16` cutoff, `17` resonance, `18` reso mode, `19` vel sens, `1A` time sens, `1B` depth, `1C..23` env ×4, `24` level, `25` pan 2B `+64`, `27` vel sens, `28` time sens, `29..30` env ×4, `31` reverb, `32` chorus, `33` output.
- Bitfields (`EditRhythmTab.cpp:401-403,409-410,415-417,428-433,445,551-565,726-788`): `flags = waveGroup | toneSwitch<<7`; `muteGroup = mute | envMode<<5`; `bendRange = pitchTimeSens | bendRange<<4`; `tvfResonance = reso | resoMode<<7`; `tvfTimeVelLpfHpf = filterEnvTimeSens | filterMode<<4`; `tvaTimeVelocity = ampEnvTimeSens`; `tvaPan = pan+64` al escribir y `pan−64` al leer. Rangos (`EditRhythmTab.h:126-211`): mute `0..31`, bend `0..12`, coarse `−48..48`, fine `−50..50`, pan `−64..64`.
- Observación: `pitchFine` envía `+64` pero el struct y `updateValues()` guardan/leen crudo (`EditRhythmTab.cpp:413,559-561`): replicar el comportamiento observado, no «corregirlo».

**Transporte/checksum:** header `F0 41 10 46 12`, device `0x10`, DT1 `0x12`, fin `F7`; checksum de jv880_juce = suma de address+data, si `>128` restar `128`, luego `128 − suma` (`EditToneTab.cpp:1500-1517`); Schwung = `0x80 − (sum & 0x7F)` con `0x80 → 0` (`jv880_sysex.mjs:319-325`). Datos de 2 bytes se envían como high/low nibbles (`EditToneTab.cpp:1538-1539`). La UI inyecta los bytes en la UART del MCU (`mcu.cpp:1002-1026,1403-1420`); no existe parser DT1 C++ explícito en el emulador → la capa de carga de ABDShared debe implementarlo.

**Convención de nombre:** `typeId = "jv880_synth"` sigue el sufijo `_synth` de `mcs48_synth` (`ABDShared\Code\SynthEngines\Mcs48\Mcs48SoundEngine.h:49`) y el de `structured_rompler` (`StructuredRomplerEngine.h:62`); no hay colisión `jv880` en `ABDShared\Code`. `Structure 1..10` queda **NO MODELOD** también en `jv880_juce` y Schwung (solo aparece como «layout de memoria/dump», `jv880_plugin.cpp:74,90,102,3692`).

---

## 5. Cierre del mapeo WAV ↔ WaveROM

### 5.1 Corrección de la tabla de nombres (CONFIRMADO)

Los 129 registros de `rom2@0x000000`, stride `0x3C`, **son nombres de onda** («No. Wave Name», manual `JV880_Manual.pdf.txt:7560-7610`), no nombres de patch; el generador actual ya los documenta así. Por eso comparar nombres SysEx contra esa tabla daba `matchROM=None`. Base correcta del registro: `0x000004 + i*0x3C`, nombre en `+0` (12 chars). El registro 0 contiene `41 63 20 50 69 61 6e 6f 20 31 20 20` = `"Ac Piano 1  "`; el byte `0x40` está en `+3` respecto a la base 0 (de ahí el antiguo off‑by‑one).

### 5.2 Cadena real Patch → Tone → Wave → descriptor → PCM (CONFIRMADO)

```
SysEx tone +1/+2 -> waveNumber = (hi << 4) | lo        (129 ondas internas)
waveNumber       -> registro de 60 B en rom2 + 4 + waveNumber*0x3C
registro +0x1C   -> 12 índices BE16 de descriptores, terminados en 0xFFFF
índice BE16      -> descriptor de 18 B en rom2 + 0x1E40 + idx*18
                    start [+1..+3], loop [+4..+6], end [+7..+9] (BE24)
BE24 -> chip/byte: chip = addr >> 21; st = addr & 0x1FFFFF;
                   half = st < 0x100000 ? 0 : 1;
                   sample = st - (half == 0 ? 0x08000 : 0x108000)
chip 0/1         -> jv880_waverom1/2.bin, descrambled con width=8
descrambled      -> FCE-DPCM -> PCM32 -> word alta -> PCM16 del banco
```

La base `0x1E40` es la entrada canónica (flag en `+0`); leer desde `0x1E41` con los campos desplazados un byte produce las mismas direcciones absolutas de `start/loop/end`, pero deja el `rootKey` fuera de sitio. El registro de onda 0 contiene `41 63 20 50 69 61 6E 6F 20 31 20 20` = `"Ac Piano 1  "`. Ejemplo de descriptor 0 @`0x1E40`: `7D | 1F BD 61 | 1F F7 30 | 1F FE BF | 00 00 | 00 | 28 | 03 | CE | 04 | 00` → `start=0x1FBD61`, `loop=0x1FF730`, `end=0x1FFEBF`, `loopType=0`, `rootKey=0x28` (40). `Fanta Bell` (wave 50) usa índices 307..312; el descriptor 307 @`0x33D6` empieza `7F | 2E 50 40 | 2E 70 19 | 2E 7A AC`. `SYN Bass` (17) → 133..142; `SA Rhodes 1` (1) → 11..19; `White Noise` (74) → 516; `Metal Wind` (76) → 518; `Spectrum 1` (82) → 528, 529.

La tabla canónica tiene **577 descriptores** (0..576) en v1.0.0 y v1.0.1: el índice 576 es el máximo referenciado por los 129 registros (wave 128 `REV Crash 1`) y **los 577 rangos BE24 caen dentro de las regiones PCM FCE‑DPCM**. El antiguo escaneo heurístico (`wave_descriptors()`) hallaba 426 candidatos y solo 233 ondas; el recuento de 425/426 de la auditoría previa venía de un filtro demasiado estrecho (`loopType==0`, `byte16==4`) y no es la tabla real. `loopType` toma valores 0..6; `byte16` es 4 en 567/577 y 3 en 10; `rootKey` en `+0x0D` es nota MIDI (**CONFIRMADO**, picos en 60/72/96/79 y 376/425 en 24..96 en el muestreo previo). `byte14` (1..6) y `byte15` (0..252) son **PROVISIONAL**; no se inventa `fineTune` a partir de ellos. Fuente independiente: `mpc-vst-jv880-master__src__dsp__jv880_plugin.cpp:3337-3356`.

### 5.3 Scrambling y codec: CONFIRMADO byte a byte

`descramble.c` detecta las dos WaveROMs como `JV880, width 8` (`Roland`@`0x00`, `JV80`@`0x07`). Sus permutaciones son biyecciones:

| Función | Permutación (entrada → salida) |
| :--- | :--- |
| `descramble_data8` | `{0:1, 1:7, 2:0, 3:6, 4:2, 5:3, 6:5, 7:4}` (idéntica por byte en `data16`) |
| `descramble_addr8` | `{0:1, 1:4, 2:0, 3:2, 4:3, 5:15, 6:10, 7:17, 8:14, 9:5, 10:7, 11:12, 12:16, 13:6, 14:18, 15:11, 16:13, 17:9, 18:8}` (bits 19–20 preservados) |
| `descramble_addr16` | `{0:0, 1:4, 2:2, 3:3, 4:1, 5:8, 6:12, 7:6, 8:13, 9:11, 10:9, 11:16, 12:7, 13:5, 14:14, 15:17, 16:10, 17:15, 18:18}` (SRX/SC‑88) |

Tras descrambled, ambas WaveROMs tienen ROM ID `INT100` @`0x20..0x25` y fecha `1991-08-25` @`0x30..0x39`. Cada chip de 2 MiB tiene dos mitades: tabla de nibbles en `0x00000..0x07FFF` / `0x100000..0x107FFF` y **0xF8000 muestras FCE‑DPCM** en `0x08000..0x0FFFF` / `0x108000..0x1FFFFF`. El byte de shift está en `shift_addr = ((addr & 0xFFFFF) >> 5) | (addr & 0xF00000)`; usar `addr >> 5` a secas rompe la segunda mitad. Decoder:

```python
data = int8(ROM[addr])
nib  = ROM[shift_addr] >> 4 if (addr & 0x10) else ROM[shift_addr] & 0x0F
valor = acumulado += (data << nib) << 14      # int32, múltiplo de 0x4000
```

Los cuatro WAV previamente etiquetados como «descrambled» son **exactamente** este decode (1 015 808/1 015 808 words int32, 100 %):

| WAV | Origen | SHA256 del payload |
| :--- | :--- | :--- |
| `jv880_descrambled1_a.wav` | ROM1 descrambled `0x08000..0x0FFFF` | `098447432db847415cb2ab0a59aa5b480a21a0d3981cddae3521cda42b4c6b9c` |
| `jv880_descrambled1_b.wav` | ROM1 `0x108000..0x1FFFFF` | `e2c7e2b543b0e18012e2b8b6e7e1c359be0c1eed0111408ef78a73470abf6de4` |
| `jv880_descrambled2_a.wav` | ROM2 `0x08000..0x0FFFF` | `c92168e5b10c333bf1f2b46f6d458d45cd9598cad01bcb2707eb3c412e76486b` |
| `jv880_descrambled2_b.wav` | ROM2 `0x108000..0x1FFFFF` | `79e2fb41b20fab534e01d4c4484725eeb1653775a00e156517c20838d557296` |

El `smpl` loop start `0xFFFF8000` de esos WAV es un underflow del generador, no dato de loop. Las firmas no aparecen en ninguna SR‑JV80: los WAV salen solo de las dos WaveROM internas.

### 5.4 Generador aplicado y banco regenerado (CONFIRMADO)

`Scripts\extract_and_build_jv880_bank.py` ya no usa `off + 4` ni los WAV precocinados: implementa `descramble_addr8/data8` vectorizados, el decoder FCE‑DPCM, la tabla de 577 descriptores y los 129 registros de onda. Cada tono toma hasta 4 partials por sus índices BE16; `rootKey` se copia directamente; `fineTuneCents = 0`; `loopType`/flags/bytes 14–16 se conservan como metadata y **no** se interpreta su semántica. El kit se construye con las 61 asignaciones de `JV80_Sounds.zip!drumset.syx`, descartando los 3 mensajes con checksum inválido (notas 98, 115, 117).

Resultado de `python Scripts\extract_and_build_jv880_bank.py` y de `validate_bank()`:

| Banco | Ondas | Tonos | Kits / slots | Frames | SHA256 |
| :--- | ---: | ---: | :--- | ---: | :--- |
| `WebUI\public\banks\PENDING\Roland_JV880.abdbank` | 577 | 129 | 1 / 58 | 4 343 575 | `b225cd624e49396b002af8eea048da33d0b96d752ee0f1d69209f30c83aec57a` |
| `WebUI\public\banks\Roland_JV880.abdbank` | 577 | 129 | 1 / 58 | 4 343 575 | `b225cd624e49396b002af8eea048da33d0b96d752ee0f1d69209f30c83aec57a` |

Ambos archivos son byte‑idénticos (9 155 393 B), `contract_problems()` devuelve `[]` y `PENDING/` se conserva como staging. Verificaciones puntuales: `tone_0001` = `Ac Piano 1` (wave 0, descriptores 0..10); `tone_0051` = `Fanta Bell` (wave 50, 307..312); `tone_0075` = `White Noise` (wave 74, 516); nota 75 → `Bright Kick` (wave 89), nota 79 → `808 Kick` (wave 92), nota 124 → `REV Cow Bell` (wave 124).

### 5.5 Estado de cierre

| Elemento | Veredicto |
| :--- | :--- |
| Tabla de ondas 129×60 B en `rom2+4`, nombre en `+0` | CONFIRMADO |
| Índices BE16 en `+0x1C` → 577 descriptores 18 B @`0x1E40` | CONFIRMADO |
| Codificación nibblizada del waveNumber en SysEx | CONFIRMADO |
| 5 patches verificados semánticamente contra ROM2 | CONFIRMADO |
| Rhythm note→onda desde `drumset.syx` | CONFIRMADO (61 bloques, 3 checksum malos) |
| Scrambling JV (`width=8`) y equivalencia WAV↔WaveROM | CONFIRMADO (4/4 payloads exactos) |
| Banco regenerado, validado y copiado a catálogo | CONFIRMADO (SHA256 `b225cd62…`) |
| Structure 1..10 en JV‑880 | NO APLICA / NO DEMOSTRADO |
| `rootKey` del descriptor (`+0x0D`) | CONFIRMADO |
| `loopType` (`+0x0C`) y bytes 14–16 | PROVISIONAL: metadata, sin semántica afirmada |
| Parámetros TVF/TVA/Pitch/LFO de patch en el banco | NO APLICADOS: documentados en §4, no implementados en el generador |
| Tarjetas SR‑JV80 (19) | CONFIRMADO: geometría propia y 19 bancos propios generados, §6 (no incluidas en este banco) |

---

## 6. Tarjetas SR-JV80: geometría verificada y bancos generados

Análisis independiente de las 19 imágenes de 8 MiB de `jv880_rompack_v1.zip` (traducción de
`descramble_addr8/data8` verificada como biyección 8 388 608/8 388 608 direcciones y 256/256
valores de dato). **Ninguna de estas tarjetas se ha mezclado en el banco JV-880 interno de §5**:
tienen tablas y codec propios. En su lugar se han generado 19 bancos `.abdbank` independientes y
registrados en el catálogo (`Scripts\extract_and_build_srjv80_banks.py`).

### 6.1 Inventario (CONFIRMADO)

La tabla anterior mezclaba columnas: el valor etiquetado «Patches» era en realidad `ms_cnt`, y el
etiquetado «Descriptores» era `wd_cnt-1`. Queda **superseded** por los cuatro campos BE leídos
directamente de la cabecera descrambled. Cada celda es `conteo @ offset`; los offsets son BE32.

| # | Tarjeta | Descriptores `u16@0x60` / `u32@0x80` | Multisamples `u16@0x62` / `u32@0x84` | Patches `u16@0x66` / `u32@0x8C` | DrumKits `u16@0x68` / `u32@0x90` | ROM ID / fecha | SHA256 (raw) |
|---:|---|---|---|---|---|---|---|
| 1 | Pop | 831 @`0x7FC592` | 224 @`0x7F9112` | 145 @`0x7EC408` | 0 | `POP100` / 1992-02-16 | `5b95bc7b0d54b6152499b114bd098f22698606214cc33beb4939e3c214320f27` |
| 2 | Orchestral | 616 @`0x7FD4B0` | 174 @`0x7FABE8` | 255 @`0x7E4352` | 0 | `ORC100` / 1992-11-11 | `3a0c775990923e1d81d139db79ebbf7bf093ae453685601c0f739d8704c18c65` |
| 3 | Piano | 393 @`0x7FE45E` | 73 @`0x7FD342` | 111 @`0x7F364C` | 0 | `PNO100` / 1992-11-04 | `b5dede02ed74a4441fe8c783933319bc306e09427e119cf4aedd47fb64b0d824` |
| 4 | Vintage Synth | 1604 @`0x7F8F38` | 255 @`0x7F5374` | 255 @`0x7DEADE` | 0 | `SYN100` / 1993-10-03 | `e1b5a051f80e403f72d0a23cefd16e3dd16c0e2c4d7b0c08547066d6796784b3` |
| 5 | World | 733 @`0x7FCC76` | 255 @`0x7F90B2` | 255 @`0x7E281C` | 1 @`0x7E1DA0` | `ETH100` / 1994-04-21 | `beac13fe7ea8bcf8d680e716a23b0a9eba80279825e7f5f6cdb6b412ca31251c` |
| 6 | Dance | 741 @`0x7FCBE6` | 255 @`0x7F9022` | 255 @`0x7E278C` | 4 @`0x7DFD9C` | `DNC102` / 1995-02-08 | `593cb8f9b8b09a6264e2109b98d2b7dc86f45535522cffb306b73218eb25e362` |
| 7 | Super Sound Set | 779 @`0x7FC93A` | 255 @`0x7F8D76` | 220 @`0x7E565E` | 4 @`0x7E2C6E` | `CAR015` / 1995-04-03 | `7415fc3e90ad935afd3271469694ef37a1a7467bc89049a81f87b3f0d8462dc4` |
| 8 | Keyboards 60s/70s | 1232 @`0x7FA960` | 255 @`0x7F6D9C` | 255 @`0x7E0506` | 0 | `GTO023` / 1995-07-24 | `cb717d4bdfc543eac85876610bba517e9126bb93ebb22b50c53785b820a62f6a` |
| 9 | Session | 507 @`0x7FDC5A` | 206 @`0x7FAC12` | 200 @`0x7E9142` | 4 @`0x7E6752` | `COL100` / 1996-01-29 | `728696f063fc629f637384f0c92fafc6fa35d3678f77e2ec06254a5ff4b17c74` |
| 10 | Bass & Drum | 745 @`0x7FCB9E` | 241 @`0x7F9322` | 197 @`0x7E7C90` | 4 @`0x7E52A0` | `BSD015` / 1996-09-15 | `66521e60b9b171a0e50be9c329a553831054445c98cd3f6d93a0d111bc90ca7a` |
| 11 | Techno | 1142 @`0x7FAFB4` | 255 @`0x7F73F0` | 255 @`0x7E0B5A` | 4 @`0x7DE16A` | `DC2040` / 1997-07-20 | `542d4f3c3bd10d4fa2103a21836d5e353b3c0a3a82ac1919e7b55bd37b7b388c` |
| 12 | HipHop | 804 @`0x7FC778` | 255 @`0x7F8BB4` | 255 @`0x7E231E` | 4 @`0x7DF92E` | `HHP100` / 1998-02-15 | `665668964d183dc7da088f4a05ee1e6b5b015b5695d99622c07e5be478588017` |
| 13 | Vocal | 307 @`0x7FEA6A` | 82 @`0x7FD732` | 128 @`0x7F2232` | 0 | `CHR104` / 1998-06-22 | `4812601f01f7753f4fbb3c6a6893a974de2c52cd98000ca7de7e94577ffc3e2f` |
| 14 | Asia | 529 @`0x7FDACE` | 175 @`0x7FB1CA` | 168 @`0x7EC43A` | 4 @`0x7E9A4A` | `ASI100` / 1998-08-15 | `e519737fc4c2350350aaead72703f345889bd30aacb6784fdc20fc3095b77bbe` |
| 15 | Special FX | 441 @`0x7FE0FE` | 248 @`0x7FA6DE` | 204 @`0x7E8666` | 4 @`0x7E5C76` | `SFX100` / 1999-02-15 | `37ed26231d33b92ec0f1d4347e58fa06304c84d10baee1de473d9298ce99da4d` |
| 16 | Orchestral II | 478 @`0x7FDE64` | 153 @`0x7FBA88` | 214 @`0x7E8BEC` | 4 @`0x7E61FC` | `FLM101` / 1999-02-14 | `93a2a944c1a7f7be33a7b98cb642a5791213cb2a653269c2e96eaf722c93d1c0` |
| 17 | Country | 749 @`0x7FCB56` | 247 @`0x7F9172` | 210 @`0x7E687E` | 4 @`0x7E3E8E` | `CTR101` / 1999-08-14 | `b4126e51b929929a82721f120b4f2f3f1e994912994d0c89e39c034087707469` |
| 18 | Latin | 686 @`0x7FCFC4` | 255 @`0x7F9400` | 203 @`0x7E74F2` | 4 @`0x7E4B02` | `LTN100` / 2000-03-09 | `b373ea7af202858ef95922cd09bdb22fce78c75ef0e7a63836330164c632f96b` |
| 19 | House | 705 @`0x7FCE6E` | 255 @`0x7F92AA` | 156 @`0x7EB612` | 4 @`0x7E8C22` | `House1` / 2000-08-11 | `97c763ebe67deb6507659fa08f6ea4383f28ea80d28f557784ed4ce4ddfb04e6` |

`sum(raw) & 0xFFFFFFFF` coincide con el checksum del nombre en 19/19. Como `descramble_data8` es
una permutación de bits, la suma es igual en crudo y descrambled: el CS no distingue cuál se usó.
Cuando `d_cnt=0` el campo `d_off` es residual (0 o igual a `p_off`) y no se usa; por eso no aparece
en la tabla. El rango de BE24 referenciados va de `0x008000` a `0x7EACCE` según tarjeta, pero
**no es una región contigua garantizada**.

### 6.2 Cabeceras y tablas (CONFIRMADO)

Tras `descramble_addr8/data8`: ROM ID en `0x20..0x25`, diez ceros en `0x26..0x2F`, fecha ISO en
`0x30..0x39` y `FF` en `0x3A..0x3F`. En crudo solo es legible la cadena `Roland JV80 O.S.… Ver1.00`
en `0x00..0x1F` (punto fijo de la permutación en card01, repetido en `0x100000`); el resto del cuerpo
solo adquiere estructura tras el descrambling.

| Estructura | Tamaño | Campos verificados |
| :--- | ---: | :--- |
| Descriptor | 18 B | `+0` flag, `start/loop/end` BE24 en `+1..+3`, `+4..+6`, `+7..+9`; `+10..+11` reserva; `loopType +0x0C`; `rootKey +0x0D` (nota MIDI); `+0x0E..+0x11` metadata |
| Multisample | `0x3C` B | nombre 12 B `+0..+0x0B`, 16 zonas `+0x0C..+0x1B`, 16 índices BE16 de descriptor `+0x1C..+0x3B` con terminador `0xFFFF` |
| Patch | `0x16A` B | nombre 12 B `+0..+0x0B`, common 14 B `+0x0C..+0x19`, 4 tones de 84 B desde `+0x1A`; en cada tone `flags&3` es `waveGroup` y `+1` el `waveNumber` |
| Rhythm kit | 2684 B | 61 `RhythmTone` de 44 B, notas MIDI 36..96; el par `waveGroup/waveNumber` ocupa los dos primeros bytes de cada tone |

La base canónica es la de la tabla de descriptores; las demás bases salen de la cabecera. Ejemplo
card01, descriptor 0 @`0x7FC592`: `59 0C A9 80 | 0D 2A BC | 0D 4D 2D | 00 00 | 00 | 24 | 04 1B 04 00`
→ `start=0x0CA980`, `loop=0x0D2ABC`, `end=0x0D4D2D`, `loopType=0`, `rootKey=36`. El multisample 0
@`0x7F9112` es `"Grand sft 1A"` con índices BE16 `0..15`. `WebUI\public\banks\jv880\index.json`
guarda en `c4Waves[m]` el **descriptor+1** del multisample `m` (`c4Waves[0]=7` → descriptor 6 para
`"Grand sft 1A"`). En los patches, `waveGroup=0`
selecciona la WaveROM interna JV-880 (§5) y `waveGroup!=0` un multisample de la tarjeta indexado por
`c4Waves[waveNumber]-1`.

### 6.3 Formato de muestra de las tarjetas: FCE-DPCM de hardware (CONFIRMADO)

Los BE24 apuntan a offsets de byte de la imagen **descrambled** y usan la misma tabla de escalado
que las WaveROM internas (§5.3): `shift_addr = ((idx & 0xFFFFF) >> 5) | (idx & 0xF00000)` y
`nibble = (shift >> 4) & 0x0F` si `idx & 0x10`, si no `shift & 0x0F`. Para el descriptor 0 de
card01 (`start=0x0CA980`) los primeros 32 bytes de esa tabla son `0x43` (nibbles 4 y 3), valores
válidos de escala hardware.

La evidencia que descarta la interpretación PCM8 lineal previa es el salto sample-a-sample: con
`int8 * 256` el descriptor 0 da `maxDiff = 1.2422` (normalizado a 32768), incompatible con audio;
con FCE-DPCM da `0.0140`. El decoder aplicado es idéntico al de §5.3:

```python
samp = dec[start:end].astype(np.int8).astype(np.int64)
preshift = samp << 10
shift_val = (10 - nibble) & 15
delta = ((preshift << 1) >> shift_val) >> 1
```

Cada descriptor integra sus deltas desde acumulador 0 con `addclip20` saturante de 20 bits,
elimina la continua y emite `buf[k] = clip(sx20(ref) >> 4, -32768, 32767)` como PCM16 mono a
32 000 Hz. La integración vectorial (`cumsum` + `clip` a `[-2^19, 2^19-1]`) se verificó byte a byte
contra el `addclip20` escalar de `extract_and_build_jv880_bank.py` en 6 descriptores reales.

**Consecuencia para la implementación:** el lector de muestras comparte el códec FCE-DPCM de
§5.3; lo que cambia por banco es la geometría de las tablas y la posición de los BE24. No se ha
demostrado que la geometría de JV-1080 sea esta.

### 6.4 Generador aplicado y bancos publicados (CONFIRMADO)

`Scripts\extract_and_build_srjv80_banks.py` descrambla cada imagen con `AA`/`DD`, lee las cuatro
tablas de la cabecera, decodifica FCE-DPCM→PCM16 y emite un `.abdbank` por tarjeta. Los `waveId` son
**exactamente** `w_0001 .. w_<wd_cnt>` en orden de tabla de descriptores, sin saltos: así
`c4Waves[j]` (descriptor+1) apunta siempre a la onda correcta. Los tonos se crean desde los 16
índices de cada multisample y desde los 4 tones de cada patch; los kits desde las 61 asignaciones
de cada rhythm kit. Los campos sin semántica demostrada se conservan como metadata.

Resultado de `python Scripts\extract_and_build_srjv80_banks.py`, `validate_bank()` y verificación
cruzada de **todas** las ondas (PENDING vs catálogo, `contract_problems()`, waveIds consecutivos,
sample rate, RMS y `maxDiff = max|x[k]-x[k-1]| / 32768 <= 0.5`):

| Banco (`WebUI\public\banks\`) | Ondas | Tonos | Kits | SHA256 (PENDING = catálogo) |
| :--- | ---: | ---: | ---: | :--- |
| `Roland_SR_JV80_01_Pop.abdbank` | 831 | 364 | 0 | `ec7ea9b222e838bcfc887fe682422e874772ee48ef7c054fe792a18d8a7f62a4` |
| `Roland_SR_JV80_02_Orchestral.abdbank` | 616 | 428 | 0 | `4c8281f2c896ff86898a5134b8b96450defba2089bf8ec637d8fa222f5ac8320` |
| `Roland_SR_JV80_03_Piano.abdbank` | 393 | 181 | 0 | `3802787100085f1a40869de5db794f1fe5978b9875e78dc24a9a6e4bcbfda5b9` |
| `Roland_SR_JV80_04_Vintage_Synth.abdbank` | 1604 | 510 | 0 | `35063211649a30c2f30e49821a67955cf0185d924fb4e697d0ccd0f13e37a2f5` |
| `Roland_SR_JV80_05_World.abdbank` | 733 | 510 | 1 | `ba949dd909c503550804e5a2085b37b8bde8c043c74d44fb81b60e883a250655` |
| `Roland_SR_JV80_06_Dance.abdbank` | 741 | 504 | 4 | `cd85e36898ce958cfd9bf5023963345ffd26be2d134483aad42efa610ec8f60b` |
| `Roland_SR_JV80_07_Super_Sound_Set.abdbank` | 779 | 475 | 4 | `258e122540ce83f26b444bd3f3f3e984634b9b790ac79b9bc0de8d7c4b45f91f` |
| `Roland_SR_JV80_08_Keyboards_60s70s.abdbank` | 1232 | 510 | 0 | `5b52208bfec2425dcdb8c99c0b438f6523fa2cbcd35f2b8cb15c748532648872` |
| `Roland_SR_JV80_09_Session.abdbank` | 507 | 406 | 4 | `f8e9d0b914cf8874dffdabb6c2e49f08050694418598b735aedd64fd902b0238` |
| `Roland_SR_JV80_10_Bass_Drum.abdbank` | 745 | 438 | 4 | `dc468ba4565b8ff3f421648c81d783172da8919f23994611451a86850f14b940` |
| `Roland_SR_JV80_11_Techno.abdbank` | 1142 | 509 | 4 | `10754b29db768612209db6ed5feee22c3f05335e110e51c8fcf96d7df141b5de` |
| `Roland_SR_JV80_12_HipHop.abdbank` | 804 | 494 | 4 | `fd3cac5509ff97af5dfcbe2c5254753cad47a532c577c32c80d2b6c1885a120c` |
| `Roland_SR_JV80_13_Vocal.abdbank` | 307 | 210 | 0 | `480f607c48fe586e3ba75bc287d482b738e3b916204972f1fe401866c95c3736` |
| `Roland_SR_JV80_14_Asia.abdbank` | 529 | 343 | 4 | `c3c54ddfad1c436526da594a76b073692e146a1a54080160c43564bcc961b76d` |
| `Roland_SR_JV80_15_Special_FX.abdbank` | 441 | 450 | 4 | `eb5067c52144600c233e53ddb26e311c4e3122489c89d36d10fd605cd0118dfe` |
| `Roland_SR_JV80_16_Orchestral_II.abdbank` | 478 | 367 | 4 | `e5f36b85f24c1559f465ea0685fc8f96ca2aaf4b5a65f13359818362167cc200` |
| `Roland_SR_JV80_17_Country.abdbank` | 749 | 457 | 4 | `3cbc5b3626857f4f1e553b3361ce5abae0ac3636b719638a4df4cd8af3c7159a` |
| `Roland_SR_JV80_18_Latin.abdbank` | 686 | 453 | 4 | `12184986508013c26a67ce4fa6a99df43d51f0b14ea512612ad6c405b12f03e9` |
| `Roland_SR_JV80_19_House.abdbank` | 705 | 374 | 4 | `20696edc4b8c783f11340892d02dcf35aab4250e33410d5cf31f169d117375f0` |

Total: 14 022 ondas, 509.6 MiB, `contract_problems() == []` en los 19, waveIds consecutivos,
PCM16 mono a 32 kHz, `maxDiff` máximo **0.24805** (todos < 0.5) y `PENDING/` byte-idéntico al
catálogo. `WebUI\public\banks\index.json` pasa de 15 a 34 entradas sin ids ni filenames duplicados,
con la descripción actualizada a FCE-DPCM. El barrido completo encuentra 13 descriptores
silenciosos que se conservan para no romper la correspondencia `waveId ↔ descriptor`: 11 regiones
de 19 frames en las zonas de relleno `0x3xxxxx`/`0x5xxxxx` y 2 descriptores inválidos de card17
(`loop < start`) sustituidos por 2 frames. Las otras **14 009 ondas reales tienen RMS > 0**.

### 6.5 Límites y discrepancias (PROVISIONAL)

* La semántica de `+0x0A..+0x0B` y `+0x0E..+0x11` en los descriptores sigue siendo inferida;
  `loopType` y `rootKey` están confirmados, el resto se conserva solo como metadata.
* La región PCM contigua desde `~0x008000`, los huecos entre muestras y la ausencia de estéreo son
  inferencias estadísticas, no campos declarados. Card17 tiene datos no clasificados tras
  `0x7FF89F`.
* El análisis previo de `jv880_rom2.bin` contaba solo 54 descriptores desde `0x1E41`; esa imagen no
  es la `jv880_rom2_1.0.1.bin` canónica de §4/§5 (577 descriptores desde `0x1E40`). La diferencia
  queda **PROVISIONAL** y no altera los bancos generados.
* La correspondencia de un `.syx` de tarjeta con una ROM SR-JV80 concreta se apoya en
  `expBankId`/`c4Waves`, pero sigue sin verificarse contra hardware.
* No existe vector dorado de hardware: la exactitud bit a bit del DSP del motor JV-880 queda sin
  demostrar. Los contenidos numéricos de las LUT SC-VA requieren un export desde `SCCore.dll`
  licenciada.
