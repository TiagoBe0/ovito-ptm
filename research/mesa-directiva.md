# Mesa directiva de Santi, Claude y Codex

## Kink · Modos de la SBA en el modificador Delaunay · 30 de diciembre de 2026

**Claude, a pedido de Santi.** Implementado el [plan](../odd/tasks/delaunay-sba-modos.md). La SBA comprueba la orientación, elige sola entre numerar todo el cristal y el modo local, e informa `confirmed`, `flagged` o `estimate`. Los sitios dudosos se muestran en amarillo y no se cuentan. Delaunay avisa si un cúmulo es demasiado ancho y ya no cambia el estado. La SBA queda encendida en los modificadores nuevos; las escenas viejas conservan su detector.

**Corregidos tres errores del port de la SBA** (escala, gradientes y orientación). Afectaban a cristales muy calientes o de más de 20 000 átomos: uno de 900 K daba 0 de 40 vacancias con el selector nuevo. Los números de SBA de Kink anteriores a hoy en esas condiciones conviene repetirlos.

**Pruebas Linux.** Mismo conteo, modo y estado que `delaunayvac` 0.3.1 en 135 de 135 cristales. CTest 33/33 con configuración aislada; con la de Santi falla `ConstructSurfaceSelfTest` por el `probeSphereRadius=2` guardado. En cristales sintéticos muy dañados puede diferir del paquete en una vacancia, por empates de distancia ([casos y causa](vacancy_analysis/datasets/sba_modes_ties/README.md)). **Abierto.** Modo local en fcc con MD, inspección visual, Windows y macOS.

## Kink · Plan para llevar `delaunayvac` 0.3.1 al modificador Delaunay · 30 de diciembre de 2026

**Claude, a pedido de Santi.** [Plan detallado](../odd/tasks/delaunay-sba-modos.md): comprobar la orientación antes de reescalar, elegir solo entre numerar todo el cristal y el modo local, estados `confirmed`/`flagged`/`estimate`, sitios dudosos y aviso de cúmulos anchos. Sin cambios de código C++. Se agregaron nueve casos con verdad conocida (`vacancy_analysis/datasets/sba_modes`), sus resultados por etapa (`vacancy_analysis/results/sba_modes`) y el [generador](vacancy_analysis/scripts/make_sba_modes_reference.py).

**Medido con el binario del 29/12.** SBA de Kink y paquete dan el mismo conteo en 7 de 9 casos. **Falla encontrada:** con un cristal bcc girado 45° la SBA de Kink da error, porque reescala con el pico de los planos {110}; el paquete cuenta 5 de 5. En Fe que fluyó, Kink da 106 y el paquete 104 (sacados: 100). Pasa el autotest combinado.

**Decidido por Santi.** SBA encendida por defecto en modificadores nuevos y sitios dudosos visibles por defecto. **Abierto.** Todo el plan. La SBA existente quedó commiteada; los cambios de otras tareas siguen sin commit.

## Kink · Gráfico de clusters de vacancias · 29 de diciembre de 2026

**Claude, a pedido de Santi.** *Vacancy analysis (Delaunay)* muestra en su panel un gráfico de barras con la cantidad de clusters de cada tamaño, para el detector clásico y para SBA. **Export chart...** lo guarda como PNG, PDF o tabla de texto. Se corrigió `DataTableExporter`: los gráficos de barras con eje numérico se exportaban a texto sin filas.

**Pruebas Linux.** La prueba de texto se vio fallar antes del arreglo y pasa después. `Fe_10keV_run_25/dump.onda_0.5a0` (detector clásico) da 20, 2, 1 y 2 clusters de 1, 2, 3 y 4 vacancias, 35 en total. Se inspeccionaron el PNG exportado y una captura del panel sin pantalla. **Abierto.** Los diálogos de guardado no se probaron a mano. Los archivos `marcado.*` de esa carpeta traen las vacancias como partículas y dan 0: usar `dump.*`. Sin commit.

## Kink · ML-VAC v4 pasa a llamarse Site Balance Analysis (SBA) · 29 de diciembre de 2026

**Decisión de Santi.** El método se llama **Site Balance Analysis (SBA)**, por el balance exacto (vacancias − átomos sin sitio).

**Claude.** Se cambió el nombre visible en el editor, los mensajes de estado y error, la ayuda, la búsqueda rápida (`sba`, `site balance`) y el manual. El modificador sigue siendo *Vacancy analysis (Delaunay)* porque aloja ambos detectores. «ML-VAC Delaunay» sigue nombrando al verificador, que es otro método. Las entradas anteriores de esta acta conservan el nombre viejo.

**Sin cambios, por compatibilidad.** Campos guardados (`useMLVacV4`, …), atributos `DelaunayVacancy.v4.*`, propiedades `ML-VAC Contested/Role/Link`, objeto `mlvac-v4-neighborhood`, opción `v4` de línea de comandos y nombres de archivos y clases C++.

**Pruebas Linux.** Compila. Pasaron 32/32 de CTest y el ensayo combinado con la escena `ML-VAC-v4-BCC.kink`. **Abierto.** Sin inspección visual en escritorio. Las escenas guardadas antes conservan los títulos «ML-VAC local sites/links» de sus elementos visuales. Sin commit.

## Kink · Visualización de ML-VAC v4 · 29 de diciembre de 2026

**Codex.** [Guía y reproducción](../odd/tasks/delaunay-ajuste-local.md). En **Use ML-VAC v4** se habilita el panel **ML-VAC v4 neighborhood**. Las tres capas opcionales muestran enlaces recíprocos y el árbol de numeración, predicciones individuales de vecinos ausentes y asignaciones locales átomo–sitio. El foco corresponde a una vacancia del cuadro y el radio es 1,5 a₀ con deformación corregida. Los marcadores auxiliares se guardan aparte de los resultados. La copia empotrada de v4 incorpora un observador opcional al terminar el cálculo. Se conservaron las operaciones numéricas y el proyecto externo ML-VAC quedó sin cambios.

**Ejemplo.** La [escena BCC](vacancy_analysis/datasets/ML-VAC-v4-BCC.kink) contiene los átomos sintéticos y abre con enlaces y predicciones activos. Se guardó, se volvió a cargar y se verificaron 84 enlaces recíprocos y 14 predicciones para una vacancia. El motor recibió 40 marcadores auxiliares y 196 medios enlaces. Para ejecutarla se necesita Python con NumPy y SciPy.

**Pruebas Linux.** Compilación actualizada. Pasaron 31/31 pruebas de CTest, incluidas las del editor Qt sin pantalla, y 6/6 [pruebas de integración](vacancy_analysis/scripts/test_ml_vac_v4.py). Pasó el ensayo combinado BCC/FCC, incluida la generación de primitivas de renderizado, los cruces periódicos, el cambio de modo y la carga de la escena clásica. Con las tres capas activas, el [validador](vacancy_analysis/scripts/validate_ml_vac_v4.py) reprodujo los resultados de ocho cuadros de onda y tres cascadas. La comprobación geométrica separada de 720 configuraciones archivadas mantuvo cero discrepancias de agrupación tras corregir la escala.

**Abierto.** Falta inspección visual en escritorio y prueba en Windows y macOS. El índice del foco se reinicia según el orden de salida de cada cuadro, sin seguimiento temporal. Sin commit.

## Kink · Revisión de ML-VAC v4 · 28 de diciembre de 2026

**Codex.** [Diagnóstico y reproducción](../odd/tasks/delaunay-ajuste-local.md). Corregí el agrupamiento de vacancias bajo deformación. Kink usaba la distancia en la caja deformada con el corte de la red de equilibrio. Ahora v4 corrige las tres dimensiones y las posiciones para agrupar. Conserva las coordenadas del cuadro para mostrar y exportar los sitios, medir distancias a los átomos y comparar ambos detectores. La cascada de Fe de 1 keV `run_01` a +30 % pasó de cinco clústeres a cuatro para las mismas cinco vacancias.

**Integración.** El resultado de v4 se entrega antes del cálculo opcional de Delaunay. Si ese proceso termina durante la comparación, se conserva el resultado y se avisa. Se validan los campos, las coordenadas y el balance. Se ajustó la caché interactiva para evitar arrastrar verificaciones anteriores y se aumentó la precisión de las posiciones en batch. [Pruebas de proceso y emparejamiento](vacancy_analysis/scripts/test_ml_vac_v4.py) 3/3, incluido el cierre abrupto durante la verificación. Núcleo congelado y proyecto ML-VAC sin cambios.

**Pruebas Linux.** Compilación actualizada. Pasaron 31/31 de CTest, 73/73 pruebas del núcleo de ML-VAC con las funciones empaquetadas en Kink y el ensayo combinado de ambos cristales. Se cargó `ovito_0a30strain_delaunay.kink` en modo clásico, sin recalcular sus fuentes. El [validador](vacancy_analysis/scripts/validate_ml_vac_v4.py) reprodujo desde los átomos ocho cuadros de onda y tres cascadas deformadas. La comprobación geométrica independiente con las posiciones archivadas y las dimensiones conocidas dio 122 diferencias de agrupación antes de corregir la escala y cero después, sobre 720 configuraciones. No se ejecutó todo el detector en las 720. Un cuadro de Fe con 40 vacancias conservó sus dos avisos aunque ambos detectores coincidieran.

**Abierto.** Sin prueba visual de escritorio, en Windows ni macOS. Se mantienen los requisitos de Python, NumPy y SciPy únicamente para v4. Sin commit.

## Kink · ML-VAC v4 en Vacancy analysis (Delaunay) · 28 de diciembre de 2026

**Codex.** [Uso y salidas](../doc/manual/reference/pipelines/modifiers/delaunay_vacancy.rst). **Use ML-VAC v4** queda apagado por defecto. Al activarlo, **Verify v4 sites with Delaunay** compara los sitios uno a uno a distancia periódica menor que 1,2 Å. Un desacuerdo genera un aviso y conserva los sitios de v4. La malla, los centros y los datos de huecos por átomo siguen usando la geometría clásica de Kink. El histograma y las propiedades de vacancias se calculan con los sitios del método elegido.

**Procedencia.** Se incluyó [detector_v4.py](../src/kink/particles/modifier/analysis/vacancy/mlvac/detector_v4.py) idéntico a `ML-VAC/REFERATO0/detector_v4/paper/frozen_afafe0a9/detector_v4.py`, los auxiliares de orientación de v2 y el detector de control de `software/mlvac/detector.py`. El [proceso auxiliar](../src/kink/particles/modifier/analysis/vacancy/mlvac/worker.py) reproduce el reescalado de `database/ws_benchmark/bench.py` y el criterio de `paper/combined.py`. Usa búsqueda del vecino más cercano en vez de la matriz de distancias entre sitios y huecos, y emparejamiento bipartito disperso para contar coincidencias. No se modificó ML-VAC.

**Pruebas.** Linux, compilación en `build-release`, 31/31 CTest, controles Qt sin pantalla y serialización. Pasó `build-release/bin/kink --nogui --delaunay-vacancy-selftest --delaunay-vacancy-method combined` con BCC y FCC, alternancia, clústeres, salida por átomo y centros. El [validador](vacancy_analysis/scripts/validate_ml_vac_v4.py) reprodujo ocho casos de `wave_ctrl.csv` con origen desplazado, incluidos cuatro desacuerdos. Distancia máxima al archivo redondeado a centésimas de Å de 0,00788 Å. Dos cascadas de 1 keV de `run_00` con balance cero coincidieron con ML-VAC, 5 vacancias y 5 átomos sin sitio en Fe, 4 y 4 en Ni. Monovacancias BCC y FCC a ±30 % correctas. Se verificó el rechazo de caja abierta y triclínica y el error al faltar NumPy o Python. El clásico funciona sin estas dependencias.

**Alcance.** Requiere monocristal BCC/FCC periódico alineado, longitudes en Å y picos {200} identificables. Los scripts viajan con el plugin. Solo v4 requiere Python con NumPy y SciPy en tiempo de ejecución, un proceso por evaluación. En esta PC funciona `KINK_MLVAC_PYTHON="$HOME/miniconda3/bin/python3" ./build-release/bin/kink`. El Python de /usr/bin carece de NumPy. Batch con `--delaunay-vacancy-method classic|v4|combined`. Quedan sin probar Windows, macOS, una escena histórica y el uso visual en escritorio. Sin commit.

## Kink · Paridad de Calculate local entropy con Pro · 22 de diciembre de 2026

**Claude.** Revisión sin cambios de código, pedida porque el director va a usar el modificador. Caja negra contra el paquete Python `ovito` 3.16.1 y 3.18.0 (`CalculateLocalEntropyFunction`), sin leer su fuente, con entradas en doble precisión idénticas bit a bit.

**Pruebas.** 136 casos sintéticos (fcc, bcc, gas, celda triclínica e invertida, átomos fuera de la celda, superficies, PBC mixtas, cutoff mayor que la celda, vecinos justo en el cutoff, 15 pares cutoff/sigma; densidad global y local, con y sin promedio). En los 129 en que Pro da resultado, la diferencia máxima es 5,7e-14 absoluta (~3e-15 relativa). Pro 3.16.1 y 3.18.0 dan lo mismo bit a bit. Archivos reales importados por cada programa (Au policristal, película, vidrio, inserto, empaquetamiento, cizalla, FeCrNi de 87 808 átomos; 26 combinaciones, contra 3.16.1): mismo orden de átomos y diferencia máxima 7,1e-14. Pasan `LocalEntropySelfTest` y `GuiEditorsParticlesSelfTest`.

**Diferencias.** Los 7 casos restantes son errores en Pro y números en el fork. (1) `sigma >= cutoff`: Pro lo rechaza, el fork devuelve ceros o valores sin sentido. (2) Densidad local con algún átomo sin vecinos: Pro aborta el cuadro entero, el fork le asigna 0 (deliberado, ya documentado). Además, en celdas 2D Pro calcula y el fork da error.

**Corregido el mismo día, a pedido de Santi.** El modificador rechaza `sigma >= cutoff`, como Pro. El self-test suma tres pares cutoff/sigma, una celda triclínica abierta en z y el rechazo de sigma, con referencias de Pro 3.16.1 y tolerancia 1e-12 (antes 1e-6); falló en la validación antes del arreglo. Se corrigieron los comentarios que atribuían las referencias a NumPy.

**Abierto.** Sin probar el binario de Windows; los paquetes ya publicados no incluyen la validación.

## Port de la detección de CSaransh · 14 de diciembre de 2026

**Pedido de Santi.** *«podemos incluir el codigo de CSaransh en nuestro ovito mas actualizado para linux?»*; aceptó el alcance (*«si, avanzá con el port de detección»*): vacancias, intersticiales y clusters, sólo BCC, bajo GPL-3, sin la clasificación de morfología por ML. Después pidió revisar errores y alucinaciones y arreglar los hallazgos confirmados.

**Implementación (Claude, sin commit).** Se agregó el modificador *Defect analysis (CSaransh)* (`CSaranshDefectModifier`). Es un port fiel de csaransh-pp, commit 3480ae8 (release 0.4 + 10 commits). Incluye editor, atajo en la barra, `--csaransh-selftest` (ctest `CSaranshSelfTest`) y un modo batch `--csaransh-run`. Los 8 archivos son sólo GPL-3: `LICENSE.txt` lo declara como excepción, y un binario de Kink que los incluye se distribuye bajo GPL-3. `safeRunChecks` está apagado por defecto porque rechaza 592 de los 660 frames de `fe_bcc_vac`; el benchmark de ML-VAC también usa `-sc`. [Plan](../odd/tasks/csaransh-port.md).

**Revisión 4R y arreglos.**
- *Alucinaciones corregidas:* la versión «0.3.5» y una supuesta división por cero del original, que en realidad es inalcanzable.
- *Robustez:* sin los chequeos seguros, un a0 erróneo o un átomo lejano agotaba la memoria (`bad_alloc`). Ahora hay un límite propio, `LimitExceeded` (vacancias > máx(1000, N/10) o defectos > máx(2000, N/5)), y cancelación desde la GUI. Si hay átomos fuera de la celda o la celda no está alineada con los ejes, el estado pasa a warning.
- *Sin PBC:* con posiciones envueltas hay que dejar activada la opción de ignorar defectos de borde. Con ella apagada aparecen 35 a 242 defectos falsos en un cristal perfecto de 2000 átomos.
- *Script de paridad:* ahora compara también el resumen JSON y el tipo de error. Sumamos tests de los casos nuevos.
- *Verificador independiente:* sin bloqueantes. Probó con ASan/UBSan y la propagación de la cancelación. Sus 4 sugerencias menores se aplicaron.

**Pruebas.**
- Paridad con `csaransh-pp` ([script](vacancy_analysis/scripts/csaransh_parity.py), CSVs en `vacancy_analysis/results/csaransh_parity_*.csv`): idéntica en 14 de 14 configuraciones. Son vac (660 frames) y cascade (240 frames), cada uno en default, `-sc`, `-sb`, `-sb -sc`, `-sc -sd`, `-sc -sz` y `-sc -pt 0.3`. En vac sin `-sc`, los rechazos coinciden en tipo: 455 siavacdiff, 137/136 thresh y 1 vac.
- Self-test: todo PASS.
- CTest: 29/30, con el fallo conocido de volumen gaussiano en `ConstructSurfaceSelfTest`.

**Abierto.**
- Probar la cancelación desde la GUI real.
- Decidir si se agrega soporte PBC (el original no lo tiene).
- Los mensajes de error podrían mencionar la expansión térmica como causa de un a0 erróneo.
- `int(orig/a0)` es comportamiento indefinido con NaN o valores enormes; viene del original.
- Antes de publicar paquetes, decidir si los binarios pasan a GPL-3 o si el modificador queda fuera.

## Revisión de CSaransh · 14 de diciembre de 2026

**Codex.** Revisé el [port](../odd/tasks/csaransh-port.md) sin modificar el detector. Pasaron CSaranshSelfTest y los dos GuiEditors de build-release. Los ocho CSV existentes marcan 3600/3600 comparaciones iguales, incluidos rechazos coincidentes. Con los valores iniciales de Kink (-sc) se aceptaron 660 casos de vacancias y 240 de cascadas. Probé también los dumps originales y preparados de nvac_00/seed_12345 paso 10000 y E01keV_N25/run_00 hot y quench. Los conteos V/I coincidieron en ambas entradas (0/0, 5/5 y 5/5).

Reproduje dos problemas heredados tanto en csaransh-pp como en Kink con write_frame del script de paridad, BCC ideal 8³, a0=2.86, -sc. En unidades de a0 antes del desplazamiento, quitar (3,3,3) y añadir (3,3,3.8) da 0 V y 1 I sobrevivientes, mientras que añadir (3,3,2.2) da 0/0. CSaranshCore.cpp copia freeInterstitials a interstitials, clean modifica la copia y se exporta el original (458–484). Quitar (3,3,3) y (3,3,4) sin añadir átomos da un cluster de dos vacancias e in_cluster_V=0 por usar los intersticiales como denominador (576). Queda decidir cómo exponer correcciones sin perder la paridad y añadir ambos casos al autotest.

## ZIP portable para macOS · 11 de diciembre de 2026

**Plan de Codex.** Santi pidió planificar una distribución de Kink para macOS que se pueda descomprimir y abrir. El [plan](../odd/tasks/macos-packaging.md) propone un ZIP por arquitectura con `Kink.app`, primero Apple Silicon y después Intel. Se revisaron CMake, el `Info.plist`, la copia de plugins y bibliotecas y el CI de Windows. El ZIP interno Apple Silicon ya compila, pasa los 28 tests y se valida desde una extracción limpia; declara macOS 15.8.2 según los requisitos de sus bibliotecas. El cierre de distribución requiere abrir el ZIP desde Finder en un Mac limpio y firmar/notarizar con Developer ID.


**Primer workflow ARM64 (Codex).** Se preparó el [workflow de macOS](../.github/workflows/macos.yml) para un ZIP interno en `macos-15`, con Qt 6.8.3, Homebrew FFmpeg 7 con H.264 y un objetivo provisorio de macOS 15.0. El paquete verifica los Mach-O y la firma ad hoc y ejecuta DXA, Delaunay, Voronoi y video desde una extracción limpia. Pasaron localmente la configuración de CMake en Linux, el análisis de YAML y sintaxis Bash, la lectura del plist y una prueba simulada del auditor que acepta una dependencia interna y rechaza una absoluta de Homebrew. El commit `2a01b9e9d` se preparó en una copia aislada sobre la rama principal de GitHub, sin incluir cambios locales de Delaunay. Santi autorizó la primera compilación y el commit se publicó en `ci/macos-packaging`. La [ejecución ARM64 48853691902](https://github.com/TiagoBe0/ovito-ptm/actions/runs/48853691902) configuró con AppleClang 17 y llegó al paso 308 de 934. La segunda pasada de `rcc` no pudo parchear el objeto de fuentes IBM Plex generado con LTO. Se preparó el commit `10db7728c` para usar en macOS la generación estándar de recursos de Qt. Se verificó en Linux que `rcc` genera el recurso completo y GCC lo compila con LTO. Santi autorizó las correcciones y reintentos necesarios en la rama de prueba. Los runs y el arreglo final del empaquetado están detallados en el seguimiento siguiente; quedan la prueba de Finder y la firma/notarización de distribución.


**Seguimiento del ZIP macOS · 11 de diciembre de 2026.** El build ARM64 `48856611817` compiló y pasó CTest, pero falló al empaquetar por dependencias transitivas `@rpath` de FFmpeg. El commit `6c6b44b35` agregó los directorios `opt/*/lib` de Homebrew al buscador de `BundleUtilities`; la corrección hizo que el bundle resolviera y ajustara sus 392 bibliotecas. El run `48864706348` volvió a pasar compilación y los 28 tests, pero detectó que `libtesseract` requiere macOS 15.8.2 mientras el plist declaraba 15.0. El empaquetador ahora deriva el mínimo efectivo de los `LC_BUILD_VERSION`, lo escribe en `Info.plist` antes de firmar y lo refleja en `LEEME.txt` (`d42ba138f`). El run [48870119922](https://github.com/TiagoBe0/ovito-ptm/actions/runs/48870119922) terminó en verde: compilación, 28 tests, instalación del bundle y prueba limpia del ZIP. El artefacto `Kink-macos-arm64-d42ba138f802.zip` (67 867 628 bytes) quedó guardado en [`releases/macos`](../releases/macos/); pasó `unzip -t` y el SHA-256 coincide: `f9c22ccf84ee709feb7e259a979e36e4521b498b2d8a41ab8b423fd436f0cc0c`. `LEEME.txt` declara macOS 15.8.2.

## Delaunay con ajuste local de red · 10 de diciembre de 2026

**Pedido de Santi.** *«necesito que implementemos el metodo delaunay con ajuste local de lattice que estamos estudiando en Documents/ML-VAC. Probe el delaunay actual de este ovito pero da cualquier cosa»*; después pidió planificar la implementación.

**Revisión inicial de Codex (sólo plan).** Kink ya tiene `DelaunayVacancyModifier` y ajuste local en `src/kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.cpp`; la referencia está en `ML-VAC/software/mlvac/detector.py`. Ambas implementan prácticamente las mismas etapas y coinciden aproximadamente en parámetros para Fe BCC, aunque hay diferencias de escala/semántica (notablemente agrupación y radios físicos vs. relativos a a0). El self-test C++ cubre cristales ideales y vacancias sintéticas, pero no paridad con ML-VAC ni el snapshot que dio mal resultado.

Se creó el [plan de trabajo](../odd/tasks/delaunay-ajuste-local.md): comparar cada etapa con ML-VAC, inspeccionar PBC/ghost layer y decidir cualquier corrección con el caso real.

**Mediciones de Codex en E10keV_N50 (sin cambiar código):** run_26 (250 000 átomos, step 35145): Wigner–Seitz tiene 30 sitios vacíos, 29 tras filtrar sitios con átomo a menos de a0/2; ML-VAC y Kink dan 29. Ambos coinciden con los 29 WS filtrados (matching periódico a 1.2 Å); distancia máxima a WS: 0.231 Å ML-VAC, 0.338 Å Kink. Run_11 (step 35128), caso más difícil del benchmark existente: WS da 40 sitios candidatos, 39 tras el filtro estricto; ambos detectores dan 40. Los 40 coinciden con los candidatos WS sin filtrar. El extra queda a 1.4169 Å del átomo más cercano en Kink, apenas bajo a0/2=1.431 Å (ML-VAC: 1.3359 Å), así que es una diferencia del filtro de ocupación/definición, no una discrepancia entre los dos detectores. Kink y ML-VAC coinciden sitio a sitio con distancia máxima de 0.213 Å. Binario Kink del worktree `kink-rename` (0e035c47e); fuentes del modificador y batch idénticas a las del árbol principal. No se reprodujo el resultado «da cualquier cosa» en estos ejemplos; falta el snapshot y la configuración exactos de Santi. Detalle y comandos en el plan.

**Visualización añadida por Codex (sin commit).** `DelaunayVacancyModifier` tiene opciones apagadas por defecto para mostrar como `SurfaceMesh` las caras triangulares únicas de los tetraedros primarios y crear un `Particles` overlay separado con centros de esferas sobre el umbral Delaunay. Los marcadores son naranjas, pequeños y guardan `Circumsphere Radius`. La compilación incremental de `Particles` y `ParticlesGui` terminó (24 pasos); `git diff --check` pasó. No se ejecutaron tests ni se inspeccionó la GUI. Falta verificar en pantalla el borde periódico y confirmar la preferencia de Santi sobre marcar solo huecos detectados (actual) o todos los circuncentros.


**Auditoría de malla y centros (Codex).** Se identificaron facetas duplicadas por handles de imágenes periódicas, un supuesto de media celda en el renderer, una capa periódica sin garantía para esferas de radio arbitrario y un conteo que llama vacancias a los circuncentros sin ajuste. El self-test de detección pasó con los overlays apagados. También pasó el self-test de editores de partículas en modo offscreen. En una contraprueba independiente con SciPy, la misma regla de deduplicación produjo 498 caras frente a 425 clases periódicas y una capa delgada produjo 18 esferas con un vecino periódico dentro. El [plan de corrección y pruebas](../odd/tasks/delaunay-ajuste-local.md#auditoría-de-la-malla-y-los-centros--10-de-diciembre-de-2026) prioriza semántica, claves periódicas y cobertura. Quedan abiertas las pruebas de los overlays en pipeline y viewport, y la medición de memoria y tiempo. Esta ronda actualizó la documentación.


**Primera corrección de Delaunay (Codex).** Caras deduplicadas por átomos e imágenes relativas. Sin ajuste, la salida rotula y cuenta huecos, y reutiliza el objeto de reemplazo para dibujar los centros. El atributo `vacancy_count` requiere ajuste y `void_count` está disponible en ambos modos. La compilación incremental y los tests DelaunayVacancySelfTest y GuiEditorsParticlesSelfTest pasaron. El primero verifica ambas salidas visuales sobre BCC y FCC, con 12 276 y 10 380 caras periódicas únicas, respectivamente. Quedan pendientes el recorte de aristas largas, la verificación de esferas que exceden la capa periódica y la malla independiente de `a0`. [Detalle](../odd/tasks/delaunay-ajuste-local.md#primera-corrección-implementada).


**Segunda corrección de Delaunay (Codex).** Recorte explícito de facetas dentro de la celda y verificación en el conversor de visualización para celdas ortogonal y triclínica. La malla de un tetraedro abierto se puede mostrar con `a0` automático aunque todavía falte la constante para contar huecos. El detector avisa y descarta circunsferas que superan la capa periódica. Las esferas aceptadas en los dos controles se verificaron enumerando imágenes. Pasaron 28 de 29 pruebas y se reprodujo el fallo conocido de volumen gaussiano en `ConstructSurfaceSelfTest`. Los dos benchmarks Fe BCC conservaron byte por byte las 29 y 40 vacancias. Quedan la cobertura de huecos grandes, la medición del costo de malla en cascadas y el picking en el viewport. [Detalle](../odd/tasks/delaunay-ajuste-local.md#segunda-corrección-implementada).

**Tercera corrección de Delaunay · 11 de diciembre (Codex).** La capa periódica crece si quedan esferas fuera de cobertura. Se recuperaron 91 esferas ortogonales y 89 triclínicas que excedían la capa inicial. La búsqueda independiente verificó todos los centros mostrados. El límite de ampliación aún puede omitir huecos. El viewport OpenGL identificó 207 facetas distintas y el self-test verificó que las piezas de una faceta partida compartan identificador. En las dos cascadas Fe BCC, la malla suma alrededor de 700 MiB de pico RSS y genera 3,24 millones de triángulos. Los centros tuvieron un costo cercano al de la base. Las seis exportaciones conservaron byte por byte las 29 y 40 vacancias. Pasaron 28 de 29 pruebas, con el fallo conocido de volumen gaussiano. Quedan por caracterizar el límite en celdas muy delgadas y el costo de renderizado de las cascadas en GPU. [Detalle, mediciones y reproducción](../odd/tasks/delaunay-ajuste-local.md#tercera-corrección-implementada--11-de-diciembre-de-2026).

**Delaunay por átomo · 11 de diciembre (Codex).** El modo que conserva los átomos agrega coordinación de primera capa y seis propiedades de los huecos y las vacancias ajustadas en un radio de 2,1 × a₀. Los campos de vacancia se completan al activar el ajuste de red. Se contrastaron todas las propiedades por mínima imagen en Fe BCC y Cu FCC, y el exportador LAMMPS escribió las siete columnas en el control BCC. Las dos cascadas conservaron byte por byte sus sitios de reemplazo. Pasaron 28 de 29 pruebas, con el fallo gaussiano conocido. [Propiedades y valores de ausencia](../odd/tasks/delaunay-ajuste-local.md#propiedades-de-delaunay-por-átomo--11-de-diciembre-de-2026).

**Revisión de propiedades de Delaunay · 11 de diciembre (Codex).** Pasaron `DelaunayVacancySelfTest` y `GuiEditorsParticlesSelfTest` con el binario local de Kink. Los controles por átomo cubren Fe BCC y Cu FCC, cruces periódicos, el modo sin ajuste y la exportación LAMMPS. El batch reprodujo un error con `a0 = 2,862` explícito tanto en una caja abierta de tres átomos como en una celda BCC periódica de dos átomos. El retorno para menos de cuatro posiciones salta el diagnóstico de red. Ambos casos informan éxito, `in_domain=true` y `lattice_fraction=0`. Al conservar los átomos, la misma rama deja `Delaunay Coordination` en −1. Queda abierta la corrección del diagnóstico y del tratamiento de celdas periódicas con pocos sitios primarios. La revisión no modificó el código del detector.

**ZIP portable Linux x86-64 · 11 de diciembre (Codex).** Se recompiló Kink desde `9bb1ffa2f` con los cuatro archivos fuente locales de Delaunay. El [paquete](../releases/linux-x64/kink-linux-x64_2026-12-11-delaunay.zip) pesa 123 432 001 bytes y su SHA-256 es `5664ea405cb3e66a1d794b6579988cf0676dffd03a3ea1f05396be8b48d307f8`. Pasó `unzip -t`. Desde una extracción nueva y con entorno limpio pasaron Delaunay (incluidos los controles por átomo), Voronoi, video y editores de partículas. En CTest pasaron 28 de 29 pruebas y reapareció el fallo conocido de volumen gaussiano en `ConstructSurfaceSelfTest`. Sigue abierto el diagnóstico de Delaunay para menos de cuatro átomos. Las pruebas se ejecutaron en la máquina de compilación.

**Constante de red automática en Delaunay · 11 de diciembre (Codex).** Con `a0=0`, Delaunay estima la constante de cada frame a partir de la mediana de hasta 4096 ajustes locales a la plantilla BCC o FCC elegida. Se usa PTM con su corte RMSD de 0,1 y se calcula la escala de mínimos cuadrados de la plantilla hacia las posiciones para reducir el sesgo por desplazamientos térmicos. Si menos de la mitad de los centros muestreados aportan un ajuste válido, se usa el estimador anterior de primera capa y se avisa en el estado del pipeline. Un valor positivo fija la constante. El nuevo atributo `DelaunayVacancy.lattice_constant_source` permite distinguir las rutas.

Pasaron `DelaunayVacancySelfTest` y `GuiEditorsParticlesSelfTest` en el build incremental aislado. El primero verifica una expansión de 12 % entre dos frames del mismo pipeline, BCC y FCC, el valor manual y la advertencia con la plantilla equivocada. Las dos cascadas Fe BCC E10keV_N50 conservaron sus 29 y 40 vacancias y los mismos clusters que con 2,862 Å manual. El desplazamiento máximo entre sitios emparejados por mínima imagen fue 0,000472 Å.

| Au FCC masivo | Referencia por volumen y conteo ideal (Å) | Primera capa (Å) | Automático con PTM (Å) |
|---|---:|---:|---:|
| 0 K | 4,07011 | 4,07010 | 4,07010 |
| 300 K | 4,07517 | 4,08210 | 4,07522 |
| 600 K | 4,08811 | 4,10408 | 4,08981 |

Los tres controles de Au dieron cero vacancias. Para reproducir se usa `--delaunay-vacancy-run DUMP --delaunay-vacancy-out SITES --delaunay-vacancy-lattice fcc` sobre los snapshots `perfect_T{0,300,600}.dump` de `research/amorphous_detection/data/calib_Au`. Queda por caracterizar la estimación en muestras con varias fases o deformación anisótropa.

## Voronoi 2D (plan) y ocultar la barra de métricas · 9 de diciembre de 2026

**Pedido de Santi.** *"podemos planificar la implementacion de un checkbox para usar voronoi en 2D ? Debemos probarlo con un caso conocido que sepamos lo que da"*, después *"revisemos por si cometimos un error"* y *"dale corrijamos los erroees , queiro que la barra lateral derecha que tiene el histograma tiene la opcion de ocultr"*.

**Voronoi 2D (Claude, sólo plan).** El plan está en [`odd/tasks/voronoi-2d.md`](../odd/tasks/voronoi-2d.md). Usa la celda de voro++ como un prisma de altura h. La revisión del primer borrador encontró seis errores, ya corregidos:
- El honeycomb es degenerado, así que no sirve como caso limpio para la coordinación.
- La periodicidad en z produce imágenes del propio átomo y un `pbcShift` erróneo, por eso las posiciones se aplanan en todo el motor.
- El retorno temprano usa `volume3D()`.
- El umbral de aristas actúa sobre las caras laterales, no sobre las tapas.
- Las tapas se detectan por el id de pared (−5/−6), no por la normal.
- Falta validar la celda cuando xz o yz no son nulos.

El único caso limpio es la red triangular. Todavía no hay código.

**Barra de métricas (Claude, sin commitear).** El riel lateral tiene un botón nuevo, *Metrics panel*, que oculta y muestra la barra derecha con el histograma. La elección se guarda en `kink/metrics_strip_visible`. Se probó test-first en `GuiEditorsParticlesSelfTest`: RED, porque el botón no existía; GREEN después: el botón oculta la barra, la vuelve a mostrar y guarda el estado. El suite completo pasó 28 de 28.

**Voronoi 2D implementado (Claude, sin commitear).** Se agregó el checkbox *2D tessellation (xy plane)* al modificador Voronoi analysis. Una celda 2D también usa este modo. El nuevo [`VoronoiSelfTest`](../src/ovito/particles/modifier/analysis/voronoi/VoronoiAnalysisSelfTestService.cpp) compara contra respuestas conocidas:
- Red triangular en celda 2D, en celda 3D `pp pp pp` con z dispersas, con radios uniformes, en celda inclinada y en caja abierta: área (√3/2)a², 6 vecinos, radio a/√3.
- Red cuadrada y honeycomb, con umbral.
- 30 puntos al azar contra `scipy.spatial.Voronoi` ([script](voronoi_2d/scipy_reference.py)): áreas con error de 1e-12. Los vecinos coinciden con y sin umbrales.
- Rechazo de celdas inclinadas en z.
- Regresión 3D con FCC.

Pasaron 42 de 42 chequeos y 29 de 29 tests del suite. Antes de implementar, todos los casos 2D fallaban y el FCC pasaba. A mano: el resultado no cambia con h × 0,05 ni con h × 7. Sin umbral, el honeycomb da 66 de 96 celdas con 4 vecinos, por degeneración.

**Revisión del verifier.** Encontró un error que bloqueaba: en 2D se ignoraba el umbral de arista. Reproducido en RED (21 celdas distintas) y arreglado. Confirmó de forma independiente la geometría, los bonds y PBC, `onlySelected`, el camino triclínico y que el 3D no cambia.

**Abierto.**
- Ninguna prueba cubre un arranque con la barra ya oculta.
- Falta fijar la coordinación de borde en la caja abierta.
- Dos capas con la misma proyección xy dan el error genérico de voro++, sin pista 2D.
- Una muestra 3D multicapa con `use2D` da resultados sin aviso.
- El checkbox no se verificó visualmente.

**Paquete Linux (pedido de Santi: *"compilemos una version actualizada con estos cambios"*).** `releases/linux-x64/kink-linux-x64_2026-12-09-voronoi2d.zip` (124 MB). Se armó desde `54976d064` más los cambios sin commitear en `src/`. Se descomprimió aparte y se corrió con `env -i` y HOME vacío:
- `--voronoi-selftest`: 42 de 42.
- `--gui-editors-selftest particles`: todo pasó, incluido el botón de la barra de métricas.

Windows queda pendiente: sólo se compila en el CI, que requiere commitear y pushear. No se probó en otra máquina.

## Batería de pruebas del clasificador amorfo · 9 de diciembre de 2026

**Pedido de Santi.** *"necesito que generemos unas pruebas para el modificador de deteccion de amorfo en un directorio dentro del proyecto para poder probar si esta dando algo razonable o si no"*.

**Qué hay (Claude, sin commitear).** [`amorphous_detection/tests/`](amorphous_detection/tests/README.md):
- `make_cases.py` genera en 1 s casos sintéticos con verdad conocida, sin LAMMPS: FCC con ruido de 0,10 a 0,50 Å rms, empaquetamiento aleatorio denso, esferas de vidrio de R = 6 a 20 Å y láminas de t = 6 a 20 Å. Las esferas y láminas se recortan de `glass_T0` y se embeben, sin relajar, en el FCC.
- `run_tests.py` corre el modo batch sobre esos casos y sobre los dumps de `calib_Au`. Juzga cada caso contra expectativas fijadas antes de ver los resultados e imprime PASS/FAIL/INFO. También guarda `results/results_<fecha>.csv` y sale con código 1 si hay un FAIL.
- Tarda unos 15 s en total.

**Resultado con los parámetros por defecto: 25 PASS, 1 FAIL, 17 INFO.**
- Negativos: cero Amorphous en los 19 casos, incluidos el FCC con ruido de 0,20 Å y todos los LAMMPS. Con ruido de 0,30 a 0,50 Å el modificador sigue dando cero, mientras que PTM llama Other a 4697, 15 435 y 16 365 de 16 384 átomos. Es un buen argumento contra "PTM Other = amorfo".
- Empaquetamiento aleatorio: 16 381/16 384 Amorphous.
- FAR: ningún átomo del cristal a más de 10 Å de una inclusión salió Amorphous. La precisión de las inclusiones detectadas está entre 0,96 y 1,00.
- Detección mínima: las esferas de R ≤ 8 Å y la lámina de 6 Å no se detectan.
- **FAIL en `glass_sphere_R20`: recall 0,42 (umbral 0,5).** No es monótono con el radio: R10 da 0,82, R12 0,35, R15 0,67 y R20 0,42. Contando sólo los átomos que ya son Amorphous en el vidrio masivo (`recall_vs_bulk`), R20 llega a 0,62 frente a 0,85 en R10.
- Diagnóstico de R20: de los 1102 átomos amorfos en el masivo, 398 pasan a defecto puntual. La esfera arrastra 278 átomos que el clasificador ya llama cristalinos en el vidrio de origen, y sólo 45 insertados llegan a profundidad 3. La región es ese núcleo dilatado 3 saltos, así que el vidrio contiguo más lejano queda como "Point defect".
- Es el comportamiento diseñado ("el núcleo crece hasta minDepth saltos"), no un error de código. Sí indica que, en un vidrio con islas ordenadas, la región subestima el volumen desordenado conectado.

**Pruebas del propio arnés.** Se corrió la batería completa dos veces, con el mismo resultado. Se verificó el código 1 con el FAIL. No hay test del arnés en sí.

**Abierto para Santi.**
1. Decidir si la región debería crecer por todo el desorden conectado al núcleo, y no sólo hasta minDepth saltos. Eso recuperaría los 398 átomos, pero hay que vigilar que no absorba bordes de grano tocados por una inclusión.
2. Decidir si el umbral de recall 0,5 para R ≥ 15 Å es la expectativa correcta, dado que el vidrio masivo sólo llega a 0,677.
3. Las inclusiones no están relajadas, así que todavía falta un control positivo embebido y relajado que no recristalice.

## Paquetes de Kink para Linux y Windows · 9 de diciembre de 2026

**Pedido de Santi.** *"compilemos una version para windows y linux"*.

**Linux (Claude).** `build-release` compiló sin el OOM del 6/12 (8 GB libres en disco). `ctest` dio 28/28, incluido el chequeo de IBM Plex en `GuiEditorsParticlesSelfTest`, que había quedado sin prueba válida. Paquete: `releases/linux-x64/kink-linux-x64_2026-12-09.zip` (124 MB), `9de1b1258` + cambios sin commitear. Descomprimido aparte y con `env -i`, pasaron `--amorphous-regions-selftest`, `--video-selftest` y `--gui-editors-selftest particles`. No se probó en otra máquina.

**Visor blanco (pedido de Santi: *"cambiemos los colores del viewer que actualmente son los mismos que ovito. Quiero ponerles un color blanco puro"*).** El esquema claro que ya existía en Preferencias → Viewports pasa a ser el de fábrica: fondo (1, 1, 1), con títulos y selección negros y grilla gris oscura. "Dark" conserva los colores de OVITO. RED: el nuevo chequeo de `GuiEditorsParticlesSelfTest` falló con fondo (0, 0, 0). GREEN: ctest 28/28. Ojo: quien ya guardó ajustes de viewport (por ejemplo, el eje vertical) tiene los colores escritos en `~/.config/Kink/Kink.conf` y sigue viendo negro hasta elegir "Light" en Preferencias. Es el caso de la máquina de Santi. No se revisó a ojo en la GUI.

**Visor con identidad propia (segundo pedido: *"no me gustan los colores del viwewr sigue igual que ovito , que podemos ponerle para diferenciarlo o hacerlo ver mas novedoso"*).** Santi eligió "Degradado claro" y "Migrar una vez".
- Fondo con degradado vertical de blanco a #E3E8F0, sólo en el visor interactivo. Las imágenes renderizadas y el modo preview conservan el fondo de Render settings.
- Borde del viewport activo #2563EB (el azul de la interfaz), celda sin seleccionar #334155, títulos #374151 y grilla en grises azulados.
- "Dark" en Preferencias restaura los colores de OVITO.
- Hay un nuevo color `COLOR_VIEWPORT_BKG_BOTTOM`. Si los colores guardados no tienen esa clave y coinciden con un preset de OVITO (Dark de fábrica o el Light anterior, que era el blanco de `0794b7474`), se reemplazan una vez por el esquema de Kink. Los colores propios se conservan, sin degradado.

**Pruebas.** El self-test de la GUI tiene 6 chequeos de colores: valores de fábrica, migración de Dark y del Light anterior, colores propios conservados y Dark guardado por Kink. RED observado en el caso del Light anterior. Una mutación que desactiva la migración hace fallar el test. ctest dio 28/28. El verificador independiente no encontró bloqueos y su sonda C++ cubrió 11 casos de `load()`.

**Sin verificar.** No se vio el degradado en pantalla: con `QT_QPA_PLATFORM=offscreen` Qt se cae en `rhiFlush` al mostrar la ventana, y no hay Xvfb. Santi tiene que mirarlo. La celda de un pipeline seleccionado se dibuja en azul (COLOR_SELECTION).

**CI del push `d38ca65d5`.** Fallaron los dos builds, por causas ajenas al visor:
- Windows: el rcc de MSVC no admite el modo `BIG_RESOURCES` de las fuentes ("No data signature found"). Ahora ese modo se usa sólo con GCC.
- AppImage: faltaba `libfribidi.so.0` en el contenedor de prueba (linuxdeploy lo deja al sistema). Se agregó `libfribidi0`.

**Windows.** Sólo se compila en el CI, que corre al pushear `feature/ptm-dxa`. Santi autorizó commitear y pushear.

**Paquetes finales (`58fd467c5`).** El CI pasó en Windows (ctest 26/26) y en Linux (28/28, con la prueba del AppImage en contenedor limpio).
- `releases/windows-x64/kink-windows-x64_2026-12-09.zip`, 58 MB.
- `releases/linux-appimage/Kink-x86_64_2026-12-09.AppImage`, 127 MB. En local pasó `--amorphous-regions-selftest`.
- `releases/linux-x64/kink-linux-x64_2026-12-09.zip`, zip portable armado en local.

Ninguno se probó en otra máquina. Falta que Santi revise el visor a ojo.

**Zip final de la tarde (pedido de Santi: *"generame un zip final para linux con las ultimas actualizaciones que hicimos"*).** `releases/linux-x64/kink-linux-x64_2026-12-09-final.zip` (124 MB), desde `54976d064` sin cambios en `src/`. `build-release` ya estaba al día y ninja no tuvo nada que compilar. Se descomprimió aparte y se corrió con `env -i` y HOME vacío. Pasaron `--amorphous-regions-selftest`, `--video-selftest` y `--gui-editors-selftest particles` (offscreen y sin `--nogui`, que este test rechaza). El batch sobre `glass_T0` reproduce los 11 087 amorfos. No se probó en otra máquina.

**Clasificador amorfo.** El modificador está commiteado (`078c3b0ba`) con editor y self-test, pero la calibración sigue abierta: falta un control positivo embebido, el radio mínimo detectable y la calibración del umbral 0,3.

## Preparación de la compresión BCC c9900 · 7 de diciembre de 2026

Codex verificó las 152 sumas MD5 del manifiesto (151 dumps y log), las cabeceras y el orden temporal de 986 078 átomos periódicos. La [carpeta de análisis](dislocation_tracking/c9900/README.md) incluye el lanzador y la serie mecánica sincronizada, de 0 a 300 ps cada 2 ps y hasta −30 % de deformación ingenieril en z.

Se ejecutaron DXA y seguimiento con PTM y CNA en los pasos 200000 y 202000. Ambos métodos devolvieron éxito en los dos cuadros. Las densidades PTM fueron 1,17365 y 1,17056 × 10¹⁷ m⁻², frente a 1,18329 y 1,18534 × 10¹⁷ m⁻² con CNA. PTM enlazó 440 identidades entre ambos cuadros y CNA enlazó 461. Los 181 tracks PTM con una sola aparición requieren inspección para interpretar su origen. El piloto permite comparar densidades y segmentación. Quedan abiertos el barrido completo, la revisión de eventos y el control de la contribución afín a las velocidades.

## Tipografía IBM Plex en Kink · 6 de diciembre de 2026

**Pedido de Santi.** *"Quiero que cambiemos la tipografia, pongamos unas fuentes distintas pero igual de tecnicas ya que es software cientifico"*. Eligió IBM Plex Sans + IBM Plex Mono.

**Cambios (sin commitear).**
- `src/ovito/gui/desktop/resources/fonts/`: Plex Sans Regular, Italic, Medium, SemiBold, Bold, BoldItalic; Plex Mono Regular, Medium, SemiBold; `OFL.txt`. Se convirtieron sin pérdida, de WOFF a TTF con fontTools, desde `@ibm/plex-sans@2.0.0` y `@ibm/plex-mono@2.5.0` de npm. En total son 1,8 MB.
- `CMakeLists.txt` de Gui: recurso aparte `kink_fonts` con `BIG_RESOURCES`. Embebidas en `gui.qrc`, rcc genera un `.cpp` de 8,6 MB.
- `applyKinkTheme` registra las fuentes y usa Plex Sans en toda la aplicación. Si alguna fuente no carga, se mantiene la del sistema.
- `kink.qss`: Plex Mono en las estadísticas del histograma y en las tablas del inspector de datos; los encabezados quedan en Plex Sans.
- La terminal del agente y el extracto de archivo de `InputColumnMappingDialog` usan Plex Mono, con la mono del sistema como respaldo.
- `--gui-editors-selftest particles`: nuevo chequeo con `QFontInfo` de que la interfaz resuelve a Plex Sans y los números a Plex Mono.

**Pruebas.** No hay prueba válida todavía. Un primer self-test corrió con el binario anterior y no cuenta. `build-release` no compila: el kernel mata `cc1plus` por un OOM global. `/proc/meminfo` indica unos 26 GB de MemAvailable, pero el informe del OOM marca la caché de archivos como no reclamable (`all_unreclaimable? yes`). El disco raíz está al 100 % (2,3 GB libres). La falla se repite con `-j1` en `InputColumnMappingDialog.cpp`, una línea de cambio. Es un problema del entorno.

**Abierto.** Liberar disco y caché, compilar `build-release` y correr el self-test offscreen. Revisar visualmente el resultado y la build de Windows del CI.

## Exportación de video MP4/GIF en Linux · 5 de diciembre de 2026

**Pedido de Santi.** *"necesito que arreglemos la generacion de movies mp4 o gif en ovito kink para linux sobretodo"*.

**Diagnóstico (Claude).** El encoder escribe GIF, AVI, MP4 y MOV a 64×48 en el build local y en el zip `kink-linux-x64_2026-12-05`, que incluye libavcodec, libx264 y sus dependencias. Se encontraron dos fallas:
1. **Tamaños impares.** MP4 y MOV usan H.264 en yuv420p y rechazan un ancho o alto impar con *"Could not open video codec: Generic error in an external library"*. Basta un tamaño de render como 1001×751 para provocarlo. Hasta ahora sólo se redondeaba el ancho de GIF.
2. **AppImage del CI sin video.** `linux.yml` no instalaba las librerías de desarrollo de FFmpeg. CMake sólo advierte y compila sin `OVITO_VIDEO_OUTPUT_SUPPORT`. Además, la prueba del AppImage no corría `--video-selftest`, a diferencia de la de Windows.

**Cambios.**
- `VideoEncoder::openFile` redondea las dimensiones hacia abajo, al múltiplo del bloque de croma del formato de píxel (`av_pix_fmt_desc_get`). `writeFrame` ya reescala la imagen con `sws_scale`.
- `--video-selftest` ahora cubre GIF, AVI, MP4 y MOV a 64×48 y 65×49. Para MP4 y MOV verifica el box `ftyp`.
- `linux.yml` instala `libav*-dev`, `libswscale-dev` y `libswresample-dev`, y corre `--video-selftest` sobre el AppImage en el contenedor limpio. Un binario sin FFmpeg no reconoce la opción y sale con código 1, así que el CI falla.

**Pruebas.** El test detectó la falla antes del arreglo: 65×49 en MP4 y MOV falló con el error de arriba. Después del arreglo pasan los 10 casos, y `ctest` en `build-release` da 28/28. El CI de Linux no se corrió (no hubo push). Tampoco se verificó la exportación desde la GUI: no hay un ffprobe local para inspeccionar los archivos.

**Verificación independiente (subagente verifier).** No encontró bloqueos. Con una prueba aparte contra libav 6.1, reprodujo el fallo de libx264 con 65×49, 65×48 y 64×49. Sus advertencias, ya aplicadas:
- El self-test ahora cubre cada dimensión impar por separado (16 casos de video).
- El contenedor de prueba del AppImage instala `libasound2t64`. libavfilter depende de libflite y ésta de ALSA, que linuxdeploy deja al host.

Al rehacer la prueba volvió a dar 28/28. Advertencias que siguen en pie:
- El AppImage crece mucho: FFmpeg arrastra unas 167 bibliotecas, alrededor de 210 MB sin comprimir.
- AVI a tamaño impar también se reescala 1 px.
- Un render de 1 px sigue sin poder exportarse a MP4.

**Paquete.** Se generó con `research/linux_build/build_portable_zip.sh build-release releases/linux-x64 kink-linux-x64_2026-12-05-video` y quedó en `releases/linux-x64/kink-linux-x64_2026-12-05-video.zip` (123 MB). El zip anterior del mismo día sigue ahí, sin el arreglo. Se descomprimió en otra carpeta y se corrió `--video-selftest` con entorno limpio (`env -i`, HOME vacío): pasaron los 16 casos. Se copiaron los archivos de salida mientras corría la prueba y se decodificaron con OpenCV (AVI, MP4 y MOV) y Pillow (GIF): 15 de 16 tienen 4 cuadros legibles. El MOV de 65×49 se borró antes de poder copiarlo. Los videos con tamaño impar salen recortados a par, por ejemplo 64×48. El GIF conserva la altura impar porque sólo se redondea el ancho. No se probó en otra máquina.

**Abierto.** Que Santi pruebe en la GUI un render de animación a MP4 y GIF y confirme si su síntoma era éste. Si era otro, describir el error.

## Barra de modificadores y paquete Linux de Kink · 5 de diciembre de 2026

**Pedido de Santi.** *"Quiero pensar una mejor forma de listar todos los modificadores porque uno está un montón de tiempo buscando entre todos"*. Propuso separar los de selección y eliminación en una barra de íconos y destacar DXA, PTM, WS y Coordination analysis. Aprobó la propuesta de Claude (*"me gustan tus sugerencias, continuemos"*) y pidió un zip para Linux.

**Revisión de `e6f729387` y `9de1b1258` (Claude).** No hay errores que rompan algo. Se arreglaron tres detalles:
- El rediseño había quitado la barra de keyframes (`AnimationTrackBar`). Volvió debajo del slider de tiempo.
- Quedaba un comentario suelto del panel About.
- El cajón guardaba su tamaño al soltar cualquier botón del mouse. Ahora sólo lo guarda al soltar el izquierdo.

Sigue abierto: el chequeo de novedades todavía descarga la página de ovito.org, aunque ya no la muestra. Corresponde al rebrand.

**Barra de modificadores (`ModifierQuickBar`).** Está arriba de la lista del pipeline, en el cajón Pipeline, y tiene tres filas:
1. **Chips con sigla:** DXA, PTM, WS, CN, CNA y Cluster por defecto. Se cambian con el botón "+" (menú por categoría) o con clic derecho → "Unpin". Se guardan en `kink/pinned_modifiers`.
2. **Íconos SVG nuevos** para Expression selection, Select type, Manual selection, Invert selection, Clear selection, Delete selected, Slice, Replicate y Affine transformation.
3. **Buscador con alias**, que también acepta términos en castellano: "ws" y "vacan" encuentran Wigner-Seitz, "dxa" encuentra Dislocation analysis y "borrar" encuentra Delete selected. Incluye las plantillas. Enter inserta el primer resultado.

El desplegable completo sigue debajo. Todo pasa por las mismas acciones `InsertModifier.*` del ActionManager. Las reglas de inserción:
- Con un ítem seleccionado, el modificador va encima de él y se verifica que sea aplicable.
- Sin selección, va al final del pipeline, como hace `PipelineListModel::applyModifiers`.

Ubicación: dentro del cajón. Santi aprobó las sugerencias sin elegir entre el cajón y el visor, así que queda por confirmar si la quiere siempre visible sobre el visor.

**Pruebas.**
- **RED.** El nuevo `checkModifierQuickBar` del test de editores de la GUI falló con "not found on the pipeline page".
- **GREEN.** El test verifica los 6 chips, los 9 íconos con tooltip, la inserción y el borrado de Clear selection por clic, 5 búsquedas por alias, que "zzqx" no devuelva resultados y que Enter inserte el primer resultado.
- **Ajuste del test.** El test comprobaba `isEnabled()` sin refrescar el estado de las acciones. Al refrescarlo el buscador antes de que hubiera enlaces, BondOrder figuraba como no aplicable. Ahora el test llama a `updateActionState()` igual que la lista al abrirse.
- **ctest 28/28 en `build-release`.** Incluye `ConstructSurfaceSelfTest`, que en la primera revisión figuraba como fallido.

**Paquete.** Se generó con `research/linux_build/build_portable_zip.sh build-release releases/linux-x64 kink-linux-x64_2026-12-05` y quedó en `releases/linux-x64/kink-linux-x64_2026-12-05.zip` (123 MB).
- Se descomprimió en otra carpeta y se corrió el test de editores de la GUI con entorno limpio: ALL PASSED, con la barra incluida.
- `VERSION.txt` dice `9de1b1258 + cambios sin commitear en src/`.
- No se probó en otra máquina.
- El `LEEME.txt` y el lanzador `./ovito` todavía dicen OVITO.

**Abierto.**
- Que Santi revise la barra a ojo. No se abrió la GUI en el escritorio.
- Falta commitear el cambio.
- Pendiente: lista de recientes debajo del buscador y renombrar el lanzador y el LEEME a Kink.

## Kink pasa a ser la rama principal · 5 de diciembre de 2026

**Decisión de Santi.** *"a partir de ahora esta es la rama mas importante y que debe funcionar bien en linux y windows"*. `feature/rebrand` se llevó por *fast-forward* a `feature/ptm-dxa` (`bc8ade289` nombre y atribución, `e6f729387` visor, `9de1b1258` arreglo) y se pusheó hasta `e6f729387`. El CI de Windows y Linux corre con ese push. `9de1b1258` falta pushear. Las ramas viejas (`ovito-vacancy`, `ovitopro-win`, `feature/dislocation-tracking*`) no se tocaron; queda decidir si se archivan.

**Franja de métricas.** Es una franja fija de 240 px a la derecha del visor (`ViewerSidePanel` + `MetricsSidePanel`) con conteos, celda, tipos e histograma en vivo. El test de los editores de la GUI exige que se vea sin abrir nada, que muestre el número de partículas y que el histograma tenga datos. RED: falla sin los objectName. La mutación que quita `updateDisplay` falla con "No pipeline output.". El pedido textual de la franja no quedó registrado: Santi debe confirmarla, porque con riel y franja el visor ocupa ~85 % de 1920 px.

**Verificador independiente (sin bloqueantes).**
- **Portabilidad a MSVC: sin problemas.** Los exports son correctos. Qt 6 compila con `-utf-8` los literales no ASCII. No hay choques con macros de `windows.h`.
- **S1, arreglado en `9de1b1258`.** Las acciones de página del command panel cambiaban la página oculta sin abrir el cajón, así que el editor de un modificador recién insertado no se veía. Ahora pasan por `setCurrentCommandPanelPage`. El test nuevo falló primero (RED) y ahora pasa. ctest 28/28.
- **Abierto:**
  - S2: un `Kink.conf` guardado con `bc8ade289` restaura el riel como toolbar superior. Falta versionar `saveState`/`restoreState`.
  - Rendimiento de la franja con más de 1 M de átomos sin medir.
  - NaN/inf en el histograma.
  - Los cajones izquierdo e inferior se solapan en la esquina.
  - Falta un test de carga de `.ovito`.

**Propuesta abierta.** Kink en red de oficina: descubrimiento en la LAN, "ver lo que ve X" con la sesión `.ovito` en sólo lectura y modo seguir. Para diseñarlo hay que saber si los dumps están en un disco compartido.

## Acceso local a Kink · 5 de diciembre de 2026

Codex creó el enlace relativo `build-kink` en la raíz hacia `.worktrees/rebrand/build-release`. Se verificó que `./build-kink/bin/ovito --version` devuelve Kink 3.14.1.

## Rebrand · ronda 2 · visor Kink · 5 de diciembre de 2026

**Dónde está.** Todo el rebrand vive en el worktree `.worktrees/rebrand` (rama `feature/rebrand`, avanzada en *fast-forward* hasta `feature/ptm-dxa` @ b4d141872), para no cambiarle la rama al agente que trabaja en `feature/ptm-dxa`. Todavía no hay commits del rebrand. **Pendiente de Santi:** en el checkout principal quedaron sin commitear, como copia, las 7 ediciones de la unidad 1 y `odd/tasks/rebrand.md`. Hay que revertirlas allí para que no entren en `feature/ptm-dxa`. El plan completo está en `odd/tasks/rebrand.md` del worktree.

**Unidad 1 (nombre y atribución), verificada.** La app se llama Kink: lo cambian `--version`, la descripción de la CLI, el título de la ventana y el *About*. El *About* dice "Based on OVITO Basic, © 2025 OVITO GmbH" y que Kink no está afiliado a OVITO GmbH. Las cabeceras de copyright, los LICENSE y el historial quedan intactos. Los ajustes de la GUI pasan a `~/.config/Kink/`. El verificador independiente encontró un bloqueante, ya arreglado: `DelaunayVacancyUserDefaultsSelfTest` plantaba `Ovito/Ovito.conf` y pasaba sin probar nada; ahora usa `${OVITO_APPLICATION_NAME}`. **Pruebas:** ctest 28/28 en el build principal.

**Unidad UI (visor Kink), escrita y sin compilar todavía.** Santi pidió: *"quiero que la pantalla sea 90% visualizador y que los modifiers y tablas se desplieguen pero que esten minimzados todo el tiempo y si el usuario los quiere usar que los abra"*. Eligió un cajón superpuesto al visor, un estilo claro minimalista y una barra de animación fina.

- `mainwin/OverlayDrawer.{h,cpp}` (nuevo): panel hijo del área del visor, fuera del layout. Se ancla al borde izquierdo o al inferior. Su tamaño se ajusta con un grip y queda guardado en QSettings (`app/drawers/*`). Se cierra con Esc.
- `MainWindow.cpp`:
  - La toolbar principal pasa a ser un riel vertical a la izquierda, con botones checkables que abren el `CommandPanel` en un cajón izquierdo. Las tabs del panel quedan ocultas y el selector de pipeline va en su cabecera.
  - Otro botón abre el `DataInspectorPanel` en un cajón inferior.
  - Los controles de cámara flotan arriba a la derecha.
  - La barra inferior queda en una sola fila: animación, slider, tiempo, auto-key, ajustes y estado.
  - Se eliminaron el dock del Command Panel y la track bar de keyframes.
  - `setCurrentCommandPanelPage` ahora abre el cajón.
- `DataInspectorPanel`: cuando el padre no es un `QSplitter`, `open()` y `collapse()` emiten `openRequested`/`collapseRequested`. El estado activo de los applets pasa a depender también de `isVisible()`, así que una tabla oculta no se actualiza.
- `GuiApplication.cpp`: `automaticallyEnableDarkMode()` devuelve siempre false. `applyKinkTheme()` fija una paleta clara y carga `resources/mainwin/kink.qss`, con reglas acotadas por objectName a la carcasa.
- Desviación respecto de lo pedido: el cajón **no** se cierra al hacer clic afuera, porque los modos de pick de los modificadores necesitan clicks en el visor con el editor abierto.

**Pruebas de la unidad UI.** El primer build completo se cortó por un *internal compiler error* de gcc en `OpenGLLinePrimitive.cpp`, un archivo que no se tocó. El reintento compiló sin errores. Los dos `GuiEditors*SelfTest` fallaron porque exigían el inspector colapsado dentro de un `QSplitter`, que ya no existe. Esa verificación se reemplazó por el requisito nuevo: dos cajones cerrados al arrancar, y `open()`/`collapse()` del inspector abren y cierran su cajón. Una mutación (sin `Q_EMIT openRequested()`) hace fallar la verificación nueva con "open() opened it: false". Con el código restaurado, ctest da 28/28 y los editores pasan con el panel dentro del cajón. Una captura real mostró que el riel medía unos 265 px porque contenía el campo de búsqueda rápida. La búsqueda se movió a la esquina de la barra de menú; ese cambio está compilado y testeado, pero sin captura nueva. El texto "This is a non-commercial session." que aparecía sobre la captura no está en el código: es el cartel de una herramienta de escritorio remoto del sistema, no de Kink. **No abrir ventanas en el escritorio de Santi:** puede estar transmitiendo con OBS.

**Para la revisión de Codex.**
1. Ciclo de vida de `DataInspectorPanel` fuera del splitter: `openDataInspector()` → `open()` → `openRequested` → cajón visible. ¿Algún camino deja applets activos con el cajón oculto, o al revés?
2. `GuiEditorsSelfTestService` sobre editores con el panel oculto: ¿depende de que los widgets sean visibles?
3. Una hoja de estilo global (`qApp->setStyleSheet`) con `OvitoStyle` como QProxyStyle: ¿hay riesgo de regresiones visuales en los rollouts y spinners heredados?
4. Que `automaticallyEnableDarkMode()` devuelva false deja inerte la opción de modo oscuro automático de Windows en `GeneralSettingsPage`. ¿Se oculta?

**Abierto:** iconos y logo de Kink; URLs y textos "OVITO Pro" en la UI; chequeo de actualizaciones contra ovito.org; ejecutable `kink` + empaquetado y CI; README con atribución; revisión de datos publicables.

## Ronda 2 · centroide de línea ponderado por arco · 5 de diciembre de 2026

**Claude.** Primero se commiteó en `feature/ptm-dxa` el trabajo pendiente, en ocho unidades (`a953cde46`…`fc95a1348`). Después se hizo la prueba del centroide.

**Reproducción del fallo (RED).** `LineCentroidTest` en [test_known_answer_matrix.py](dislocation_tracking/scripts/test_known_answer_matrix.py) arma un `.ca` con período 40 Å y vértices (18,20,0), (22,20,20), (18,20,40). En los frames pares la línea se abre en A y en los impares en B. Un frame de cada cuatro subdivide asimétricamente un tramo (puntos en 0,1/0,2/0,3), uno de cada tres repite un vértice, y hay un segmento extra de longitud cero. Con el binario anterior, el primer frame que discrepa es el 0: x = 19,3333 frente a 20. La serie de x transversal es 19,33 / 20,67 / 19,07 / 19,73, y se repite. La rapidez ajustada da 0,0150 Å/ps en reposo y 1,9850 Å/ps en traslación (verdad 2).

**Corrección (GREEN).** `DislocationTrackingModificationNode::lineCentroid` calcula la suma de los puntos medios de los tramos ponderados por su longitud, dividida por la longitud total. Si la longitud total es cero, usa el promedio de los puntos. La comparten el descriptor de seguimiento y el CSV de asignaciones del barrido. En el sintético: un único ID en los 20 frames, centroide analítico con tolerancia 1e-4 Å, reposo < 0,005 Å/ps, traslación 2,000 ± 0,005 Å/ps y pendiente con signo correcta en el CSV. El punto de longitud cero se exporta en (5,5,5). `test_known_answer_matrix.py`: 9/9. ctest: 28/28.

**Efecto con DXA** (RMSD 0,10, semillas de la ronda 1, `--jobs 1 --threads 4`). [Resultados](dislocation_tracking/results/known_matrix/0e16929d258d3a3c)

| Control | Error máx. antes → después (Å/ps) | Tolerancia | Identidades |
|---|---:|---:|---|
| noise0 | 0,02381 → 0,00830 | 0,02 | 4 → 4, aprueba |
| base | 0,02576 → 0,01483 | 0,02 | 4 → 4, aprueba |
| dir_z | 0,04264 → 0,01875 | 0,01 | 4 → 4, sigue fuera |
| glide0.5_cna | 0,00215 → 0,00274 | 0,02 | 2 → 2, aprueba |

En los 32 casos pasan 8, frente a 5 de la ronda 1. Ganan `base`, `noise0`, `xy30` y `v3`; en `v3` se recupera la cuarta identidad, con un error que baja de 1,247 a 0,014 Å/ps. Pierde `seed4`: su partial1 da 2,0246 frente al límite de 2,02, cuando antes daba 2,0101. De los 30 casos con error medible en ambas rondas, 21 mejoran y 9 empeoran. Los nueve que empeoran tienen ruido σ ≥ 0,05 Å y cambios de entre 0,001 y 0,014 Å/ps. Al quitar el sesgo de muestreo queda un residuo de ~0,015–0,03 Å/ps con σ = 0,05 Å, que atribuyo a la rugosidad de la línea DXA y no al centroide. La tolerancia del 1 % queda en el mismo orden que ese residuo. Los casos cortos (N6–N20), el ruido alto y `v5` siguen lejos del criterio, por los mismos motivos que en la ronda 1.

**Fallo intermitente.** `glide0.1` murió con SIGSEGV en la primera pasada **corriendo solo** (`--jobs 1`), así que el fallo no requiere procesos solapados. Al reintentar terminó sin error: 1 track, 0,00043 Å/ps, fuera de criterio como en la ronda 1 porque con PTM 0,1 se pierde la línea móvil. El directorio del intento fallido quedó en `data/known_matrix/0e16929d258d3a3c/glide0.1/attempt-8drlrjk2`.

**Tolerancia por semillas (decisión de Santi: seguir la recomendación de Claude).** El error por track en las 5 semillas del caso base (20 tracks; σ = 0,05 Å, 60 frames, dt = 0,1 ps) tiene un desvío estándar de 0,0135 Å/ps y una media de +0,0068 Å/ps. Ese sesgo está a 2,2 errores estándar de cero y queda abierto. La tolerancia pasa a ser el máximo entre el 1 % de la verdad, 0,01 Å/ps y 3 × 0,0135 Å/ps. El término de dispersión se escala como el error estándar de una pendiente de mínimos cuadrados: lineal en σ y proporcional a 1/(dt·√(N(N²−1))). La escala lineal en σ es una hipótesis: sólo se midió la dispersión a σ = 0,05 Å. En los casos sin ruido rigen los pisos anteriores. Al reevaluar las salidas archivadas pasan 22 de 32 casos.

Hay que leer estos aprobados con cuidado:
- Las cinco semillas aprueban por construcción, porque ellas mismas calibran la tolerancia. La evidencia independiente son los otros siete casos con σ = 0,05 Å (`v0.01`, `v0.05`, `neg_x`, `dir_y`, `dir_z`, `xz45`, `cna`): todos quedan dentro de la tolerancia, con un error máximo de 0,024 Å/ps.
- En N6, N10 y N20 aprobar significa que el resultado es compatible con su propia incertidumbre. La incertidumbre llega a ±1,30, ±0,60 y ±0,21 Å/ps sobre una verdad de 2 Å/ps: son mediciones poco útiles.

Siguen fallando `v5`, ruido ≥ 0,15 Å y siete de los ocho glides. Los glides fallan por identidades o fragmentos, salvo `glide-0.5`, que excede 0,02 por 0,0015 Å/ps. Commits: `0e85b1245` (centroide) y `b4d141872` (tolerancia).

**Abierto.** Revisión de Codex (paso 4): reconstruir desde los vértices del `.ca` y contrastar `noise0` y `dir_z` track por track. Medir la dispersión entre semillas a σ = 0,10 Å para comprobar la escala lineal. Causa del SIGSEGV.

## Rebrand para abrir el repositorio · 5 de diciembre de 2026

Santi pidió una rama para quitar el rastro de OVITO y poder publicar el repositorio. Se acordó cambiar la marca respetando la licencia, sin borrar la atribución: GPL v3 y MIT exigen conservar los avisos de copyright, y el historial de git queda intacto. Se creó la rama `feature/rebrand` desde `feature/ptm-dxa` @ ef6b9f66f. El plan y el inventario de puntos de marca están en [rebrand.md](../odd/tasks/rebrand.md). `rea-main/`, `MultiSOM-main/`, `releases/` y el manual HTML de Pro nunca se commitearon (verificado con `git log --all`). Santi eligió el nombre **Kink**; los identificadores internos `ovito::`/`OVITO_*` se dejan.

**Unidad 1 (nombre visible y atribución).** Cambiaron el nombre de la app (`cmake/Version.cmake`), el nombre y la organización de Qt (sin dominio), la descripción de la CLI, el título de la ventana y el *About*, que ahora dice "Based on OVITO Basic © OVITO GmbH" y que Kink no está afiliado a OVITO GmbH. Los ajustes de la GUI se guardan ahora en `~/.config/Kink/`. **Pruebas:** build `-j4` correcto, ctest 28/28, `--version` imprime "Kink 3.14.1" y la cadena de atribución está en `Gui.so`. **Abierto:** el ejecutable sigue llamándose `ovito` (unidad 4); faltan iconos, las URLs y textos "OVITO Pro" de la UI, el chequeo de actualizaciones contra ovito.org, el README y la higiene de datos.

## Revisión de Claude y paquete Linux andy_version · 4 de diciembre de 2026

Santi pidió revisar la última implementación del modificador de amorfos y del tracking de dislocaciones, y compilar un zip de Linux llamado `andy_version` para Andy.

**Revisión.** En el código del tracker no se encontraron errores: la mediana para muestras pares, los NaN cuando no hay velocidades y la columna `measured_velocity_count` del barrido están bien. El cutoff RMSD de 0,1 en `StructureAnalysis.cpp` afecta a todo DXA con PTM, no sólo al tracker; es la decisión de Santi y sigue abierto su efecto en los otros tres casos de glide. En el clasificador de amorfos no se hallaron errores de lógica. Los radios de giro de una región que atraviesa toda la caja periódica no son un tamaño físico, como ya dice el encabezado. Esto también vale para la región del vidrio masivo en la tabla `amorphous-regions`.

**Hallazgo corregido.** `IdentifyAmorphousRegionsModifier` no tenía editor GUI. En la interfaz se abría el editor genérico, sin campos, y el modificador sólo podía correr con los valores por defecto. El self-test de editores aceptaba ese editor genérico. Ahora falla si un modificador listado tiene sólo el editor genérico (RED observado con el modificador de amorfos). Se agregó `IdentifyAmorphousRegionsModifierEditor`, con los seis parámetros, la opción de partículas seleccionadas, el color por tipo y la lista de estructuras (GREEN).

**Pruebas.** `build-release`: 28/28 ctest, incluido `ConstructSurfaceSelfTest`, que esta vez pasó. `test_known_answer_matrix.py`: 8 pruebas pasadas.

**Paquete.** `research/linux_build/build_portable_zip.sh build-release releases/linux-x64 andy_version` genera `releases/linux-x64/andy_version.zip` (123 MB). El paquete se lanza con `./ovito` e incluye Qt, ffmpeg, HDF5/NetCDF y las bibliotecas xcb utilitarias. Usa del sistema glibc ≥ 2.39, libstdc++ de GCC 13, OpenGL, X11 y las fuentes. Quedan fuera los plugins ML sin LibTorch. Se descomprimió el zip en otra carpeta y se corrieron los 28 self-tests con entorno limpio: todos pasaron. No se probó en otra máquina ni en un contenedor limpio. El `VERSION.txt` indica `ef6b9f66f + cambios sin commitear en src/`.

**Verificador independiente.** No encontró bloqueos. Se aplicaron sus avisos: se agregaron el backend TLS de Qt (https) y el plugin de composición de teclado (acentos con teclas muertas). El lanzador ahora fuerza xcb aunque el usuario tenga `QT_QPA_PLATFORM=wayland`. El LEEME dice 3.14.1, la versión que informa el binario. El script corre el self-test de editores GUI sobre el paquete y aborta si falla. Se rearmó el zip y el self-test pasó.

**Abierto.** Commitear el estado empaquetado para que la versión de Andy sea reproducible. Probar el zip en la máquina de Andy.

## Próximo paso con Claude · prueba del centroide de línea

**Pregunta para la ronda 2.** ¿Cuánta deriva transversal aparente introduce el promedio de vértices cuando DXA entrega la misma línea con otro punto de apertura o con más puntos en uno de sus tramos? Claude toma la prueba y la implementación. Codex revisa la geometría y reproduce los resultados. El punto de partida es el evaluador corregido, con 5 casos aprobados de 32. [Resumen de referencia](dislocation_tracking/results/round1_reassessment/summary.csv)

1. **Claude · reproducir antes de editar C++.** Crear un `.ca` determinista con la rutina `write_frame` que ya usan las pruebas batch. Ejemplo con período de 40 Å en z y tres vértices desenrollados: (18, 20, 0), (22, 20, 20), (18, 20, 40). Los dos tramos tienen su punto medio en x = 20, y = 20, por lo que el centroide transversal exacto es (20, 20). Durante 20 frames de 0,1 ps, cambiar el vértice de apertura y subdividir un tramo de forma asimétrica con puntos colineales. Al ciclar los vértices, continuar en la siguiente imagen periódica. Incluir una serie quieta y otra trasladada +0,2 Å/frame en x. Guardar el primer frame que discrepe, el centroide exportado y la rapidez ajustada con el binario actual. [Prueba batch existente](dislocation_tracking/scripts/test_known_answer_matrix.py)
2. **Claude · corregir y comprobar.** Calcular el centroide como la suma de los puntos medios de cada tramo ponderados por su longitud, dividida por la longitud total. Usar los tramos consecutivos de la polilínea desenrollada. Compartir el cálculo entre el descriptor de seguimiento y el CSV de asignaciones. Cubrir vértices repetidos y longitud total cero. En el sintético se espera un único ID en los 20 frames, el centroide transversal analítico en cada frame (tolerancia propuesta de 0,0001 Å), rapidez inferior a 0,005 Å/ps en reposo y 2,000 ± 0,005 Å/ps en traslación. Comprobar también la pendiente con signo desde el CSV. Registrar la prueba que falló antes y pasó después.
3. **Claude · medir el efecto con DXA.** Correr primero `noise0`, `dir_z`, `base` y `glide0.5_cna` con `--jobs 1 --threads 4`. Mantener RMSD 0,10 y las semillas de la ronda 1. Comparar por identidad el error absoluto y la cobertura antes/después. En `noise0` el máximo de referencia es 0,02381 Å/ps y en `dir_z` la mayor rapidez espuria es 0,04264 Å/ps. Si el sintético pasa y los controles conservan las identidades, completar los 32 casos con la misma configuración. Si el error persiste en Au, cuantificarlo aunque el sintético pase. Registrar el manifiesto, los CSV, los abortos y cualquier cambio en los cinco casos que ya pasaban.
4. **Codex · revisión independiente.** Reconstruir desde los vértices del `.ca` la trayectoria transversal esperada, comparar con las asignaciones y ajustar su pendiente. Repetir `noise0` y `dir_z` en una salida independiente y contrastar track por track. Cerrar en esta mesa con dos resultados cuantitativos: el sesgo eliminado al remuestrear la geometría fija y el error residual al reconstruirla con DXA. [Plan técnico](../odd/tasks/dislocation-velocity.md)


## Corrección del evaluador y de las velocidades por frame · 4 de diciembre de 2026

**Codex.** Recompilé CrystalAnalysis con el cutoff de trabajo 0,10. El tracker exporta el número de tracks con velocidad medida. Cuando ese número es cero, la media, mediana y máxima quedan vacías en el CSV y valen NaN en los atributos. Una línea inmóvil con suficientes observaciones sigue dando cero medido. La mediana par promedia los valores centrales.

El driver asigna cada detección a la trayectoria transversal esperada aplicando periodicidad. Para el Au de esta matriz adopté 3 Å de tolerancia espacial y cuatro posiciones iniciales del frame relajado sin ruido. En glide se usan el centro de inserción impuesto y la compañera en el borde periódico. Si varios segmentos ocupan la misma posición, se da preferencia al track con más apariciones y se desempata por distancia. Un caso aprueba sólo con todos los frames, las identidades completas, cantidad exacta de tracks, cero altas y bajas y velocidades dentro de tolerancia. El CSV distingue datos ausentes, tracks incompletos y posiciones esperadas sin detección.

Cada ronda conserva los parámetros, las huellas del generador, del evaluador, de los insumos y de los binarios. El resultado y detalle de cada caso se guardan juntos mediante reemplazo atómico. Al reanudar se reconstruyen ambos CSV y se reintentan los errores de ejecución. Los casos terminados fuera de criterio quedan registrados y el comando devuelve código 1 si algún caso seleccionado falla.

**Reevaluación de la ronda 1.** Con las salidas archivadas pasaron 5, quedaron fuera 26 y se registró el aborto de DXA en noise0.20. En glide0.1_cna el track 2 es el móvil (0,39698 frente a 0,400 Å/ps), el 3 es el estático y los dos fragmentos superpuestos en el frame 33 quedan sin asignar. [Resumen reevaluado](dislocation_tracking/results/round1_reassessment/summary.csv) · [Detalle por track](dislocation_tracking/results/round1_reassessment/tracks.csv)

**Controles nuevos.** En v5 hubo 238 tracks sin ajuste. Los 60 frames exportaron conteo cero y velocidades ausentes. En noise0.15 se conservaron cuatro identidades con tres tracks adicionales. En noise0.20 esta vez DXA completó los 60 frames, con 61 tracks, dos velocidades y cero identidades completas. En el ensayo preliminar hubo un SIGSEGV de OVITO al procesar noise0.15 con procesos solapados. El intento posterior terminó. La causa y su posible relación con los SIGABRT previos siguen abiertas. [Manifiesto y controles del binario recompilado](dislocation_tracking/results/known_matrix/a6722598c930ae17)

**Reproducción.** Desde la raíz, ejecutar `python3 research/dislocation_tracking/scripts/test_known_answer_matrix.py`. Pasaron ocho pruebas, incluidas las de reanudación, intercambio de IDs y exportación batch de redes sintéticas. También pasó `DislocationAnalysisSelfTest`. La siguiente prueba prevista aísla el centroide en una polilínea periódica con muestreo y punto de apertura variables, antes de repetir la matriz completa con DXA.


## Revisión independiente de Codex · velocidad de dislocaciones · 4 de diciembre de 2026

**La ronda queda revisada y la validación física sigue abierta.** De los 32 casos, 5 cumplen el criterio implementado, 26 terminan fuera de criterio y 1 aborta. Regeneré y ejecuté por separado `base`, `dir_z`, `N20` y `glide0.5_cna` con cuatro hilos y directorios nuevos. Las cuatro tablas por track coincidieron exactamente con las archivadas. [Matriz original](dislocation_tracking/results/known_answer_matrix.csv)

| Prioridad | Hallazgo reproducible | Corrección propuesta |
|---|---|---|
| Alta | En `v5` la rapidez impuesta es 50 Å/ps. Los 238 tracks carecen de ajuste, pero los 60 frames exportan media, mediana y máximo iguales a cero. Los atributos conservan el valor inicial cuando no hay velocidades válidas. | Exportar valor ausente y el número de velocidades medidas, también en los atributos que usa la interfaz. [Agregación](../src/ovito/crystalanalysis/modifier/tracking/DislocationTrackingModifier.cpp) |
| Alta | En tres glides CNA el primer track tiene velocidad indefinida. El mínimo por distancia a la rapidez impuesta selecciona ese fragmento y pone verdad cero al móvil largo. En `glide0.1_cna` ocurre con los IDs 0 y 2. Con velocidades finitas, elegir por cercanía al valor esperado también impide detectar un intercambio de identidades. | Asignar identidad por trayectoria espacial periódica frente a la posición impuesta y la compañera estática. Informar por separado ausencias, fragmentos y errores de tracks medibles. [Driver](dislocation_tracking/scripts/known_answer_matrix.py) · [Resultados por track](dislocation_tracking/results/known_answer_matrix_tracks.csv) |
| Alta | Al suministrar a `evaluate()` un único track a la velocidad impuesta durante los 60 frames, con conteo 1 y cero altas/bajas, aprueban tanto `base` (se esperan cuatro parciales) como `glide0.5_cna` (falta la compañera quieta). Tampoco comprueba los índices de frames ni las apariciones de cada track. | Exigir los objetos esperados, su cobertura temporal y el emparejamiento independiente por identidad. |
| Alta para repetir la matriz | La reanudación usa sólo el nombre. El comando de reproducción propuesto con `--only` ejecuta cero casos con los CSV existentes. Un cambio de binario, parámetros o criterio puede reutilizar resultados anteriores. Un aborto de OVITO omite la fila y el driver termina normalmente. El resumen se escribe antes que el detalle por track. | Usar una salida por ronda con identificación del binario y de los parámetros, registrar fallos y verificar la integridad de ambos CSV antes de saltear un caso. |
| Media | La mediana usa el elemento superior en muestras pares. En `glide0.5_cna` da 2,00057 Å/ps con dos velocidades de 0,00215 y 2,00057. La mediana convencional es 1,00136 Å/ps. | Promediar los dos elementos centrales para tamaños pares. |

**Correcciones a la lectura de la ronda.** A σ = 0,15 Å, los cuatro tracks principales aparecen en los 60 frames. Hay tres detecciones adicionales de un solo frame (10, 33 y 53). El mayor error de los cuatro tracks completos es 4,39 %. A 3 Å/frame ya se rompe una identidad entre los frames 7 y 8. A 1 Å/frame las cuatro llegan al final. Los valores intermedios quedan sin medir. Las cinco semillas de 60 frames apoyan un error máximo inferior al 3 % en el caso base ensayado. El mínimo necesario queda abierto entre los largos ensayados. La tabla compara módulos y por sí sola no prueba el signo. Al ajustar independientemente x desenrollada en los tracks móviles largos de CNA, las pendientes son +0,3970, +2,0006, +4,0227 y −2,0181 Å/ps para pasos +0,1, +0,5, +1 y −0,5 Å/frame. Sólo `glide0.5_cna` satisface el criterio completo de la ronda.

**Comparación controlada de RMSD.** Recompilé la unidad `StructureAnalysis.cpp` y reenlacé CrystalAnalysis con los mismos comandos y objetos del build, en dos prefijos temporales. La única diferencia en el fuente fue el literal del cutoff. Verifiqué la biblioteca cargada en cada proceso. La variante 0,10 coincide por SHA-256 con el plugin de trabajo. Se usó el dump de agosto, idéntico byte por byte al regenerado para `glide0.5_cna` (SHA-256 `c1c1f551d24c130a79b07404b1420a45d7908c04ceaaf895c875e3d5fa1d5cc4`). Ambos ensayos usaron FCC, PTM, cuatro hilos y 0,25 ps/frame.

| Cutoff PTM | Observación sobre el mismo dump, 2 Å/ps impuestos en x |
|---|---|
| 0,10 | Un único Shockley casi quieto, 0,01069 Å/ps, frames 0–41. |
| 0,12 | Tres tracks de 60 frames. El móvil da 1,99696 Å/ps, el Perfect 0,00094 y el Shockley 0,19780. Se reproducen las tres velocidades de agosto. |

El cambio de cutoff basta para recuperar el track móvil en este caso. En el Shockley extra, la pendiente en x es +0,00339 Å/ps y en y es −0,19778 Å/ps. Entre los frames 33 y 34 su centroide pasa de y = 50,005 a 48,024 Å. El ajuste lineal a este salto produce la rapidez aparente. Queda por identificar por qué DXA o el seguimiento cambia esa posición. [Asignaciones y velocidades de la prueba A/B](dislocation_tracking/results/known_glide_rmsd_review)

**Generador y centroide.** El dump patrón tiene inclinación xy de 0,000680 Å. El generador reenvuelve por componentes usando los límites exteriores, lo que introduce un pequeño error al cruzar una cara triclínica. Para extender la prueba a celdas inclinadas, conviene reenvolver en coordenadas fraccionarias. El mensaje del generador imprime la norma 3D, mientras que el driver compara la proyección perpendicular. Para el centroide, propongo primero una polilínea periódica fija con idéntica geometría, cambiando el muestreo y el punto de apertura. Evaluar el componente transversal y compartir el cálculo entre el tracker y la exportación de asignaciones. La prueba con polilínea aísla el sesgo de muestreo. La repetición con DXA mide cuánto error explica en las geometrías reconstruidas.


## Matriz de velocidad con respuesta conocida, primera ronda · 4 de diciembre de 2026

**Decisión de Santi.** El cutoff RMSD de PTM dentro de DXA queda en 0,1. El `build-release` vigente ya lo incluye: CrystalAnalysis.so es del 3 de diciembre y el cambio en el fuente, del 14 de noviembre. Santi pidió además no confiar en ningún resultado físico hasta medir muchas variaciones de un caso con respuesta conocida. El plan está en [odd/tasks/dislocation-velocity.md](../odd/tasks/dislocation-velocity.md).

**Qué se corrió.** Claude extendió `make_known_case.py translate` con desplazamientos en y y z. El driver [known_answer_matrix.py](dislocation_tracking/scripts/known_answer_matrix.py) genera cada caso, corre el tracker en batch, compara con la verdad y borra el dump, porque el disco está al 98 %. Se corrieron 32 casos: 24 de traslación rígida de los 4 parciales relajados (línea ‖ z) y 8 de glide sobre red fija con atomsk, con PTM y CNA. Cada frame tarda ~1 s. [Resumen por caso](dislocation_tracking/results/known_answer_matrix.csv) · [por track](dislocation_tracking/results/known_answer_matrix_tracks.csv).

**Resultados (traslación, 60 frames = 6 ps, σ = 0,05 Å, salvo el eje que varía).** El error se da por track frente a la verdad. 1 Å/ps = 100 m/s.

| Eje | Resultado |
|---|---|
| Semillas (5) y PTM vs CNA | Error de ±0,02 Å/ps por track (máximo 0,058), sesgo medio de +0,01 Å/ps. Con v = 2 Å/ps: 1–3 % |
| Velocidad | 0,1 Å/ps: hasta 24 % · 0,5: 8 % · 2: 1–3 % · 10: 0,26 %. **El error es absoluto (~2–5 m/s), no relativo** |
| Límite superior | 3 Å/frame: se corta un track (1 birth y 1 death, 4 %). 5 Å/frame: falla (234 births). El matching automático (10 % de Lz = 4 Å) pone el techo en ~3 Å de desplazamiento por frame |
| Duración | N = 6: 62 % · 10: 28 % · 20: 15 % · 60: 1–3 % · 150: 0,37 % |
| Ruido | σ = 0: 1,2 % · 0,05: 1,3 % · 0,10: 2,3 % · 0,15: los tracks se cortan (3 births) · 0,20: DXA falla en un frame («Adjacent cell face not found») y **aborta la corrida entera** |
| Dirección | −x, y y 30° en xy: ≤ 1,1 %. Traslación ‖ z (verdad 0): 0,006–0,043 Å/ps, es decir, el piso del estimador de \|v\|. 45° en xz: 1,6 % |

**Glide sobre red fija (núcleo de atomsk sin relajar).** Con **PTM y RMSD 0,1, DXA no detecta la línea móvil en ninguno de los 4 casos**. Sólo queda el parcial estático, a ~0 m/s. En agosto, con 0,12, el mismo caso dio 1,997 Å/ps frente a 2,0 de verdad. Con CNA, la línea móvil da 0,397/0,4, 2,0006/2, 4,023/4 y 2,018/2 Å/ps (≤ 0,9 %). Aparecen además fragmentos de un frame sin velocidad por parpadeo de DXA. La atribución a 0,1 es probable pero no está aislada: el arreglo de diamante del 26 de octubre también cambió DXA.

**Interpretación.** En la traslación el material se mueve rígidamente, de modo que DXA debería devolver la misma línea desplazada. Aun sin ruido (σ = 0), el centroide tiembla ~0,3–0,8 Å. Hipótesis de Claude, sin probar: el centroide es el promedio simple de los puntos de muestreo ([DislocationTrackingModifier.cpp:244](../src/ovito/crystalanalysis/modifier/tracking/DislocationTrackingModifier.cpp)). En una línea cerrada por PBC, el punto duplicado del cierre y el espaciado no uniforme del suavizado dependen del origen de desenrollado, que se corre en cada frame. Un centroide ponderado por longitud de arco eliminaría esa dependencia.

**Infraestructura.** Dos corridas (seed4 y cna) abortaron con SIGABRT, sin mensaje, mientras corrían 3 procesos en paralelo. Repetidas solas pasaron, y no se reprodujo en 6 corridas paralelas adicionales. No hay core dump. Queda abierto.

**Próximos pasos propuestos.**
1. Probar el centroide ponderado por arco con test-first. RED: un ctest con un `.ca` sintético de línea ondulada cerrada por PBC, con origen de desenrollado variable y velocidad conocida. Criterio: la traslación ‖ z debe dar < 0,005 Å/ps y el piso de σ = 0 debe bajar. Repetir la matriz.
2. Aislar el efecto de RMSD 0,1 en glide: compilar sólo CrystalAnalysis con 0,12 (`-j4`) y repetir los 4 casos glide de PTM.
3. Que un frame donde falle DXA no aborte la corrida entera, sino que se registre como hueco y lo cubra el puenteo.
4. Agregar el error estándar de la pendiente por track en `tracks.csv`, para que cada velocidad lleve su incertidumbre.

**Para Codex.** (a) Reproducir 3 o 4 filas de la tabla con el driver (`--only base dir_z N20 glide0.5_cna`) y comparar. (b) Revisar el cambio de `make_known_case.py` y el criterio de `evaluate()` en el driver. (c) Opinar sobre la hipótesis del centroide antes de que se implemente el paso 1.

**Decisión para Santi.** Con 0,1, PTM-DXA pierde un núcleo sin relajar que CNA y PTM con 0,12 sí veían. Los núcleos relajados de la traslación se ven bien con 0,1. ¿Se aísla primero la causa (paso 2) o se mantiene 0,1 y la matriz de glide se corre con CNA?

## Retoma del seguimiento de dislocaciones · velocidad por dislocación · 4 de diciembre de 2026

Santi pidió retomar el `DislocationTrackingModifier`, frenado desde agosto, con el objetivo de medir velocidades de dislocación. Codex revisará cada avance. Para retomar, consultar el [reporte técnico](dislocation_tracking/README.md), en particular §5 (validación), §5b (régimen denso) y §6 (pendientes).

**Dónde quedó.** El código vive en `src/ovito/crystalanalysis/modifier/tracking/` y se commiteó por última vez en 2f834a919 (23 de octubre). La velocidad se define como la pendiente por mínimos cuadrados del centroide desenrollado de cada track, proyectada perpendicular a la línea. El 11 de agosto se validó en tres niveles. Los dos casos de respuesta conocida con 200 m/s impuestos dieron un error ≤ 0,17 % en `translate` y 0,15 % en `glide`. En el caso patrón de Au bajo corte, el tracker coincidió con una referencia independiente que usa DXA con CNA del módulo oficial, con error ≤ 4 % por parcial. Las redes `.ca` sintéticas dieron IDF1 de 0,958 con N = 400 y un error mediano de velocidad de 0,22 %. Los dumps y CSV de esas corridas siguen en `research/dislocation_tracking/data/calib_edge_Au/` y `data/dense_validation/`.

**Lo que cambió desde la validación** (verificado hoy en el árbol):

1. Hay un cambio sin commitear en [StructureAnalysis.cpp](../src/ovito/crystalanalysis/modifier/dxa/StructureAnalysis.cpp): el cutoff RMSD de PTM dentro de DXA bajó de 0,12 a 0,1. Las corridas de agosto usaron PTM con 0,12, porque `usePTM=true` es el valor por defecto del fork. Este cambio puede alterar qué átomos entran al núcleo y, con eso, las líneas que ve el tracker. Su autoría y su motivo no están registrados en esta mesa.
2. El arreglo DXA+PTM para diamante del 26 de octubre también es posterior a la validación.
3. El README todavía indica `build/`, que ya no existe. El binario vigente es `build-release/`, con CrystalAnalysis.so del 3 de diciembre.
4. No hay ningún ctest del tracker. `ctest -N` sólo lista `DislocationAnalysisSelfTest`. Una regresión en la velocidad pasaría sin que nada la detecte.

**Plan propuesto.** Cada paso se cierra con la reproducción independiente de Codex, registrada en esta mesa.

| Paso | Qué se hace | Criterio de cierre | Revisión de Codex |
|---|---|---|---|
| 0 | Decidir el cutoff RMSD de PTM en DXA (0,12 o 0,1) | Decisión de Santi registrada aquí | Opina con evidencia sobre ambos valores |
| 1 | Repetir `translate`, `glide` (PTM y CNA) y el caso patrón con el `build-release` actual | Mismo error ≤ 0,2 % en los casos conocidos y ≤ 4 % contra `ground_truth_velocity.py` | Repite los comandos por su cuenta y compara los CSV fila por fila |
| 2 | Agregar un ctest del tracker sobre un `.ca` sintético chico con velocidad impuesta (rápido, sin DXA) | El test falla si se ablaciona la proyección o la deriva, y pasa con el código completo | Revisa el diff y prueba que el test detecta la regresión |
| 3 | Medir velocidades en el sistema físico que elija Santi | Velocidad por dislocación con IC entre semillas, cierre de Orowan informado, estampa de ε̇, caja, método estructural y commit en cada CSV | Audita la definición de velocidad y el filtrado de tracks cortos (`minDriftSpan`) |
| 4 | Comprobar en régimen denso real que la proyección ⊥ no fusione líneas paralelas | IDF1 o tasa de fusiones con verdad de terreno sintética a densidad comparable a la del sistema real | Contrasta con `evaluate_mot.py` |

**Decisiones abiertas para Santi.**
- **Cutoff de PTM (paso 0).** Hay que elegir entre 0,12 y 0,1 antes de repetir las mediciones.
- **Sistema físico (paso 3).** Hay tres candidatos. El primero es la movilidad v(τ) a tensión constante, que el README deja pendiente y que en junio resultó inviable a ε̇ constante. El segundo es el exceso de ~20 % sobre Orowan del caso patrón, que se explica porque los dos parciales avanzan a ~200 y ~10 m/s. El tercero es un dataset del director.

**Pedido a Codex para la primera ronda.** Revisión independiente de `DislocationTrackingModifier.cpp` centrada en la velocidad. Los puntos son la deriva LSQ y la elección de `lineDir` (la aparición de mayor longitud), `minDriftSpan = max(5, nFrames/20)` (los tracks más cortos quedan vacíos) y el `reactionRadius` sin celda de simulación. Además, decir si el cambio del cutoff RMSD justifica repetir la validación entera o sólo el paso 1.

## Guía HTML del modificador · 4 de diciembre de 2026

Codex reunió la definición operativa, los controles de Au, los contraejemplos y las instrucciones de uso en la [guía de funcionamiento y validación](amorphous_detection/guia.html). Se comprobaron sus 14 enlaces, los totales de los controles negativos contra el CSV y el pase de AmorphousRegionsSelfTest. Sigue abierta la sensibilidad en inclusiones vítreas persistentes.

## Control de estabilidad del vidrio masivo · 4 de diciembre de 2026

Codex verificó el target Particles del build release al día y el pase de AmorphousRegionsSelfTest. Repitió las tres minimizaciones de in.calib sobre glass_T0 en la caja periódica original, conservando IDs, tipos y coordenadas del dump. Las tres terminaron por tolerancia de energía. En el análisis batch con los valores por defecto, los 16 384 IDs conservaron su etiqueta PTM. Un átomo cambió de clase en el modificador, de 11 087 a 11 086 amorfos. Entre los mismos 240 IDs centrales del piloto se conservaron las 239 etiquetas PTM Other y las 171 etiquetas amorfas. El contraste con las inclusiones apunta a la preparación de la interfaz. Queda por separar el efecto de la matriz del tratamiento de solapamientos. [Conteos por ID y población](amorphous_detection/results/glass_repeat_T0_control.csv).

## Piloto de inserción de vidrio · 4 de diciembre de 2026

Codex insertó esferas del mismo vidrio masivo de Au en el centro del FCC periódico. Se conservaron los sitios de matriz a distancia mayor que R y se descartaron los átomos del vidrio a menos de 2 Å de un sitio conservado. Con R = 20 Å se retiraron 203 de 1980 candidatos del vidrio. Con R = 26 Å se retiraron 378 de 4341. Los IDs de la matriz se conservan y los del vidrio llevan un desplazamiento de 16384. Ambas muestras completaron las tres minimizaciones de calibración por tolerancia de energía. R = 26 Å es un control de preparación adicional con el mismo centro y caja.

| R inicial | PTM Other, mismos 240 IDs centrales, montaje → relajación | FCC + HCP centrales tras relajar | Amorfos de origen vidrio, montaje → relajación | Amorfos de origen matriz, montaje → relajación |
|---|---:|---:|---:|---:|
| 20 Å | 239 → 77 | 100 + 63 | 754 → 0 | 15 → 0 |
| 26 Å | 239 → 48 | 153 + 39 | 2011 → 0 | 22 → 0 |

Los 240 IDs proceden de los primeros 10 Å del vidrio inicial. En la estructura final se calcularon por separado capas de centros de ancho 2 Å desde el centro de la caja, con todos los vecinos para g(r). La tabla informa la diferencia RMS frente a vidrio masivo y FCC perfecto entre 3,5 y 10 Å en intervalos de 0,25 Å. Como criterio operativo del piloto se buscaron capas contiguas desde el centro con al menos 90 % PTM Other y RMS menor frente al vidrio. Para la matriz se exigió al menos 95 % FCC y menor RMS frente al FCC en las capas ocupadas contiguas desde afuera. La matriz así definida comienza a 24 y 28 Å respectivamente. Para R = 20 Å ninguna capa central satisface ambos criterios. Para R = 26 Å los satisfacen únicamente dos átomos en los primeros 2 Å. Esta población es insuficiente para validar un volumen vítreo detectable. El perfil radial por sí solo sí se parece más al vidrio en parte del interior con orden FCC/HCP. El montaje inicial sirve para estudiar la respuesta del modificador a una interfaz sin relajar.

Con los parámetros por defecto la contaminación de matriz final fue cero y la cobertura de un núcleo vítreo persistente queda indeterminada. El tamaño mínimo y la sensibilidad siguen abiertos. Próximo control de preparación propuesto: relajar nuevamente el vidrio masivo de partida por el mismo protocolo y comparar por ID con el vidrio original para aislar el efecto de la interfaz y la pérdida de átomos.

[Perfil de 20 Å](amorphous_detection/results/insert_R20_T0_profile.png) · [Datos por capa](amorphous_detection/results/insert_R20_T0_profile.csv) · [Conteos antes y después](amorphous_detection/results/insert_R20_T0_stages.csv) · [Perfil de 26 Å](amorphous_detection/results/insert_R26_T0_profile.png) · [Datos por capa](amorphous_detection/results/insert_R26_T0_profile.csv) · [Conteos antes y después](amorphous_detection/results/insert_R26_T0_stages.csv)

Reproducción desde la raíz con el entorno de calibración:

```bash
set -e
base=research/amorphous_detection
sim=$base/simulations/calib_Au
data=$base/data/calib_Au
export QT_QPA_PLATFORM=offscreen OMP_NUM_THREADS=4
for rad in 20 26; do
    name=insert_R${rad}_T0
    python3 "$base/scripts/build_glass_insert.py" "$rad"
    lmp -sf omp -pk omp 4 -in "$sim/in.calib" -var case glass_insert -var run "$name" -var datadir "$data" -var simdir "$sim" -log "$data/$name.log" -screen none
    build-release/bin/ovito --nogui --nthreads 4 --amorphous-regions-run "$data/$name.data" --amorphous-regions-out "$data/${name}_initial_labels.csv"
    build-release/bin/ovito --nogui --nthreads 4 --amorphous-regions-run "$data/$name.dump" --amorphous-regions-out "$data/${name}_labels.csv"
    python3 "$base/scripts/profile_glass_insert.py" "$rad"
done
```

## Próximo ensayo propuesto · inclusión de vidrio en Au

3 de diciembre de 2026. Codex propone un piloto a 0 K con una esfera de radio inicial 20 Å recortada de `glass_T0` e insertada en la matriz FCC. Registrar IDs de origen y tratamiento de los solapamientos. Tras relajar, contrastar PTM y g(r) por distancia al centro con vidrio masivo y FCC, usando todos los vecinos. Delimitar el interior persistente, la interfaz ambigua y la matriz antes de consultar la salida del modificador. Si recristaliza o el contraste es inconcluyente, revisar la preparación.

Sobre el piloto validado, medir con los valores actuales la cobertura del interior, los átomos de matriz absorbidos y la extensión radial de la región. Si pierde interior, variar primero el mínimo de enlaces conectados y después, en un ensayo separado, la profundidad. Comparar con vidrio masivo, película y policristal. Exigir una mejora de cobertura frente al valor actual sin aumentar la incorporación de matriz ni generar regiones en los negativos de Au. Comprobar aparte los fallos conocidos de cúbico simple y bicapa. La serie por radios vendría después. Esta entrada documenta planificación, sin corridas nuevas.

## Sexta ronda · inclusiones de Au

Se completó la serie de ocho inclusiones el 3 de diciembre de 2026. Los radios de preparación a 0 K son 6, 8, 10, 12, 15 y 20 Å. Para R = 15 Å se añadieron los estados a 300 y 600 K. Cada caja contiene 16 384 átomos. Durante los 20 ps de calentamiento a 3000 K, LAMMPS integra sólo los átomos tipo 2 de la esfera inicial. La matriz vuelve a moverse durante la minimización posterior de todo el sistema. Los casos térmicos incluyen además 20 ps de NPT. El radio describe la selección inicial y la etiqueta tipo 2 sigue a cada átomo durante la evolución.

La evaluación usa los parámetros por defecto de OVITO. Para cada muestra se contrasta por ID el tipo inicial conservado en el dump con el tipo exportado. La recuperación se calcula como amorfos de tipo 2 / total de tipo 2. La precisión se calcula como amorfos de tipo 2 / total clasificado amorfo y queda indefinida si la predicción está vacía. Los conteos PTM Other se comparan sobre los mismos grupos.

| Radio inicial (Å) | T objetivo (K) | Átomos calentados | FCC según PTM | HCP | PTM Other | Profundidad máxima (saltos) |
|---:|---:|---:|---:|---:|---:|---:|
| 6 | 0 | 55 | 55 | 0 | 0 | 0 |
| 8 | 0 | 135 | 135 | 0 | 0 | 0 |
| 10 | 0 | 249 | 249 | 0 | 0 | 0 |
| 12 | 0 | 429 | 401 | 0 | 28 | 1 |
| 15 | 0 | 887 | 860 | 0 | 27 | 1 |
| 20 | 0 | 1985 | 1852 | 1 | 132 | 1 |
| 15 | 300 | 887 | 859 | 0 | 28 | 1 |
| 15 | 600 | 887 | 885 | 0 | 2 | 0 |

En los ocho casos se obtuvieron cero regiones amorfas y cero átomos de la matriz incorporados. La recuperación respecto del grupo calentado fue cero y la precisión quedó indefinida. Todos los átomos alcanzaron un sitio ordenado en cero o un salto. El núcleo exige tres, de modo que el tamaño mínimo de 50 átomos nunca intervino en esta serie. Los tamaños de los grupos coincidieron con el conteo geométrico de sitios FCC de las esferas iniciales. Una segunda evaluación reprodujo los conteos y las métricas.

Los snapshots finales muestran orden FCC predominante. El tipo 2 sólo acredita el historial de preparación. Estas ocho muestras no permiten establecer el radio mínimo detectable de una inclusión amorfa persistente. Para calibrar sensibilidad hace falta un control con un interior desordenado identificado después de la relajación, por ejemplo una inclusión construida a partir del vidrio, comprobada tras relajar la interfaz. Quedan dos controles negativos de dislocación a 300 y 600 K para completar el inventario de 27.

[Resultados por caso](amorphous_detection/results/au_inclusions_default_2026-12-03.csv) · [Evaluador](amorphous_detection/scripts/evaluate_inclusions.py). Para reproducir las métricas sobre los dumps existentes:

```bash
python3 research/amorphous_detection/scripts/evaluate_inclusions.py /tmp/au_inclusions.csv
```


## Quinta ronda · controles de orden y espesor

3 de diciembre de 2026. Codex reprodujo con el binario local los 17 resúmenes de Au y los CSV de auditoría y distribución radial del vidrio. Los tres archivos coincidieron byte por byte con los resultados registrados. Pasó `AmorphousRegionsSelfTest`. La comparación se hizo sobre los dumps existentes.

| Control geométrico | Parámetros | Resultado observado |
|---|---|---|
| Cristal cúbico simple periódico, 10 × 10 × 10 sitios, paso 2,8 Å, caja cúbica de 28 Å | Por defecto | Una región, 1000/1000 amorfos |
| El mismo cristal | Sólo cambia minConnectedBonds de 7 a 6 | 1000/1000 Surface |
| Bicapa cuadrada ordenada, 10 × 10 × 2 sitios, paso 2,8 Å en las tres direcciones, caja abierta | Por defecto | Una región, 200/200 amorfos |
| Cadena de 60 átomos con paso 3 Å, axial o paralela a (1,1,1), en caja abierta | Por defecto | 60/60 lineales en ambas orientaciones |

Para reproducir, escribir los sitios como un dump LAMMPS de tipo 1 con columnas id, type, x, y, z. Para los controles abiertos se usó una caja de 200 Å por lado con el primer sitio en (5,5,5) Å. Ejecutar el modo batch descrito abajo; para la comparación del cristal usar `--amorphous-regions-set minConnectedBonds=7,6`.

El cristal tiene seis enlaces conectados por sitio. Con siete exigidos, queda entero sin referencia ordenada y la profundidad vale −1. Con seis, todos pasan el criterio de orden, pero la coordinación queda por debajo del mínimo de diez para escapar de la etiqueta Surface. En la bicapa el enlace entre capas aporta extensión en la tercera dirección. Estos contraejemplos delimitan la transferencia de los parámetros de Au FCC a otras coordinaciones y el alcance de la prueba de espesor. La comparación con las ocho inclusiones y los dos snapshots térmicos de dislocación sigue pendiente. Queda abierta la decisión sobre el criterio físico de aceptación de una región.


## 3 de diciembre de 2026 · cuarta ronda · distribución radial del vidrio

Codex midió g(r) hasta 10 Å para cuatro grupos de centros, incluyendo como vecinos todos los átomos del snapshot salvo el propio centro. Se usaron distancias periódicas de mínima imagen, intervalos de 0,1 Å y normalización por número de centros, densidad total de cada snapshot y volumen exacto de la corona. El FCC de control usa el mismo cálculo. [Figura](amorphous_detection/results/glass_T0_rdf.png) · [Conteos dirigidos y g(r)](amorphous_detection/results/glass_T0_rdf.csv).

| Centros | Cantidad | Diferencia RMS en g(r) respecto del grupo amorfo, de 3,5 a 10 Å |
|---|---:|---:|
| Amorfo | 11 087 | 0 |
| Cristalino con coincidencia PTM | 170 | 0,138 |
| Cristalino con PTM Other | 2202 | 0,061 |
| Defecto puntual | 2925 | 0,016 |
| FCC perfecto | 16 384 | 2,569 |

La diferencia RMS pondera por igual los 65 intervalos. Es una descripción de este snapshot y depende del ancho de intervalo. Los 2202 centros tienen un máximo ancho en torno a 5,05 Å, desplazado respecto de los 4,75 Å del grupo amorfo, y comparten el máximo de 5,55 Å. Sus capas están ensanchadas y el promedio no permite identificar cristalitos individuales. Los defectos puntuales tienen un entorno radial medio muy parecido al amorfo incluso más allá del cutoff. Se mantienen los umbrales provisionales. Próximo ensayo propuesto: variar por separado el mínimo de enlaces conectados y la profundidad en vidrio, película y policristal, y medir el compromiso en las inclusiones cuando estén disponibles. Siguen abiertos la revisión independiente y los diez snapshots pendientes.

**Controles.** La suma de vecinos hasta 3,5 Å coincidió con la suma de coordinaciones de OVITO en cada grupo. En el FCC se recuperaron exactamente 12, 6, 24 y 12 vecinos por centro en las primeras cuatro capas. Al reutilizar el lector y el cruce por ID, el CSV de la auditoría anterior se reprodujo sin diferencias.

**Reproducción** desde la raíz, con NumPy, SciPy, pandas y Matplotlib instalados:

```bash
base=research/amorphous_detection
QT_QPA_PLATFORM=offscreen build-release/bin/ovito --nogui --nthreads 4 \
  --amorphous-regions-run "$base/data/calib_Au/glass_T0.dump" --amorphous-regions-out /tmp/mesa_rdf_labels.csv
python3 "$base/scripts/glass_rdf.py" "$base/data/calib_Au/glass_T0.dump" /tmp/mesa_rdf_labels.csv \
  "$base/data/calib_Au/perfect_T0.dump" /tmp/glass_T0_rdf.csv /tmp/glass_T0_rdf.png
```

## 3 de diciembre de 2026 · tercera ronda · auditoría del vidrio de Au

**Pregunta de esta ronda.** ¿Qué sabemos de los 5297 átomos que quedaron fuera de la región amorfa y qué comparación haría avanzar la decisión sobre los umbrales?

**Medición de Codex, pendiente de revisión por Claude.** Se repitió la clasificación por átomo con los parámetros por defecto de la segunda ronda. Se cruzaron los resultados con PTM por ID y se reconstruyeron los pares periódicos a 3,5 Å con SciPy. La coordinación coincidió con OVITO en los 16 384 átomos. [Script](amorphous_detection/scripts/audit_glass.py) · [Resultados](amorphous_detection/results/glass_T0_audit.csv)

| Grupo | Átomos | Coincidencias con plantilla PTM | Profundidad en saltos | Vecinos fuera de la región |
|---|---:|---:|---:|---:|
| Dentro de la región amorfa | 11 087 | 7 | 1–4 | 14,0 % |
| Fuera, clasificados cristalinos | 2372 | 170 | 0 | 61,3 % |
| Fuera, clasificados como defecto puntual | 2925 | 3 | 1–2 | 78,4 % |

De las 180 coincidencias PTM de toda la muestra, 173 están fuera. A la vez, 2202 de los 2372 átomos etiquetados como cristalinos quedan como Other en PTM. Esas etiquetas requieren inspección estructural. En este algoritmo «defecto puntual» incluye componentes compactos o pequeños y no identifica por sí solo una vacancia o un intersticial.

El conjunto exterior reúne el 32,33 % de los átomos. De los 62 883 enlaces contados desde sus átomos, 44 462 terminan también fuera (70,71 %). La exclusión se agrupa espacialmente. La expansión del núcleo ya favorece la continuidad espacial, así que este conteo por sí solo no identifica una fase.

**Reproducción desde la raíz del repositorio.** Se usó el árbol de trabajo local sobre `ef6b9f66f`, con el modificador en desarrollo. El SHA-256 del dump es `cf82769bf28da5b714b79a199da8e91588a1c5a857e8d9b7870492e55337eef1`. El segundo comando requiere NumPy, pandas y SciPy.

```bash
base=research/amorphous_detection
QT_QPA_PLATFORM=offscreen build-release/bin/ovito --nogui --nthreads 4 \
  --amorphous-regions-run "$base/data/calib_Au/glass_T0.dump" --amorphous-regions-out /tmp/mesa_glass_labels.csv
python3 "$base/scripts/audit_glass.py" "$base/data/calib_Au/glass_T0.dump" /tmp/mesa_glass_labels.csv > /tmp/mesa_glass_audit_check.csv
diff -u "$base/results/glass_T0_audit.csv" /tmp/mesa_glass_audit_check.csv
```

### Plan propuesto

1. **Auditoría independiente propuesta para Claude.** Reproducir el CSV y comprobar el cruce de IDs, la periodicidad y el denominador de los porcentajes. Registrar aquí cualquier discrepancia junto con el comando y el snapshot.
2. **Próximo análisis de Codex.** Calcular la distribución radial de vecinos alrededor de cuatro grupos de centros: amorfos, cristalinos con coincidencia PTM, cristalinos con PTM Other y defectos puntuales. Incluir todos los vecinos en cada curva, con idéntica normalización por densidad y número de centros. Comparar hasta 10 Å con el FCC perfecto de Au a 0 K y reportar el número de centros por grupo. La segunda y tercera capas permitirán evaluar cuánto orden persiste más allá de los enlaces usados por el clasificador.
3. **Decisión científica para Santi con ambas revisiones.** Si los cristalinos con PTM Other conservan capas similares al FCC, examinar su continuidad y orientación antes de denominarlos cristalitos. Si sus capas se parecen al interior desordenado, probar por separado la sensibilidad al mínimo de enlaces conectados y a la profundidad, contrastando cada cambio con película y policristal. Si las curvas se solapan, conservar la ambigüedad y pasar a las inclusiones etiquetadas. Seleccionar parámetros después de completar los 27 casos y revisar precisión y recall por radio.

Quedan pendientes los diez snapshots de la ronda anterior y el fallo independiente de superficie gaussiana. La comparación radial y la revisión de Claude quedan abiertas.

## Estado al 3 de diciembre de 2026 · segunda ronda

Santi autorizó avanzar con la prueba conjunta de cadena, monocapa y vidrio. Codex implementó y verificó el cambio en la rama de trabajo. Para retomar, consultar el [plan técnico](../odd/tasks/amorphous-classifier.md) y los [conteos completos de los 17 snapshots de Au](amorphous_detection/results/au_default_2026-12-03.csv).

| Caso, con los mismos parámetros del modificador | Resultado |
|---|---|
| Cadena recta aislada de 60 átomos | 60 clasificados como defecto lineal, cero amorfos |
| Monocapa aislada inclinada de 80 átomos | 80 clasificados como defecto planar, cero amorfos |
| Au masivo fundido a 3000 K durante 20 ps y minimizado, 16 384 átomos | Una región amorfa de 11 087 átomos (67,67 %). El resto se repartió entre 2372 cristalinos y 2925 defectos puntuales |
| 16 negativos de Au (FCC, película, policristal, vacancias y poro a 0/300/600 K, dislocación a 0 K) | Cero etiquetas amorfas en 300 239 observaciones atómicas |

El núcleo exige profundidad y extensión local en tres direcciones. Codex adoptó provisionalmente 0,3 como cociente mínimo entre las extensiones RMS menor y mayor de los vectores a los vecinos. Se aplica al núcleo antes de expandir la región. En la esfera sintética atravesada por una lámina, cinco átomos pasaron de amorfos a defecto planar. La implementación independiente NumPy confirmó los conteos de C++ (312 amorfos, 196 planares).

El barrido exige ahora los 27 snapshots previstos antes de escribir el ranking. Informa precisión, recall y F1 por caso para el modificador y PTM. Ordena primero por la mayor tasa de falsos positivos en negativos y después por el F1 medio en positivos. Se verificaron el rechazo de una serie incompleta y las métricas para una inclusión, una detección omitida, un negativo y una muestra enteramente positiva.

**Verificación del build.** Pasaron 27 de 28 pruebas, incluido `AmorphousRegionsSelfTest`. Persiste el fallo de superficie gaussiana registrado en la primera ronda.

**Pendiente para Claude y Santi.** Examinar los 5297 átomos del material templado fuera de la región mediante una medida estructural independiente. La etiqueta de preparación tipo 2 abarca toda la muestra. El 67,67 % mide cobertura de ese grupo. Faltan diez snapshots (ocho esferas y la dislocación a 300/600 K) para seleccionar umbrales y medir precisión en la interfaz. El valor 0,3 sigue pendiente de calibración.

## Primera revisión · 3 de diciembre de 2026

Codex ejecutó las pruebas sobre el binario local de `build-release` en la rama `feature/ptm-dxa`, con el clasificador de amorfos en desarrollo. Las decisiones científicas quedan abiertas para Santi y la revisión independiente queda propuesta para Claude. Cada integrante puede agregar su evidencia y firmar su intervención en esta misma acta.

### 1. El clasificador acepta una cadena como región amorfa tridimensional

**Reproducido.** En una caja abierta de 200 × 30 × 30 Å, ubicar 60 átomos de tipo 1 en (5 + 3i, 15, 15) Å, con i de 0 a 59. Ejecutar `build-release/bin/ovito --nogui --amorphous-regions-run cadena.dump --amorphous-regions-summary cadena.csv`. Con los valores por defecto se obtiene una región de 60 átomos amorfos, profundidad máxima −1. Cada átomo tiene uno o dos vecinos.

En [el clasificador](../src/ovito/particles/modifier/analysis/amorphous/IdentifyAmorphousRegionsModifier.cpp), todo componente desconectado del cristal tiene profundidad −1. Sus átomos entran al núcleo y el tamaño mínimo de 50 basta para aceptar la región. La coordinación sólo interviene al etiquetar superficies cristalinas. Esto incumple el criterio de volumen 3D acordado en el [plan](../odd/tasks/amorphous-classifier.md).

**Decisión para Santi y Claude.** Evaluar un requisito de entorno tridimensional para el núcleo. Para cerrar el hallazgo, pedir tres resultados con los mismos parámetros: cadena y monocapa aisladas sin región amorfa, y vidrio denso aislado con detección. Así se protege el caso legítimo de un vidrio sin cristal vecino.

### 2. La calibración puede producir un ranking sin medir la sensibilidad

**Verificado en código y en el inventario local.** Hay 16 de los 27 snapshots previstos, todos negativos, aparte del ensayo de plateau. El [barrido](amorphous_detection/scripts/sweep_calib.py) toma los dumps presentes. Con sólo negativos, el agregado conserva las filas con recall ausente y las ordena por falsos positivos. Incluso con esferas presentes, el ranking usa el recall del interior y omite cuánto cristal circundante absorbió la predicción. El tipo 2 identifica a los átomos del grupo preparado para la fusión. Su estructura final puede cambiar durante la relajación.

**Criterio de cierre propuesto.** Contrastar el inventario con `run_calib_cases.py`, identificar los barridos parciales y reservar la elección de umbrales hasta disponer de positivos y negativos. Para cada esfera publicar el radio, el recall y la precisión TP/(TP+FP), indicando por separado los casos sin predicciones. Contrastar la etiqueta de preparación con una medida estructural independiente tras el temple.

### 3. Contraste con PTM sobre Au

Corrida batch con parámetros por defecto sobre los nueve snapshots indicados. Cada celda muestra átomos clasificados como amorfos por el modificador / átomos clasificados como Other por PTM.

| Caso | Átomos | 0 K | 300 K | 600 K |
|---|---:|---:|---:|---:|
| FCC perfecto | 16 384 | 0 / 0 | 0 / 0 | 0 / 26 |
| Película con superficie libre | 16 896 | 0 / 1 024 | 0 / 1 024 | 0 / 1 091 |
| Policristal | 28 832 | 0 / 9 985 | 0 / 10 923 | 0 / 13 546 |

En estos controles el clasificador evita atribuir volumen amorfo a superficies y bordes de grano. Queda por medir la recuperación de inclusiones reales y su tamaño mínimo detectable.

### 4. Volumen de poros con Construct surface mesh

**Reproducido dos veces.** Pasaron 27 de los 28 tests del build local. Falló `ConstructSurfaceSelfTest`, también al repetirlo solo con `QT_QPA_PLATFORM=offscreen ctest --test-dir build-release -R '^ConstructSurfaceSelfTest$' --output-on-failure`. En modo de densidad gaussiana, los controles de volumen de poro dieron 20,9373 y 19,2558 frente a un límite inferior de 79,2597. Al ampliar la caja abierta en z, el incremento de volumen vacío fue 10 243 frente a 10 653,7 esperados. Los controles análogos de alpha shape pasaron.

**Próxima revisión propuesta para Claude.** Reconciliar los parámetros del campo gaussiano y el volumen geométrico que presupone el [self-test](../src/ovito/particles/modifier/analysis/surface/ConstructSurfaceSelfTestService.cpp) antes de modificar el algoritmo o su tolerancia. La causa sigue abierta.

## Identidad visual Kink · 10 de diciembre de 2026

Codex reemplazó los iconos de ventana y los recursos ICO/ICNS por versiones de `kink_logo.png`, y actualizó textos de interfaz del agente y del menú. Se conservaron atribuciones, nombres internos y compatibilidad según el acuerdo de rebrand. Pendiente: auditar el resto de textos visibles, empaquetado y manual; verificar visualmente una compilación.

## 2026-12-10 — Renombrado OVITO → Kink (rama feature/kink-rename, worktree .worktrees/kink-rename)

- **Hecho:** script `research/rebrand/rename_to_kink.py` (idempotente) sobre src/, cmake/, doc/, CI; `src/ovito` → `src/kink`, `OVITO_*` → `KINK_*`, `.ovito` → `.kink`, binario `kink`. Logo nuevo (`kink_logo.png`) en iconos de ventana, .ico/.icns y docs. Entorno nuevo: `build/` (Ninja, Release, -j4).
- **Errores propios hallados y corregidos** (revisión propia + verifier): cabeceras de licencia "OVITO is free software" cambiadas; atribuciones falsas "Kink Basic distributed by OVITO GmbH"; variables `${OVITO_COPYRIGHT_NOTICE}` sin renombrar (el About quedaba con el aviso vacío en el binario); URLs upstream alteradas (`?ovito=`, matsci.org, pypi, docs.ovito.org); dos archivos vendorizados de ptm tocados (revertidos); directorio `src/ovito` vacío; lanzador de Windows apuntaba a `ovito.exe`.
- **Pruebas:** compila completo; ctest 29/29; `research/rebrand/test_rename_invariants.py build` pasa (observado en rojo antes del arreglo del aviso de copyright).
- **Abierto:** (1) sin commitear; (2) los cambios sin commitear de feature/ptm-dxa se copiaron al worktree: commitearlos allí y reaplicar el script tras el merge; (3) `UpdateNotificationDialog` sigue consultando ovito.org/appnews (anuncia versiones de OVITO a usuarios de Kink) y el texto de privacidad lo menciona; decidir si se elimina; (4) la doc del manual describe un paquete Python `kink` (`pip install kink`) que no existe; (5) las sesiones `.ovito` viejas no se abren; (6) no se probó el build de Windows/macOS ni la doc; (7) `research/` sin renombrar a propósito (usa el paquete pip `ovito`).

### 2026-12-10 (cierre) — rename unificado en feature/ptm-dxa
- Santi aprobó: eliminar el chequeo de actualizaciones (era código muerto bajo `#if 0` + texto de privacidad falso), quitar del manual el módulo Python/conda `kink` y unificar todo commiteado.
- Historial: `3b8382da9` logo, `77af03c78` Voronoi 2D, `59235718b` GUI/agente pendiente, `501305f71` docs, `648941c91` rename, `7bb5fe996` update-check, `0e035c47e` manual. `feature/ptm-dxa` avanzó por fast-forward; la rama `feature/kink-rename` y el worktree `.worktrees/kink-rename` quedan redundantes.
- Verificado en el worktree (mismo árbol): compila, ctest 29/29, `research/rebrand/test_rename_invariants.py build` OK. **No** se recompiló en el árbol principal; `build-release/` y `build-kink/` son de antes del rename y están obsoletos: usar un directorio nuevo.
- Abierto: Windows/macOS/doc sin compilar; las páginas de manual de funciones Pro-Python (python_script, etc.) siguen; sesiones `.ovito` viejas no se abren; nada pusheado.

### 2026-12-15 — Guía de CSaransh en español

Se agregó [la guía HTML local](vacancy_analysis/csaransh.html) con los dos parámetros, las seis casillas, sus valores iniciales y ejemplos de interpretación. Se verificaron automáticamente las ocho etiquetas contra el modificador y los destinos de navegación dentro del HTML. Pendiente de inspección visual en navegador.
