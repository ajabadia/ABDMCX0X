# Fuentes y oráculo local

## Fuentes web consultadas

| Fuente | URL | Qué aporta | Uso |
|---|---|---|---|
| Emulator III Reference Manual (1988) | https://synthmania.com/wp-content/uploads/2020/06/EmulatorIII_User_Guide.pdf | Arquitectura EIII, Preset Definition, zonas, crossfade, realtime controls, velocity curves, Digital Processing | Oráculo de nombres y rangos |
| EIIIXP Operations Manual | http://jbemond.free.fr/Emu/Emulator_IIIXP/E-MU_Emulator-IIIXP_Operations_Manual.pdf | Confirmación de AHDSR×3, LFO, VCF/VCA, setup de zona, disable loop/side, chorus | Oráculo de la variante digital EIIIX |
| EOS 4.0 Software Manual | https://www.deepsonic.ch/deep/docs_manuals/e-mu_eos_4.0_manual.pdf | Voice, 3 envolventes rate/level de 6 etapas, 2 LFO, 24 cords, mod processors, amp/filter parameters | Oráculo principal para E5B0 |
| Emulator X3 Reference Manual | https://www.deepsonic.ch/deep/docs_manuals/e-mu_emulator_x3_manual.pdf | Descendiente software: 3 generadores de 64 etapas, 36 cords, 55 filtros | Solo referencia conceptual; no fija coeficientes de hardware |
| `dagargo/emu3bm` | https://github.com/dagargo/emu3bm | Estructura de preset/zona y mapeo SFZ→EIII | GPL: leído como oráculo, **sin copiar código ni tablas** |
| ChickenSys Emu Format Info | http://www.chickensys.com/translator/documentation/formatinfo/emu.html | Visión histórica EII/Emax/EIII/ESi/E4/EXB y particularidades de `.exb`/`.ebl` | Contexto de formato y convertibilidad |
| ConvertWithMoss docs (locales) | `D:\desarrollos\ABDSynths\_RESOURCES\convertidores\ConvertWithMoss-main\documentation\design\EIII_FORMAT.md`, `EIII_SAMPLE_INDEX_INVESTIGATION.md`, `EMULATORX_FORMAT.md` | Detalle de bancos E3B/E3X/ESI y EXB | Solo lectura local |
| mdfs.net `e3tech.htm` | https://mdfs.net/Docs/Comp/32016/e3tech.htm | Descripción técnica 32016 / F chip | Apareció en búsqueda pero la URL devolvió 404; **no usado como evidencia** |

## Material bajado

Todo está fuera del repo, en:

`C:\Users\ajaba\AppData\Local\Temp\opencode\eiii_oracle`

Contenido:

- `EmulatorIII_User_Guide.pdf` + `EmulatorIII_User_Guide.txt` (296 páginas)
- `EIIIXP_Operations.pdf` + `EIIIXP_Operations.txt` (269 páginas)
- `EOS_4.0_manual.pdf` + `EOS_4.0_manual.txt` (422 páginas)
- `Emulator_X3_Reference.pdf` + `Emulator_X3_Reference.txt` (352 páginas)
- `emu3bm_src\emu3bm.h`, `emu3bm.c`, `sample.h`, `sfz.y`, `utils.h`

El texto se extrajo con PyMuPDF (`fitz`) dentro del oráculo. Los PDFs y el texto extraído **no se versionan**.

## Notas de licencia

- Los manuales son documentación de E-mu / terceros: se citan, no se redistribuyen en el repo.
- `emu3bm` es GPL-3.0-or-later. Se consultaron nombres de parámetros y estructura para entender el formato; no se incorpora código, tabla ni valor de conversión al proyecto.
- ConvertWithMoss documentation es referencia de formato; tampoco se copia.

## Cómo usar este oráculo

- Para dudas de semántica de un parámetro, buscar el nombre en los `.txt` del oráculo y anotar aquí solo el **nombre, rango y comportamiento**, no la curva.
- Para dudas de formato de banco, usar los `.h/.c` de `emu3bm_src` como índice de campos; la implementación propia debe derivarse del parser existente `ABDShared\Code\SamplerFormats\EmuDiskFormat.ts`.
- Si se necesita una ley byte→Hz o byte→tiempo, debe quedar como `sin medir` y resolverse con fórmula propia; las tablas de los manuales/código ajeno no se trasladan.
