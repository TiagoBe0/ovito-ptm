# Rebrand para abrir el repositorio

Rama: `feature/rebrand` (desde `feature/ptm-dxa` @ ef6b9f66f).

## Pedido (verbatim)

> podemos empezar una rama nueva que tenga el obnjetivo de modificar todo ratro de que esta herramienta fue ovito para poder abrir el repositorio?

Alcance acordado (2026-12-05): **rebrand que respeta la licencia**, no borrado de
atribución. GPL v3 / MIT exigen conservar los avisos de copyright.

## Invariantes (no se tocan)

- Cabeceras `Copyright ... OVITO GmbH` y de terceros en todos los archivos.
- `LICENSE.txt`, `LICENSE.GPL.txt`, `LICENSE.MIT.txt`, `src/3rdparty/**` y sus licencias.
- Historial de git (sin reescritura).
- Lectura de archivos de sesión `.ovito` existentes (compatibilidad de formato).

## Decisiones abiertas

- [x] Nombre: **Kink** (Santi, 2026-12-05). Ejecutable previsto `kink` (unidad 4).
- [x] Identificadores internos (`ovito::`, `src/ovito/`, `OVITO_*` de CMake, variables
      de entorno `OVITO_*`): **se dejan** (decisión de Santi, 2026-12-05).
- [ ] Extensión de archivo de sesión: mantener `.ovito` como lectura, ¿nueva extensión para escritura?

## Inventario de puntos de marca (2026-12-05)

| Punto | Dónde |
|---|---|
| Nombre de aplicación | `cmake/Version.cmake:72` (`OVITO_APPLICATION_NAME`, ya admite `_OVERRIDE`) |
| Nombre/organización Qt, dominio, descripción CLI | `src/ovito/core/app/StandaloneApplication.cpp:42-48` |
| Prefijo de log `"OVITO:"`, `ovito.log` | `src/ovito/core/app/Application.cpp:133,442` |
| Diálogo *About* | `src/ovito/gui/base/actions/ActionManager.cpp` |
| Iconos | `src/main/resources/ovito.icns`, `ovito.ico`, `src/ovito/gui/desktop/resources/mainwin/` |
| URLs `ovito.org` | 19 archivos `.cpp/.h` en `src/` |
| Empaquetado / CI | `.github/workflows/linux.yml`, `windows.yml`, `research/linux_build/` |
| Docs de texto | ~84 `.md/.txt/.html` fuera de `doc/`, `build-release/`, `3rdparty` |
| Manual de usuario | `doc/` (GFDL 1.2, 67 MB) — decidir: mantener con atribución o reemplazar |

## Higiene previa a publicar

- `rea-main/`, `MultiSOM-main/`, `releases/`, manual HTML de Pro: **ignorados y nunca
  commiteados** (verificado con `git log --all`). No requieren reescritura.
- 22 commits agregan `*.dump/*.lammpstrj/*.data`: revisar tamaño y si se pueden publicar.
- Revisar redacción de docs/memorias que hablan de "clonar"/"réplica" de OVITO Pro.

## Unidades de trabajo

1. Nombre de app + Qt org/dominio + descripción CLI + *About* + atribución visible.
2. Iconos y recursos gráficos.
3. URLs y textos de UI con "OVITO".
4. Empaquetado (AppImage, zip Windows) y CI.
5. README / docs propias con nota "Basado en OVITO Basic (© OVITO GmbH), GPL v3/MIT".
6. Higiene de datos y docs antes de publicar.

## Estado

- 2026-12-05: rama creada, inventario hecho.
- 2026-12-05: unidad 1 hecha. `OVITO_APPLICATION_NAME`=Kink; Qt app/org = Kink, sin dominio
  (los ajustes pasan de `~/.config/Ovito/Ovito.conf` a `~/.config/Kink/Kink.conf`); descripción CLI;
  título de ventana sin "(Open Visualization Tool)"; About con copyright de Kink + "Based on OVITO
  Basic © OVITO GmbH" + "not affiliated", sin link a ovito.org. Los `.ovito` se siguen leyendo
  (LoadStream no valida el nombre). Build -j4 OK, ctest 28/28, `--version` → "Kink 3.14.1".
  El ejecutable sigue siendo `ovito`: renombrarlo toca ~30 scripts/docs/CI → unidad 4.
- 2026-12-05: verificador sobre la unidad 1. Bloqueante arreglado: `DelaunayVacancyUserDefaultsSelfTest`
  plantaba `Ovito/Ovito.conf` y pasaba sin ejercitar nada; ahora usa
  `${OVITO_APPLICATION_NAME}/${OVITO_APPLICATION_NAME}.conf` (ctest 28/28). Año del copyright de
  OVITO GmbH fijado en 2025. Residuos para la unidad 3: `AgentBridgeServer.cpp:485` y
  `AMBERNetCDFExporter.cpp:143` escriben "OVITO"; `Info.plist` `org.ovito`; `ovito.desktop` `Name=OVITO`.
- 2026-12-05: alguien cambió a `feature/ptm-dxa` y commiteó 10 commits ahí. Los cambios del rebrand
  siguen sin commitear en el worktree; falta moverlos a `feature/rebrand`.

## Unidad UI: visor Kink

Pedido (verbatim, 2026-12-05):

> quiero cambiar el viwewr entero de ovito para darle nuestro estilo. Quiero que la pantalla sea 90% visualizador y que los modifiers y tablas se desplieguen pero que esten minimzados todo el tiempo y si el usuario los quiere usar que los abra.

Decisiones de Santi: cajón superpuesto sobre el visor (no lo achica); estilo claro minimalista;
barra de animación fina fija con controles de cámara flotantes en una esquina del visor.

Diseño:
- Riel vertical izquierdo (ex toolbar principal): archivo, undo/redo, modos, y botones que
  abren/cierran los cajones Pipeline, Render, Overlays, Utilities, Tablas; render y búsqueda abajo.
- `OverlayDrawer` (mainwin/): panel hijo del área del visor, fuera del layout, borde Left o Bottom,
  ancho/alto redimensionable con un grip y persistido en QSettings; Esc lo cierra.
  Desviación: **no** se cierra al clickear afuera, porque los modos de pick de los modificadores
  necesitan clickear el visor con el editor abierto.
- Cajón izquierdo = selector de pipelines + `CommandPanel` sin tab bar; cajón inferior = `DataInspectorPanel`.
  `DataInspectorPanel::open/collapse` emiten señales si el padre no es un QSplitter; el estado activo
  de los applets también depende de la visibilidad (no se actualizan tablas ocultas).
- `setCurrentCommandPanelPage` abre el cajón (sus llamadores son acciones del usuario).
- Barra inferior de una fila: animación + slider + tiempo + auto-key + ajustes + estado/tareas.
  Se quita la track bar de keys (la fila de marcas de keyframes bajo el slider).
- Controles de cámara: toolbar flotante arriba a la derecha del área del visor.
- Tema: claro forzado (sin modo oscuro automático), paleta propia + hoja de estilo `kink.qss`.

### Franja de métricas (2026-12-05)

- `ViewerSidePanel` (gui/desktop/mainwin): clase base para paneles siempre visibles a la derecha del visor;
  el MainWindow instancia todas las subclases registradas y les pasa la salida del pipeline seleccionado
  (vía `DataInspectorPanel::pipelineOutputUpdated`, que se emite aun con el cajón de tablas cerrado).
- `MetricsSidePanel` (stdobj/gui/metrics): conteos de elementos, celda, distribución de propiedades tipadas
  e histograma en vivo de la propiedad elegida (recordada en QSettings), sin agregar modificadores.
- El pedido textual de esta franja no quedó registrado antes del reinicio.
- Test: `GuiEditors*SelfTest` exige que la franja esté visible sin abrir nada, muestre el número de partículas
  de la salida y tenga el histograma lleno. RED sin los objectName de los labels; mutación (sin `updateDisplay`)
  → "No pipeline output." y falla. ctest 28/28.
- 2026-12-05: Santi declaró `feature/rebrand` la rama principal: debe andar en Linux y Windows.
