# Corpus local y validación

## 1. Bancos disponibles

Inventario comprobado en local:

| Ruta | Contenido |
|---|---|
| `D:\desarrollos\ABDSynths\_RESOURCES\E-MU\EMULATOR III\Vintage Keys\` | 727 `.ebl` + 1 `.exb` |
| `D:\desarrollos\ABDSynths\_RESOURCES\E-MU\EMULATOR III\SP-1200\` | 334 `.ebl` + 1 `.exb` |
| `D:\desarrollos\ABDSynths\_RESOURCES\E-MU\EMULATOR III\PROcussion\` | 334 `.ebl` + 1 `.exb` |
| `D:\desarrollos\ABDSynths\_RESOURCES\samplers\E-MU (EXB)\Platinum 88 LE\` | 155 `.ebl` + 1 `.exb` |
| `D:\desarrollos\ABDSynths\_RESOURCES\samplers\E-MU LIBRARY\Vol. 17 - Heavy Guitars.iso` | 500,3 MB |
| `D:\desarrollos\ABDSynths\_RESOURCES\samplers\E-MU LIBRARY\Vol. 17 - Heavy Guitars.zip` | 364,2 MB |

Total detectado: **1411 ficheros `.ebl/.exb`** bajo `_RESOURCES\E-MU` y `_RESOURCES\samplers`.

## 2. Formato real detectado

Las firmas leídas son:

- `FORM....E5B0TOC2` en la cabecera.
- Bloques internos `E5P1` (preset) y `E5S1` (sample).

Esto era cierto para el inventario inicial de `.ebl/.exb`. **Corrección posterior**: el corpus añadido a `_RESOURCES\E-MU` incluye imágenes con magia `EMU3` (no ISO9660) que contienen bancos con identificador `EMULATOR THREE ` y `EMU SI-32 v3  `. Ver `05_nuevo_corpus_y_emax_se.md`.

- Para EIII clásico ya hay corpus real: no hace falta conversión previa, aunque sí un lector del filesystem EMU3.
- El target inicial sigue siendo **EOS E5B0** porque ya tiene parser y corte vertical completo; EIII ya tiene lector de zonas reales, nombres de muestra propagados y su propio corte vertical hasta audio como segundo perfil.

## 3. Soporte existente

- Parser: `ABDShared\Code\SamplerFormats\EmuDiskFormat.ts` detecta E4B/E5B, `E5P1` y EXB; EIII/ESI se delega en `ABDShared\Code\SamplerFormats\E3BankParser.ts` (tablas, mapa nota→zona, capas y PCM) y, para CD-ROM con >256 muestras, en `E3SampleNumberRepair.ts` (recuperación derivada del byte alto truncado).
- Tests relacionados:
  - `ABDShared\tests\e3BankParser.test.ts`
  - `ABDShared\tests\e3SampleNumberRepair.test.ts`
  - `ABDNeuModMakr\tests\emu_eos_bank_block.test.ts`
  - `ABDNeuModMakr\tests\emu_exb_samplepool.test.ts`
  - `ABDNeuModMakr\tests\phase32_formats_vintage_disks.test.ts`
- Motor más cercano: `ABDShared\Code\SynthEngines\Emax\EmaxSoundEngine.*` + `EmaxWaveSincReader.h`.
- Fidelidad EOS derivada: `ABDShared\Code\SynthEngines\Eos\EmuEosZoneRules.*` (capas/velocity), `EmuEosEnvelopeMap.*` (rates/niveles), `EmuEosCordRouter.*` (cords declarados) y `EmuEosRealtimeRouter.*` (siete destinos en tiempo real); los tests C++ son `ABDShared\Code\SynthEngines\Tests\EmuEosFidelityTests.cpp`, `EmuEosSoundEngineTests.cpp` y `EmuEosBankLoaderTests.cpp`.
- Cadena de presets: `parseE3PresetChain()` en `ABDShared\Code\SamplerFormats\E3BankParser.ts` (8 enlaces como tope, ciclos cortados, `unison` en el cierre) y `parseE3Bank()` fusiona copias de los enlazados con `Initial Controller` del primero y `linkOverrides[]`; los campos sin documentar quedan `undefined`. Copia vendor sincronizada por hash.
- Filtro reutilizable: `ABDShared\Code\DspCore\DspEmaxHChipFilter.h`.

### 3.1 Fuentes públicas sobre el H-chip (teoría, no tablas de EIII)

Encontradas en esta ronda; ninguna contiene la tabla de coeficientes programada por E-mu para EIII/EIIIX, así que el filtro sigue siendo `derived`/`measured=false`:

- **Patente US5170369A** (Rossum, E-mu; prioridad 1989, concedida 1992, `Expired - Lifetime` en 2009): filtro IIR dinámico, coeficientes de 16 bits, codificación logarítmica e interpolación, incrementos comprimidos de 8 bits y ganancia DC unitaria. Es la referencia primaria para escribir leyes propias. https://patents.google.com/patent/US5170369A/en
- **Dave Rossum, «The "ARMAdillo" Coefficient Encoding Scheme for Digital Audio Filters»**, IEEE ASSP WASPAA 1991: ecuaciones de `k1`/`k2`, más lineales en octavas/dB que los coeficientes directos; PDF público en `http://www.rossbencina.com/static/junk/00634131.pdf`. Copia local temporal en `%TEMP%\opencode`, nunca en el repo.
- **Ding & Rossum, «Filter Morphing of Parametric Equalizers and Shelving Filters for Audio Signal Processing»**, JAES 43, oct. 1995: extensión a morfing de ecualizadores; referencia bibliográfica, no tabla de valores.
- **Entrevista a Dave Rossum** (AMAZONA.de, 2015): EIIIXP y EIV usan H-chips con la misma matemática; cada filtro tiene **8 coeficientes de 16 bits** y la programación concreta puede diferir entre productos; el propio Rossum no tenía el código fuente. https://www.amazona.de/interview-dave-rossum-e-mu-english-version-part-four/
- **Hilo music-dsp «Emu IV filter design»** (2004): describe siete secciones de dos polos en serie y hasta seis presets interpolados; es testimonio secundario, útil como pista y no como autoridad. https://music-dsp.music.columbia.narkive.com/TCIU1fd1/emu-iv-filter-design
- **Service manual de EIII** (Internet Archive, 189 páginas) y edición recompuesta de Loon Garden con mapas de placa (voice board SK105): esquemas y rutas de señal, no coeficientes. https://archive.org/details/e-mu_Emulator_III_Service_Manual · https://www.loongarden.com/docs/emulator-iii/

Conclusión: para los coeficientes exactos sólo quedan el hardware con herramientas de servicio, una captura propia o un emulador con licencia usado como oráculo fuera del repo. `emu3bm` y las imágenes de OS siguen siendo oráculo local, no fuente copiable.

### 3.2 Mejora aplicada al H-chip compartido (Emax II + EOS)

`ABDShared\Code\DspCore\DspEmaxHChipFilter.h` ya no interpola los cinco coeficientes Q2.14 crudos con `>>6`. La ley propia del corte codifica, para cada una de las dos secciones, dos distancias positivas en Q8.8 (`log2` × 256):

- `radiusDist = 1 - a2 = 1 - R²` — distancia del polo al círculo unitario, proporcional a la altura de resonancia en dB.
- `angleDist = 1 + a1 + a2 = (1-R)² + 2R(1-cosθ)` — energía angular del polo, monótona con la frecuencia en octavas.

Cada muestra se interpola linealmente en ese espacio codificado (`current += (target-current)>>6`) y se decodifica con `exp2`. Así un barrido de corte recorre octavas uniformes y la resonancia se mueve en dB, sin el desnivel de sensibilidad que producía interpolar `a1/a2` directamente. El denominador `1+a1+a2` fija `b0=b1/2=b2=angleDist/4`, que da ganancia DC exactamente unitaria; se retiró el `makeup` previo que elevaba los graves al subir resonancia. Los 5 campos Q2.14 siguen siendo 4 coeficientes útiles por etapa (`b0=b2`, `b1=2b0`), 8 en total, alineados con los 8 coeficientes de 16 bits por filtro que Rossum describe en la entrevista. Formulación propia inspirada en US5170369A y el paper ARMAdillo; ninguna tabla, curva ni byte de hardware se copió. Sigue siendo `derived`, `measured=false`, tolerancia `sin medir`. `EmuEosFidelityTests.cpp` pasa de 35 a 47 checks e incluye DC unitario, finitud, convergencia y ausencia de saltos.

## 4. Checklist al abrir el dominio

1. Carbonizar cualquier banco nuevo en `C:\Users\ajaba\AppData\Local\Temp\opencode\eiii_oracle`; nunca en el repo.
2. Verificar firma `E5B0TOC2` / `E3B` antes de asumir familia.
3. Comprobar round-trip del loader con `e3BankParser.test.ts`, `e3SampleNumberRepair.test.ts`, `emu_eos_bank_block.test.ts`, `phase32_formats_vintage_disks.test.ts` y `emu_exb_samplepool.test.ts`. Para bancos EIII reales, carbonizar primero con `extract_first_bank.py` y validar con `check_real_bank.mjs` desde el oráculo; para EIIIX/ESI con >256 muestras, usar `scan_truncated_samples.py`, `probe_zone_repair.py` y `check_real_eiiix_repair.mts`; no copiar bytes al repo.
4. Compilar targets concretos con la caché cmake existente, por ejemplo:
   `cmake --build 'C:\Users\ajaba\AppData\Local\Temp\opencode\mcx0x_s3k_check' --config Release --target McxPhase10RackChassisTests`
5. Para DSP compartido, usar caché con `ABDSHARED_BUILD_DSPEFFECTS_TESTS=ON` (`ABDShared_DspEffects_Tests.exe`, referencia 1823 comprobaciones).
6. Web: `npx vitest run` en `ABDShared` y `ABDMCX0X`; `npx tsc --noEmit`.
7. Auditoría: `git diff --check` y búsqueda de `65536|0x28F|Q15|tap|Rosetta|oracle` en ficheros nuevos; solo notas descriptivas, nunca tablas ni coeficientes.

## 5. Fallos ajenos conocidos

Los dos fallos preexistentes ya no aparecen en la pasada completa de `npm run verify` del 2026-11-28: `emu_exb_samplepool.test.ts` y `phase6_units.test.ts` pasaron dentro de las 128/128 suites. El único corte observado fue el timeout de 900 s del propio comando durante `check:head` (exportación limpia, `npm ci` y `tsc` ya en marcha), no un fallo de test. No se han arreglado porque no forman parte de este dominio.
