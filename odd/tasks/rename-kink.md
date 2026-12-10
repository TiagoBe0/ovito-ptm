# Renombrado total OVITO → Kink

Pedido de Santi (2026-12-10), verbatim: "empecemos a transformar TODO el codigo y crear un entorno cmake nuevo" y, antes, "elimina la palabra ovito de todas partes".

## Dónde vive
- Rama `feature/kink-rename`, worktree `.worktrees/kink-rename` (base 54976d064 + el trabajo sin commitear de ese momento copiado dentro).
- Script reproducible: `research/rebrand/rename_to_kink.py ROOT [--apply]` (idempotente).
- Entorno CMake nuevo: `build/` dentro del worktree (Ninja, Release, `-j4`).

## Reglas del renombrado
- `OVITO` solo como palabra → `Kink`; `OVITO_*` → `KINK_*`; `Ovito` → `Kink`; `ovito` → `kink`.
- Rutas: `src/ovito` → `src/kink`, `OvitoObject.h` → `KinkObject.h`, iconos `ovito-dark/light` → `kink-dark/light`, `ovitos` → `kinks`.
- Alcance: `src/` (salvo librerías vendorizadas de `src/3rdparty`; sólo su pegamento CMake/NetCDF/PTM), `cmake/`, `doc/`, `.github`, `.gitlab-ci.yml`, README, CONTRIBUTING, compile_guide, `research/linux_build`.
- NO se tocan: `LICENSE*`, líneas `Copyright`, `OVITO GmbH`, atribución "Based on OVITO", URLs upstream (`ovito.org`, `gitlab.com/stuko/ovito`), `odd/`, `research/` (scripts de análisis que usan el paquete pip `ovito` real como referencia).

## Contratos que cambian (alto riesgo, item 3)
- Extensión de sesión `.ovito` → `.kink`; `defaults.ovito` → `defaults.kink`. Las sesiones viejas no se abren por extensión.
- Nombre de aplicación/organización de Qt → cambia la ruta de ajustes (`Ovito.conf` → `Kink.conf`).
- Variables CMake `OVITO_*` → `KINK_*`: los scripts/CI externos deben actualizarse.
- Binario `Ovito` → `Kink`, `ovitos` → `kinks`.

## Abierto
- Verificar compilación completa y ctest (VoronoiSelfTest, DislocationAnalysisSelfTest, …).
- Fusionar con `feature/ptm-dxa`: los cambios sin commitear de la rama base deben quedar commiteados allí y reaplicar el script tras el merge.
- Residuos de la palabra: sólo copyright/licencias/URLs upstream (obligatorios).
