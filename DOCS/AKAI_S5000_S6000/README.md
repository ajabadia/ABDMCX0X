# Akai S5000/S6000 OS 2.14 — análisis para port limpio

Directorio de documentación generada a partir del binario de OS 2.14 y de las
fuentes públicas consultadas. **No contiene código, tablas ni volcados copiados
del ROM**: solo datos estructurales, direcciones, nombres de parámetros y
conclusiones. El port debe reimplementar comportamiento, no copiar bytes.

## Estado

| Ítem | Estado |
| --- | --- |
| ROM localizada e inventariada | Hecho |
| Carga en Ghidra y mapa de memoria | Hecho |
| Cadenas de UI (filtros, envolventes, FX) | Hecho |
| Evidencia de carga de coeficientes a DSP | Hecho |
| Identificación de las LUTs de audio | **No concluyente** |
| Firmware del DSP de audio | **No identificado en este bin** |
| Port bit-exacto | **No viable con este único fichero** |
| Port limpio de la parte básica | **Viables**: ver §"Cómo usar esto" |
| Plan de implementación propuesto | **Escrito** en [`07_plan_sampler.md`](07_plan_sampler.md) |
| Política de equivalencia funcional | **Definida**: fórmula propia validada contra oráculo offline; LUT propia permitida si compensa |
| Efectos ROM vs rack | **Analizados**: variantes con nombre, DSP externo `EB20`; reutilizar perfiles antes que nuevos motores |
| Fuente S56K Editor | **Revisada**: útil para ingesta y validación; sin DSP, tablas ni código fuente |
| Contrato y curvas (Fase 0/0.5) | **Hechos**: 46 parámetros, Q14 centralizado, oráculo offline con 80 tests en verde |
| Núcleo DSP (Fase 1) | **Hecho**: `akai_s56_synth` con zonas, PCM+loop, 3 envolventes, 2 LFO y filtro TPT de `ABDShared`; 44 tests en verde |
| Registro en el host (Fase 2) | **Aplicado**: slot 13, 64 instancias y `WavePool` compartido; build headless bloqueado por `TrDrums` ajeno |
| Efectos por perfiles (Fase 3) | **Hechos**: 11 reverbs + 17 mod + 3 retardos en `AkaiS56FxProfile.h`, setters en `McxOutputAndFx`, sin tipos nuevos; 18 tests en verde |
| Recursos públicos | **Inventariados**: licencias y uso permitido en [`11_recursos_github.md`](11_recursos_github.md) |
| Variante S900/S950 (Fase 0–4) | **Hecha**: `akai_s950_synth` con 64 keygroups, 8 voces, curvas sin medir, convertidor de disco y loader de `.abdbank`; ver [`13_variante_s950.md`](13_variante_s950.md) |

## Índice

1. [`01_inventario_rom.md`](01_inventario_rom.md) — fichero, hash, paquete, notas de versión, entropía.
2. [`02_mapa_memoria.md`](02_mapa_memoria.md) — cargas en Ghidra, distribución de código/datos, vector de reset.
3. [`03_evidencia_dsp_y_coeficientes.md`](03_evidencia_dsp_y_coeficientes.md) — puertos `0x120`/`0x122`, escala Q14, qué hace el x86.
4. [`04_filtros_envolventes_efectos.md`](04_filtros_envolventes_efectos.md) — parámetros y tareas del OS que existen en la imagen.
5. [`05_tablas_luts.md`](05_tablas_luts.md) — regiones candidatas a tablas y por qué no se pueden afirmar como LUTs de filtro.
6. [`06_limitaciones_y_port.md`](06_limitaciones_y_port.md) — límites del análisis, decisión de parar y guía para el port.
7. [`07_plan_sampler.md`](07_plan_sampler.md) — plan por fases, motor `akai_s56_synth` en el slot 13, equivalencia funcional, FX, ingesta y criterios de aceptación.
8. [`08_fx_rom_vs_rack.md`](08_fx_rom_vs_rack.md) — evidencia de FX en la ROM, catálogo de variantes y decisión de reutilizar perfiles del rack.
9. [`09_fuente_editor_s56k.md`](09_fuente_editor_s56k.md) — revisión del ZIP de S56K Editor: qué especifica, qué no aporta y dónde encaja.
10. [`10_curvas_y_q14.md`](10_curvas_y_q14.md) — contrato de parámetros, escala Q14, tablas de conversión y equivalencia de la Fase 0.5.
11. [`11_recursos_github.md`](11_recursos_github.md) — ZIP públicos consultados, licencias y frontera entre especificación y código.
12. [`12_familias_akai_adicionales.md`](12_familias_akai_adicionales.md) — revisión de las demás familias Akai (S3000XL, S900/S950, MPC/Z) y recomendación de variantes.
13. [`13_variante_s950.md`](13_variante_s950.md) — variante S900/S950 cerrada: curvas sin medir, motor, cargadores, integración en el host y límites.

## Cómo usar esto

- **Sí usar**: nombres y semántica de parámetros (`Cutoff Freq`, `Resonance`,
  `FILTER TYPE`, `AMP/FILT/AUX ENVELOPE`, `Reverb`, `Delay`, `Chorus`,
  `Time Stretch`), escala interna observada (Q14 con `0x4000 = 1.0`) y la
  separación arquitectónica CPU de control ↔ DSP de audio. Para ingesta y
  validación, también los límites AKP/WAV descritos en
  [`09_fuente_editor_s56k.md`](09_fuente_editor_s56k.md). Para conversiones y
  calibración, la fuente autoritativa es
  [`10_curvas_y_q14.md`](10_curvas_y_q14.md) y el código en
  `ABDShared/Code/SynthEngines/AkaiS56/`.
- **No usar**: valores de tablas, desensamblado literal ni código del OS como
  base de la implementación. Las curvas deben derivarse por separado con
  resultados propios y verificables.
- **Para el port**: el motor `akai_s56_synth` ya está implementado en
  `ABDShared/Code/SynthEngines/AkaiS56/`; quedan los FX por perfiles del rack,
  la ingesta de muestras y la verificación auditiva. El manual y la documentación
  SysEx pública son especificación de comportamiento, no fuente de código.
- **Origen de recursos**: procedencia, licencias y límites de uso de los ZIP
  consultados están en [`11_recursos_github.md`](11_recursos_github.md). Ninguno
  se ha copiado al repo.

## Herramientas y trazabilidad

- El MCP de REA no estaba conectado en la sesión; se usó su motor subyacente
  (Ghidra 12.1.4 headless) con el proyecto en
  `C:\Users\ajaba\AppData\Local\Temp\opencode\ghidra_proj`, fuera del repo.
- REA `doctor` registró el cliente `opencode` como alineado, pero sin herramientas
  vivas; el proveedor Ghidra de REA en Windows rechaza binarios raw x86, de ahí
  la vía directa. No se modificó ninguna configuración MCP.
- Los scripts de análisis temporal están en
  `C:\Users\ajaba\AppData\Local\Temp\opencode\ghidra_scripts`.
