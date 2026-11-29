# EMU SAMPLERS — documentación de referencia

Fecha: 2026-11-28. Estado: **corte vertical EOS completo + corte vertical EIII cerrado + fidelidad semántica derivada**. Hay un motor `eos_synth`, spec, tests y cableado al host (`McxEngineRegistry`, CMake y WebUI); el bloque E5P1 viaja desde el parser hasta las zonas del motor y suena en una parte. El motor ya resuelve dos capas por nota con conmutación o crossfade por velocity, aplica profundidades de velocidad, envolvente auxiliar, cords en 24 slots con la matriz de fuentes/destinos publicada en el manual EOS 4.0 (ids propios del corte, `measured=false`) y siete destinos en tiempo real, siempre como ley propia `derived`/`measured=false`. `E3BankParser.ts` lee presets, zonas y muestras EIII reales, propaga sus nombres y alimenta el mismo bloque EOS con procedencia `e3b`: un `.abdbank` generado desde una imagen real cargó en el host y renderizó audio (`rms=0.189`), con T15 en verde. En EIIIX/ESI se recuperan por zona los bits altos truncados del número de muestra cuando hay evidencia de nombre y nota. Los coeficientes del DSP siguen siendo derivados y sin medir; el H-chip compartido interpola ahora radio y ángulo del polo en dominio logarítmico propio con ganancia DC unitaria, sin tablas de hardware.

Esta carpeta reúne la documentación pública encontrada para acometer más adelante la familia E-mu Emulator III / EIIIX / ESi / EOS (E4/E5) y sus bancos EXB.

## Índice

| Fichero | Contenido |
|---|---|
| `01_fuentes_y_oraculo.md` | Fuentes web, PDFs descargados, texto extraído y reglas de oráculo |
| `02_parametros_eiii_eos.md` | Inventario de parámetros de EIII/EIIIX y EOS/E4/E5 |
| `03_decision_motor_y_plan.md` | Decisión arquitectónica y plan de implementación propuesto |
| `04_corpus_local_y_validacion.md` | Bancos locales, formatos detectados y checklist de validación |
| `05_nuevo_corpus_y_emax_se.md` | Manual Emax SE, firmware añadido y corrección: ya hay bancos EIII clásicos (`EMU3`) |

## Conclusión rápida

- Los bancos `.ebl/.exb` que tenemos en local son **EOS E5B0** (familia E4/E5). Además, el corpus añadido después contiene imágenes `EMU3` con bancos **EIII clásico / ESI**; ver `05_nuevo_corpus_y_emax_se.md`.
- `EmaxSoundEngine` es el vecino más cercano y **ya tiene primary/secondary**; el motor EOS añade crossfade/switch, flags de zona propios, aux envelope enrutable y cords interpretados (fuentes/destinos declarados). La cadena de preset linking es observable y acotada, detecta el unísono recursivo y fusiona overrides por link sin alterar los presets originales, imponiendo el `Initial Controller` del primero; la matriz del corte tiene 24 slots con nombres documentados. Los ids de esa matriz y los coeficientes del hardware real siguen sin medir.
- Recomendación: **motor nuevo inspirado**, compuesto sobre `RomplerVoicePool` / `RomplerWavePool`, reutilizando `DspEmaxHChipFilter` como punto de partida `derived` / `measured=false`.
- Target inicial: EOS (`E5B0`), porque es lo que hay en local; EIII clásico conserva su semántica de preset/zona y queda como segundo perfil del mismo motor.
- Cortes verticales implementados: `EmuEosSoundEngine`, `emu_eos_parameter_spec.json`, `ABDShared_EosEngine_Tests`, `EmuEosBankLoader` y `E3BankParser.ts`; el host cubre E5P1 (T14) y EIII/e3b (T15). Ver `03_decision_motor_y_plan.md`, secciones 7, 7.3 (reparación de números truncados en CD-ROM EIIIX/ESI), 7.4 (fidelidad de zonas, envolventes y cords) y 7.5 (destinos en tiempo real y matriz de 24 cords).

## Reglas clean-room

1. Los manuales, PDFs y repositorios de terceros se usan **solo como oráculo externo**. Nunca se copian bytes, tablas, curvas, coeficientes, presets ni desensamblado al repo.
2. El material bajado vive en `C:\Users\ajaba\AppData\Local\Temp\opencode\eiii_oracle`, nunca dentro de `ABDMCX0X`.
3. Si no hay medición propia: `std::nullopt` o declaración explícita `sin medir`; jamás `0` como sustituto.
4. Primero fórmula propia; después, si hace falta, correlación documentada con `measured=false`.
5. Cero heap / locks / E/S en `renderBlock`.
6. No ejecutar `build.bat full`; no `git add`, `commit` ni `push`.
