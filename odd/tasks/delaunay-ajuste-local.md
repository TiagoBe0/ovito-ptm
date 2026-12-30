# Delaunay con ajuste de red local

> **Próximo paso (30/12/2026):** llevar a Kink la elección automática de modo y el modo local de `delaunayvac` 0.3.1. Plan y casos de prueba en [delaunay-sba-modos.md](delaunay-sba-modos.md).

## Pedido

> «necesito que implementemos el metodo delaunay con ajuste local de lattice que estamos estudiando en Documents/ML-VAC. Probe el delaunay actual de este ovito pero da cualquier cosa.»
>
> «Planifiquemos bien la implementacion.»

## Estado al 29 de diciembre de 2026

El [modificador](../../src/kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.cpp) permite elegir entre el detector clásico y **Site Balance Analysis (SBA)**, nombre elegido por Santi el 29 de diciembre de 2026 para ML-VAC v4. La [guía](../../doc/manual/reference/pipelines/modifiers/delaunay_vacancy.rst) describe las opciones, dependencias y atributos. Las notas de diciembre sobre el ajuste local describen el modo clásico.

### Visualización local de SBA (v4) · 29 de diciembre de 2026

Abrir [ML-VAC-v4-BCC.kink](../../research/vacancy_analysis/datasets/ML-VAC-v4-BCC.kink) y seleccionar **Vacancy analysis (Delaunay)**. La escena guarda 1023 átomos de Fe BCC en una celda periódica de 8 × 8 × 8, con a₀ = 2,862 Å, desplazamientos sintéticos y una vacancia en el centro. No necesita un dump externo. Para abrirla desde la raíz del proyecto se puede usar

```bash
build-release/bin/kink research/vacancy_analysis/datasets/ML-VAC-v4-BCC.kink
```

En **SBA neighborhood**, apagar **Reciprocal bonds** para aislar las 14 direcciones naranjas que convergen en la vacancia verde. Volver a activarlo para ver en cian el árbol con el que se numeran los sitios. Encender **Atom–site assignments** para ver los sitios ajustados en violeta. Los desplazamientos conservan su escala. El radio es 1,5 a₀ en coordenadas corregidas. **Vacancy number** elige la fila de v4 en cada cuadro, desde 1. En batch se pueden evaluar las tres capas con `--delaunay-vacancy-overlay v4` junto con el método `v4` o `combined`. El archivo de sitios sigue conteniendo únicamente los resultados del detector.

### Revisión de v4

El [núcleo C++](../../src/kink/particles/modifier/analysis/vacancy/MLVacCrystal.cpp) implementa la numeración y el ajuste de ML-VAC `afafe0a9`. El [adaptador](../../src/kink/particles/modifier/analysis/vacancy/MLVacV4.cpp) convierte las coordenadas y publica la geometría directamente en Kink. El verificador usa Geogram y los cortes en Å de ML-VAC. El cálculo funciona sin intérprete, archivos temporales ni paquetes externos. El muestreo del factor de estructura usa una semilla fija. Si el vecino 64 pertenece a una capa equidistante, se considera la capa completa para comparar el ajuste rígido con el afín. El ajuste ponderado mantiene los 64 más próximos. El criterio de agrupación bajo deformación sigue `cascade_methods.py`. Para agrupar, Kink estima la escala de cada eje con los picos {200} de la propia muestra y transforma la celda y las vacancias al mismo sistema. La comparación entre detectores usa las posiciones ya restituidas al cuadro original.

**Error reproducido.** En la cascada Fe BCC `E01keV_N25/run_01` al estirar z un 30 %, Kink separaba cinco vacancias en cinco grupos. El corte de segundos vecinos se aplicaba en la caja estirada. Con la corrección hay un par y tres sitios aislados. En Ni FCC `E01keV_N20`, al comprimir `run_01` un 30 % quedan cuatro grupos para seis vacancias. Al estirar `run_16` un 30 % quedan seis grupos para ocho vacancias. El validador compara cada par de identificadores después de emparejar las posiciones por distancia periódica.

**Alcance de las 720 configuraciones.** Con las vacancias archivadas y las dimensiones conocidas de la caja, la diferencia de agrupación respecto de la caja sin deformar afectaba a 53 casos de Fe en tracción, 18 de Ni en tracción y 51 de Ni en compresión. Al pasar a la escala de equilibrio se anula en los 720 casos. Esta comprobación geométrica no vuelve a estimar los picos ni a ejecutar el detector. El ensayo desde los átomos sí lo hace en las tres cascadas anteriores y ocho cuadros de onda.

**Robustez.** Kink comprueba el balance antes de publicar los sitios y conserva el resultado de v4 ante una excepción del verificador. Las pruebas nativas incluyen corte estricto de 1,2 Å, emparejamiento uno a uno, celdas deformadas, átomo extra sin vacancias, combinaciones de capas y renderizado.

### Reproducción en Linux

Desde la raíz del repositorio, con la compilación ya configurada, ejecutar

```bash
cmake --build build-release -j3
ctest --test-dir build-release --output-on-failure
env PATH=/nonexistent build-release/bin/kink --nogui --delaunay-vacancy-selftest --delaunay-vacancy-method combined --delaunay-vacancy-overlay v4 research/vacancy_analysis/datasets/ML-VAC-v4-BCC.kink
```

La prueba de compatibilidad admite una escena clásica como argumento posicional sin evaluar sus fuentes. La comparación externa requiere el proyecto vecino ML-VAC y un entorno con NumPy y SciPy para leer los archivos históricos. El programa de validación ejecuta Kink con una ruta de búsqueda vacía de programas.

```bash
build-release/bin/kink --nogui --delaunay-vacancy-selftest --delaunay-vacancy-method combined ../ML-VAC/ovito_0a30strain_delaunay.kink
"$HOME/miniconda3/bin/python3" -B research/vacancy_analysis/scripts/validate_ml_vac_v4.py --audit-archive
```

## Hallazgos iniciales

- Referencia: `ML-VAC/software/mlvac/detector.py` (`void_centers`, `local_lattice`, `detect`) y sus pruebas en `test_detector.py`.
- Kink: `src/kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.cpp` y `DelaunayVacancySelfTestService.cpp`.
- Los dos detectores comparten la idea y casi todos los parámetros de Fe BCC: umbral de radio Delaunay entre el mayor hueco intersticial y d1NN; agrupación de centros; traslación local iterativa de red; búsqueda de sitios vacíos cerca del grupo; supresión de duplicados.
- Las pruebas C++ actuales cubren cristales BCC/FCC perfectos y vacancias sintéticas aisladas y en clúster, pero no fijan paridad con ML-VAC, ruido térmico amplio, relajación/desplazamiento fuerte, límites periódicos ni los casos reales donde se reportó el mal resultado.
- Hay diferencias concretas que deben resolverse o justificarse: ML-VAC usa `LINK=0.5 Å`, `R_LOC=6 Å`, `R_NMS=2 Å`, `R_SITE=a0+0.45 Å` y agrupa alrededor del punto medio de cada grupo; Kink expresa algunos como fracciones de `a0` (`LINK_EXTRA=0.175*a0`, `LOCAL_RADIUS=2.1*a0`, `NMS_RADIUS=0.7*a0`, `SITE_RADIUS=1.157*a0`) y recoge átomos dentro de la unión de esferas alrededor de los centros. Coinciden aproximadamente para Fe BCC con a0=2.862 Å, pero no son invariantes entre redes/parámetros.
- El refinamiento local de Kink es opcional y el modificador puede emitir centros de huecos como si fueran sitios cuando está apagado. La interfaz y atributos de salida deben dejar clara la diferencia entre huecos Delaunay y vacancias estimadas.

## Plan propuesto

### 1. Reproducir y localizar la divergencia

1. Obtener el input exacto, estructura, a0, temperatura/relajación, periodicidad y configuración usados cuando «da cualquier cosa»; registrar conteos y posiciones observadas.
2. Ejecutar sobre el mismo snapshot la referencia ML-VAC y Kink con idénticos lattice/a0 y comparar por etapas: centros/radios Delaunay, centros tras NMS, grupos, traslación local, sitios candidatos y resultado final. Guardar salidas de diagnóstico en un directorio nuevo dentro del proyecto, sin sobrescribir datos.
3. Inspeccionar específicamente la construcción de imágenes periódicas/ghost layer de `DelaunayTessellation::generateTessellation`, el filtrado de centros primarios y la métrica de distancia de caja triclinica. Confirmar que el límite de tessellation alcanza para el radio de circunsfera admitido.
4. Clasificar cada diferencia como error geométrico, diferencia intencional de parámetro, dominio no soportado o falta de información de estructura.

### 2. Fijar el contrato del método

El resultado primario será una posición por sitio de red vacío, no por tetraedro hueco. Para cada snapshot:

1. Estimar o tomar explícitamente a0 y la red (BCC/FCC).
2. Encontrar huecos Delaunay con radio mayor que el umbral geométrico documentado.
3. Agrupar huecos próximos con distancia periódica.
4. Ajustar la traslación de la red local a los átomos cercanos mediante residuales de la base y refinamiento iterativo.
5. Generar los sitios de red próximos al grupo; marcar ocupación con una regla explícita para asignación uno-a-uno/átomos desplazados; emitir los vacíos.
6. Fusionar duplicados entre grupos y asignar clusters de vacancias.

Especificar unidades absolutas vs. relativas a a0, tratamiento de celdas ortogonales/triclinicas, PBC, tamaños mínimos, superficies libres, aleaciones y configuraciones que deben producir warning/error.

### 3. Alinear implementación y parámetros

- Usar ML-VAC como referencia numérica y portar la misma semántica, no sólo valores que coinciden en Fe BCC.
- Hacer explícita la escala y el significado de cada parámetro. Decidir si los radios físicos de ML-VAC se convierten en propiedades de UI o se derivan de a0; no mezclar ambos enfoques silenciosamente.
- Alinear agrupación (punto medio más radio del grupo vs. unión de esferas), selección de átomos, ocupación de sitios, reglas de desempate y NMS.
- Mantener la interfaz existente salvo que el análisis revele que induce resultados engañosos. Si se conserva `refineWithLocalLattice`, documentar que desactivarlo retorna void centers y no vacancias.
- Conservar cancelación, PBC y rendimiento del pipeline de Kink; no incorporar SciPy/Qhull Python como dependencia de producción.

### 4. Validar por capas

1. **Geometría conocida:** BCC y FCC perfectos (cero vacancias), vacancia aislada en interior y cerca del límite periódico, pares y clústeres compactos con posiciones/clusterización conocidas.
2. **Perturbaciones controladas:** desplazamientos térmicos reproducibles, strain homogéneo permitido, relajación alrededor de vacancia, átomo desplazado que tapa parcialmente un sitio y traslación/origen arbitrarios.
3. **Paridad:** fixture pequeño y no sensible de ML-VAC con resultados esperados; comparar sitio a sitio usando matching periódico con tolerancia física fijada antes de ver resultados. Comparar también centros intermedios para diagnosticar fallos.
4. **Regresión del input que falla:** usar exactamente el snapshot real de Santi y reportar precision/recall/conteo y distancias; contrastar con referencia ML-VAC y verdad independiente disponible (sitios vacíos conocidos/WS sólo cuando su supuesto sea válido).
5. **Dominio y escalabilidad:** superficies no periódicas, caja chica, caja triclínica, clusters grandes; definir qué se rechaza y medir memoria/tiempo en tamaño representativo.
6. Compilar y correr el self-test dedicado y el conjunto pertinente del proyecto después de los cambios; registrar comandos y resultados en la mesa directiva.

## Criterios para considerar implementado

- El caso real reportado deja de producir detecciones espurias o pérdidas fuera de la tolerancia acordada, comparado con la referencia y verdad disponible.
- Cero falsos positivos en los cristales perfectos de control y recuperación de sitios conocida en los casos sintéticos soportados.
- Paridad de etapas con ML-VAC dentro de tolerancia documentada para entradas comunes, o diferencias explicadas y cubiertas por casos de prueba.
- Inputs fuera del dominio declarado informan al usuario en vez de presentar un conteo como fiable.
- Pruebas y límites quedan documentados; ningún resultado se declara verificado sin salida de ejecución observada.

## Pendiente antes de codificar

- El snapshot exacto y la configuración con la que Santi vio resultados incorrectos; los casos estándar de 10 keV medidos abajo no reproducen el fallo.
- Revisar el helper de tessellation y comparar centros intermedios cuando llegue un caso que falle.
- Decidir con evidencia si la causa es la construcción de la triangulación, la traducción de lattice, el criterio de ocupación o el ajuste de parámetros.

## Medición inicial en cascadas de 10 keV

Snapshots del mismo sistema Fe BCC (N=50, a0=2.862 Å, 250 000 átomos, caja cúbica periódica de 143.0853 Å). Kink se ejecutó con `--delaunay-vacancy-lattice bcc --delaunay-vacancy-a0 2.862`; el refinamiento local está habilitado por defecto. El binario usado es del worktree `kink-rename` (commit `0e035c47e`); los dos archivos fuente del modificador y del batch coinciden byte a byte con los del árbol principal (commit `9bb1ffa2f`).

| Snapshot | Wigner–Seitz | ML-VAC Delaunay + red | Kink Delaunay + red |
|---|---:|---:|---:|
| `run_26/dump.quench`, step 35145 | 30 sitios WS vacíos; 29 pasan `dmin > a0/2` | 29 | 29 |
| `run_11/dump.quench`, step 35128 | 40 sitios WS vacíos; 39 pasan `dmin > a0/2` | 40 | 40 |

En run_26, los dos detectores tuvieron 29/29 aciertos frente a WS filtrado, sin FP/FN con matching periódico uno-a-uno a 1.2 Å. Distancia máxima a verdad: 0.2307 Å (ML-VAC), 0.3377 Å (Kink); diferencia Kink–ML-VAC máxima 0.2106 Å.

run_11 se eligió porque el benchmark previo lo marca como un caso con una detección extra respecto del WS filtrado. Los 40 candidatos de ambos métodos coinciden uno-a-uno con los 40 sitios WS sin filtro. Un único sitio se excluye de la verdad estricta porque su átomo más cercano está a 1.3359 Å (ML-VAC) o 1.4169 Å (Kink), ambos por debajo de a0/2 = 1.431 Å. Por tanto, se trata del corte de ocupación de WS, no de que Kink discrepe de ML-VAC: Kink y ML-VAC coinciden para los 40 sitios a 1.2 Å (máxima diferencia 0.2134 Å). No hay FN; frente a WS filtrado ambos cuentan 1 FP. Esto puede ser una vacancia parcialmente ocupada/desplazada; hace falta inspeccionar el entorno antes de llamarlo error del detector.

Comandos/salidas observados: ML-VAC MCP `count_vacancies` sobre ambos dumps; Kink batch `--delaunay-vacancy-run ... --delaunay-vacancy-out /tmp/kink_delaunay_run{26,11}.txt`; recálculo directo de WS sobre run_26 contra `equil_N50.data`. Las etiquetas existentes de run_11 provienen de `labels.py` con WS contra esa misma referencia. La primera inspección de la propiedad `Occupancy` en OVITO no contó correctamente sitios vacíos; el conteo correcto se hizo por `Site Index`, con 250 000 sitios de referencia y `bincount` de asignaciones.

**Conclusión provisional:** en estos dos snapshots de 10 keV Kink reproduce ML-VAC y localiza los vacíos de WS. La prueba no explica el reporte de «da cualquier cosa»; el siguiente dato útil es un archivo concreto y la configuración usada en la GUI. Si la pantalla mostraba las esferas/huecos Delaunay con `refineWithLocalLattice=false`, el propio modificador emite centros de huecos, que no son sitios de vacancia.

## Visualización del dual Delaunay

**Implementado en el árbol principal (sin commit).** El editor de `Vacancy analysis (Delaunay)` ahora incluye:

- `Show Delaunay tetrahedral mesh` (apagado por defecto): agrega una `SurfaceMesh` con una cara triangular por faceta única de los tetraedros primarios. Las caras con coordenadas periódicas se trasladan juntas a la imagen central.
- `Show empty-sphere centers` (apagado por defecto): agrega un segundo objeto `Particles`, separado del sistema y de los sitios de vacancia. Contiene los centros que superan el radio umbral del detector, tras suprimir duplicados cercanos; radio visual por defecto 0.25 unidades. La propiedad `Circumsphere Radius` conserva el radio real de cada esfera.
- Color naranja para los marcadores y subeditores para los estilos de malla/partículas. El radio de marcador es configurable.

Se dejan apagados por defecto para conservar el comportamiento de la escena y evitar el costo de una malla triangular extensa en sistemas grandes. La salida de sitios de vacancia sigue siendo la opción existente y reemplaza las partículas principales cuando está activa; para ver los átomos junto con la malla y los centros hay que desactivarla.

**Compilación observada:** `cmake --build .worktrees/kink-rename/build --target Kink -j4` terminó correctamente, recompilando `Particles` y `ParticlesGui` (24/24 pasos). `git diff --check` no informó problemas. No se ejecutaron tests ni se hizo una inspección visual en GUI. La malla en celdas periódicas se trasladó por cara a una imagen central, pero su continuidad/renderizado en un borde de celda aún requiere inspección visual.

## Auditoría de la malla y los centros · 10 de diciembre de 2026

El modificador calcula una triangulación de Geogram con átomos perturbados levemente e imágenes periódicas. Dibuja las caras de los tetraedros finitos primarios en una `SurfaceMesh`. Para los centros recorre todas las celdas finitas, conserva circuncentros dentro de la caja que superan el umbral de radio y aplica NMS espacial. Los marcadores conservan ese radio en `Circumsphere Radius`. El ajuste de red usa los candidatos anteriores a NMS, así que el overlay actual no permite reconstruir los grupos que recibe el ajuste.

### Hallazgos

1. **Caras periódicas duplicadas.** La clave de [la malla](../../src/kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.cpp#L400) usa los handles de Geogram. Una cara compartida por dos tetraedros puede aparecer con handles diferentes cuando cada tetraedro se ancla en una imagen periódica distinta. Se compara la clave antes de trasladar la cara. El traslado posterior puede superponer ambas copias. La salida almacena triángulos, sin incidencia que permita recuperar los tetraedros.
2. **El renderer puede rechazar una cara válida en la triangulación con imágenes.** [SurfaceMeshVis](../../src/kink/mesh/surface/SurfaceMeshVis.cpp#L638) vuelve a envolver cada vértice e infiere por componente qué aristas cruzan el borde. Si identifica una única arista que supera media celda, rechaza la malla. Contraejemplo en coordenadas reducidas sobre un eje: vértices en 0,1, 0,4 y 0,8 producen diferencias 0,3, 0,4 y −0,7. Trasladar la cara por una imagen entera no cambia ese resultado. También puede reinterpretar aristas largas cuando todas las diferencias envueltas quedan bajo media celda.
3. **Capas periódicas insuficientes pueden producir falsas esferas vacías.** [El cálculo](../../src/kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.cpp#L395) usa `2,1 × a0` para generar imágenes y acepta radios sin tope superior. Una esfera que se extiende fuera de la zona cubierta puede contener una imagen omitida. La misma incertidumbre afecta a los tetraedros usados para la malla. En celdas abiertas, el filtro descarta centros de ejes abiertos fuera de la caja y el diagnóstico advierte de candidatos espurios de superficie. Hay que definir un contrato específico para ese modo.
4. **La interfaz llama vacancias a los centros cuando se apaga el ajuste local.** El [retorno sin ajuste](../../src/kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.cpp#L482) copia los centros a `sites`. El estado, el atributo `vacancy_count` y el histograma siguen hablando de vacancias. Con ambos overlays activos y salida de sitios habilitada se dibujan los mismos centros dos veces. El tooltip de `a0` también se aparta del código, que toma la mediana de los promedios de la primera capa de vecinos.
5. **La visualización está acoplada a la calibración.** [El retorno temprano](../../src/kink/particles/modifier/analysis/vacancy/DelaunayVacancyModifier.cpp#L388) impide dibujar un tetraedro de cuatro partículas con `a0` automático, aunque sea geométricamente válido: el estimador requiere al menos 9 partículas para BCC o 13 para FCC. La UI ofrece dos controles de tamaño de marcador, pero el `Radius` explícito prevalece sobre `Standard radius` para valores positivos y [cero activa el radio por defecto](../../src/kink/particles/objects/ParticlesVis.cpp#L269).

### Evidencia y alcance

- `QT_QPA_PLATFORM=offscreen ctest --test-dir .worktrees/kink-rename/build -R '^DelaunayVacancySelfTest$' --output-on-failure` pasó. El test comprueba conteos, posiciones, clústeres y diagnóstico BCC/FCC, con ambas visualizaciones apagadas. También pasó `GuiEditorsParticlesSelfTest` con `QT_QPA_PLATFORM=offscreen`, que incluye la creación del editor de Delaunay. El test de editores no comprueba el dibujo de las caras ni de los marcadores.
- Contraprueba geométrica independiente con NumPy 2.2.1 y SciPy 1.17.0. Generar 32 posiciones con `np.random.default_rng(17).uniform(0, 1, (32, 3))`; extender la caja unitaria periódica por capas de 0,12 y 0,48; triangular las imágenes retenidas con `scipy.spatial.Delaunay`. Seleccionar tetraedros por el átomo de origen de menor índice, igual que Kink. Con capa 0,48, la deduplicación por handles dio 498 caras y la deduplicación por átomo e imagen relativa dio 425. Sobre las 498 caras, 88 activan el criterio de rechazo de `splitFace` en el primer paso aplicado a cada eje por separado. Con capa 0,12, 18 esferas con centro primario contenían un vecino que no estaba en la triangulación, según `cKDTree(positions, boxsize=1)`. Esta prueba caracteriza el algoritmo de selección, las claves y el supuesto de cobertura, con Qhull como triangulador.
- Falta ejercitar ambas salidas en el pipeline de Kink, inspeccionar bordes en el viewport y medir el costo en las cascadas de 250 000 átomos. Las muestras de Fe del benchmark anterior sólo validan conteo y posiciones finales en esos dos snapshots.

### Plan de corrección

1. **Separar los productos de análisis.** Conservar las posiciones de los átomos para inspección y definir salidas rotuladas para circuncentros geométricos, candidatos tras corte de radio y NMS, y sitios de red refinados. Mantener una vía compatible para quien consume la salida de reemplazo o el atributo legado. Actualizar estado, histograma y tooltips junto con el contrato. Usar un único control de tamaño visual e indicar qué conjunto muestra el overlay.
2. **Fijar la identidad periódica y respetar las imágenes.** Representar cada vértice por índice de átomo y desplazamiento entero de imagen. Canonicalizar cada cara bajo permutación y traslación periódica común. Preservar las imágenes relativas entre vértices, incluidas las de un mismo átomo en celdas pequeñas. Recortar copias de cada cara contra la celda primaria en coordenadas reducidas antes de renderizar. Evaluar `TriangleMesh` para caras explícitamente recortadas o `Lines` para una vista de aristas. Preservar la incidencia tetraedro–cara si se ofrece inspección por tetraedro.
3. **Fijar la cobertura de las esferas.** Separar el radio de ajuste de red del grosor de imágenes. Certificar si la esfera cae dentro del dominio extendido y verificar candidatos dudosos contra vecinos periódicos con una métrica válida en celdas triclínicas. Si se ofrece una malla completa, ampliar la capa o usar triangulación periódica hasta recuperar la conectividad necesaria. Verificar la estabilidad de caras y centros ante traslaciones, permutación de átomos y ampliación de capa en casos no degenerados. Documentar desempates en estructuras cosféricas y política para ejes abiertos.
4. **Probar salida y renderizado.** Usar un tetraedro en caja abierta con centro y radio analíticos. Añadir dos tetraedros que comparten cara, una cara que cruza el borde, una caja oblicua y pequeña, y un hueco artificial cuyo radio exige imágenes adicionales. Para BCC y FCC, repetir una vacancia trasladada de interior a borde. Afirmar unicidad de caras, radios y posiciones, invariancia de los sitios al alternar los toggles y coexistencia de átomos y marcadores. Ejercitar cambios de frame, caché interactiva y una escena guardada. Comprobar en el viewport borde, duplicados y picking, y medir tiempo y memoria con los dos overlays por separado.


### Primera corrección implementada

- La malla identifica cada vértice por su átomo y su imagen periódica. Deduplica caras después de normalizar el desplazamiento común de sus tres vértices y reutiliza los vértices que coinciden en la misma imagen de salida.
- Con ajuste local apagado, el estado y el histograma indican centros de huecos Delaunay. `DelaunayVacancy.void_count` informa el conteo y `DelaunayVacancy.vacancy_count` se publica sólo al activar el ajuste. La opción de reemplazo sigue permitiendo exportar los centros como partículas. Si se activa además su visualización, se aplica el estilo naranja a ese objeto de reemplazo.
- Se amplió el self-test para evaluar las salidas en Fe BCC y Cu FCC con una vacancia, tanto conservando los átomos como reemplazándolos. Se comprobaron conteos, etiquetas del histograma, propiedad `Circumsphere Radius`, ausencia de marcadores duplicados y unicidad de las 12 276 caras BCC y 10 380 FCC. Pasaron `DelaunayVacancySelfTest` y `GuiEditorsParticlesSelfTest` con `QT_QPA_PLATFORM=offscreen`.
- Quedan abiertos el recorte periódico en el renderer, la certificación de las circunsferas y la independencia de la malla respecto de la estimación de `a0`.


### Segunda corrección implementada

- La malla recorta cada faceta sobre las caras de la celda primaria en coordenadas reducidas y conserva las imágenes relativas. Los polígonos convexos resultantes llegan al conversor de visualización con un dominio sin envoltura adicional. El dominio de las partículas conserva su periodicidad. Con cuatro partículas en caja abierta y `a0` automático se muestran las cuatro caras y se conservan los átomos. El análisis informa que todavía falta `a0` para calcular el conteo.
- El radio de cada candidato se compara con la menor distancia perpendicular desde su centro hasta el límite exterior de la capa periódica. Si la esfera excede la cobertura, se descarta y se registra en `DelaunayVacancy.uncovered_circumsphere_count` y en el estado. El descarte es conservador y puede omitir huecos reales grandes. La conectividad de la malla sigue derivándose de la triangulación de la capa finita.
- El self-test verifica el mismo conversor de malla del viewport en BCC, FCC y cajas ortogonal y triclínica de 32 átomos. Una búsqueda independiente de imágenes confirmó el interior vacío de las 62 esferas ortogonales y 58 triclínicas mostradas. Se descartaron 72 y 64 candidatos fuera de cobertura, respectivamente. El tetraedro abierto devolvió centro (3, 3, 3) Å y radio √3 Å con `a0 = 1 Å`.
- Se repitieron los dos benchmarks de Fe BCC de 250 000 átomos con `--delaunay-vacancy-lattice bcc --delaunay-vacancy-a0 2.862`. Las salidas de run_26 y run_11 coincidieron byte por byte con las anteriores y conservaron 29 y 40 vacancias. El batch se ejecutó con las visualizaciones apagadas.
- El build incremental pasó. CTest pasó 28 de 29 pruebas, incluidos Delaunay y editores. Se reprodujeron las tres discrepancias de volumen gaussiano del fallo conocido de `ConstructSurfaceSelfTest`.
- Quedan por medir el consumo de memoria de la malla en las cascadas y comprobar el picking en el viewport. Para huecos grandes queda abierta la extensión adaptativa de la capa o una comprobación periódica que recupere candidatos descartados.

### Tercera corrección implementada · 11 de diciembre de 2026

- La triangulación arranca con una capa periódica de 2,1 × a0. Si quedan esferas de centro primario sin certificar, duplica el espesor y vuelve a triangular. La ampliación se limita al menor valor entre cuatro veces el espesor inicial y la mitad de la altura periódica más corta. La capa inicial se usa siempre aunque supere ese límite de ampliación. Cada intento libera su triangulación antes del siguiente. Los candidatos fuera de cobertura en el último intento se excluyen y conservan el diagnóstico. La malla se construye a partir de la última triangulación disponible. Este procedimiento puede omitir huecos en celdas muy delgadas o cuando la primera capa no llega a generar un candidato que motive la ampliación.
- En los controles de 32 átomos se mostraron 152 esferas en la caja ortogonal y 146 en la triclínica. De ellas, 91 y 89 excedían la cobertura inicial, respectivamente. La búsqueda independiente por enumeración de imágenes confirmó que todas estaban vacías. En ambos controles, ninguna esfera quedó sin certificar en la última capa.
- La malla expone `Delaunay Facet` en el estado del viewport al pasar el cursor. Los polígonos recortados de la misma faceta comparten identificador durante la evaluación. El self-test comprueba la correspondencia de cada triángulo renderizable con el identificador de su faceta. Una prueba temporal en la GUI, con OpenGL por software bajo Xephyr, obtuvo 779 aciertos de pantalla repartidos en 207 facetas distintas de la malla triclínica. La prueba interactiva mostró la malla aislada para evitar la oclusión por átomos y marcadores.
- Pasaron 28 de 29 pruebas de CTest, incluidas las de Delaunay y editores. Se reprodujeron las tres discrepancias conocidas de `ConstructSurfaceSelfTest` en modo gaussiano.

#### Costo de los overlays en Fe BCC

Una ejecución por modo y snapshot, con 250 000 átomos, cuatro hilos y a0 de 2,862 Å. El tiempo de evaluación incluye la lectura del frame y el pipeline. El pico RSS corresponde al proceso entero, con conversión a triángulos incluida para la malla. La medición no incluye la subida de geometría a la GPU ni los FPS del viewport.

| Snapshot | Visualización | Evaluación | Pico RSS | Geometría |
|---|---|---:|---:|---|
| run_26 | Apagada | 1,384 s | 253,8 MiB | — |
| run_26 | Centros | 1,361 s | 254,8 MiB | 29 marcadores |
| run_26 | Malla | 5,749 s | 955,9 MiB | 3 242 974 triángulos en 0,141 s de conversión |
| run_11 | Apagada | 1,431 s | 254,7 MiB | — |
| run_11 | Centros | 1,375 s | 254,8 MiB | 37 marcadores |
| run_11 | Malla | 5,139 s | 955,1 MiB | 3 241 624 triángulos en 0,132 s de conversión |

Las seis exportaciones coincidieron byte por byte con la referencia de 29 y 40 vacancias. En run_11, el ajuste de red devuelve más sitios que el overlay de centros geométricos (40 frente a 37).

Para reproducir desde la raíz con la compilación Kink y el snapshot correspondiente, omitir `--delaunay-vacancy-overlay` para la base o usar `centers` para los centros.

```bash
/usr/bin/time -f 'wall_seconds=%e peak_rss_kib=%M' env QT_QPA_PLATFORM=offscreen \
  .worktrees/kink-rename/build/bin/kink --nogui --nthreads 4 \
  --delaunay-vacancy-run "$snapshot" --delaunay-vacancy-lattice bcc \
  --delaunay-vacancy-a0 2.862 --delaunay-vacancy-out /tmp/delaunay-sites.txt \
  --delaunay-vacancy-overlay mesh
```

### Propiedades de Delaunay por átomo · 11 de diciembre de 2026

Desactivar **Replace atoms with detected sites** conserva el sistema y agrega siete propiedades escalares a cada átomo. Las propiedades quedan disponibles para inspección, coloreado, selección y exportación. Se generan con las visualizaciones apagadas o encendidas.

| Propiedad | Significado |
|---|---|
| `Delaunay Coordination` | Coordinación con el mismo corte de primera capa que usa el diagnóstico de red. Vale −1 si no se calculó. |
| `Delaunay Void Count` | Número de centros de huecos aceptados y fusionados dentro del entorno. |
| `Delaunay Void Distance` | Distancia al centro de hueco más cercano del entorno. |
| `Delaunay Void Radius` | Radio de la circunsfera correspondiente a ese centro. |
| `Delaunay Vacancy Count` | Número de sitios vacantes ajustados dentro del entorno. |
| `Delaunay Vacancy Distance` | Distancia al sitio vacante ajustado más cercano del entorno. |
| `Delaunay Vacancy Cluster` | Identificador del clúster de ese sitio vacante. Coincide con el identificador del sitio en la salida de reemplazo. |

El entorno usa el radio del ajuste local, 2,1 × a₀, publicado como `DelaunayVacancy.atom_neighborhood_radius`. Distancias y radios están en unidades de longitud de la simulación. La búsqueda respeta la periodicidad y cuenta cada sitio una vez por átomo. Cuando falta un hueco o una vacancia dentro del radio, la distancia es −1 y el conteo, el radio de hueco o el identificador de clúster asociado valen 0. Con el ajuste local apagado se siguen calculando los campos de huecos y los tres campos de vacancias toman los valores de ausencia. Por ejemplo, `DelaunayVacancyCount > 0` selecciona los átomos del entorno de sitios ajustados.

**Verificación.** En Fe BCC y Cu FCC se compararon las siete propiedades con un cálculo independiente por mínima imagen, tanto en cristales perfectos como con dos vacancias. La asignación cruzó el borde de la celda para 55 átomos BCC y 126 FCC. Se verificaron la evaluación interactiva y el modo sin ajuste. El exportador LAMMPS escribió las siete columnas y las 1022 filas de átomos del control BCC con vacancias. Las cascadas conservaron byte por byte las salidas de 29 y 40 vacancias en modo reemplazo. Pasaron 28 de 29 pruebas de CTest. Sigue abierto el fallo gaussiano de `ConstructSurfaceSelfTest`.

## Registro de sesiones

- 2026-12-10 (Codex): inspección inicial de ambos algoritmos y de la cobertura de pruebas. Kink ya contiene la etapa local; diferencias de parámetros/semántica aún requieren auditoría.
- 2026-12-10 (Codex): medidas en run_26 y run_11 de E10keV_N50, detalladas arriba. No se modificó el detector. El benchmark confirma un desacuerdo de definición para una vacancia marginal de run_11, compartido por ambos métodos.
- 2026-12-10 (Codex): se agregó visualización opcional de caras Delaunay y marcadores de centros circunscritos al modificador. Compila; falta validación visual/runtime y revisar continuidad periódica del mallado.
