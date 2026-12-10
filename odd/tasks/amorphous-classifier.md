# Modificador: amorfo vs. "Other"

## Pedido del usuario (textual)

2026-12-02:

> empecemos a planificar un nuevo modificador para diferenciar entre amorphous y others. ESto se critica mucho en los
> referatos , preguntan con que criterio decimos que esta amorfo  o muchos trabajos que consideran amorfo solo porq ptm dice
> others y eso esta muy mal. Ayudame a encontrar los criterios mas utiles para saber cuando una region de la muestra esta
> amorfa o no. Se que mis colegas usan la g(r) local ,pero podriamos convinar varias tecnicas

> dale continiemos como sugeris. QUiero que sea aplicable a un solo snapshot sin necesitar trayectorias ni otros dumps

Lo "sugerido" que se aceptó: definición operativa de 4 condiciones (en el snapshot único quedan 3), arrancar por enlaces
conectados ξ + morfología de la región, umbrales calibrados con casos de respuesta conocida, una columna por criterio en
la salida.

## Restricciones

- **Un solo snapshot.** Sin configuración de referencia, sin trayectoria ni otros dumps. Por eso no entra el criterio
  sólido frente a líquido (D²min, MSD); el modificador no distingue un líquido de un amorfo y la documentación lo tiene que
  decir.
- Determinista; no depende de PTM ni de CNA (el objetivo es justamente no usar "Other" como criterio).
- El modificador informa promedios espaciales q̄₄ y q̄₆. La clasificación usa ξ calculado con q₆ local. La sensibilidad a la temperatura se evalúa sobre snapshots.

## Definición operativa implementada

Con los parámetros por defecto, un átomo es ordenado si tiene al menos siete enlaces orientacionalmente conectados. En el grafo de vecinos a 3,5 Å se calcula la distancia mínima en saltos a uno de esos átomos. Un átomo desordenado puede iniciar una región si está a tres o más saltos, o si su componente carece de átomos ordenados. Debe tener al menos tres vecinos y superar el umbral 0,3 para el cociente de extensiones RMS mínima y máxima de sus vectores de enlace. Este criterio mide la geometría de la primera capa. Una bicapa ordenada también puede satisfacerlo.

## Features por átomo

Hallazgo: el fork **no** tiene Steinhardt. `BondOrderModifier` es orden de enlace químico (Pro), no q_l. Hay que
implementarlo.

| Feature | Definición | Para qué |
|---|---|---|
| N | vecinos dentro de r_c, fijado por el usuario | tamaño de la vecindad y etiqueta Surface |
| q4, q6 | Steinhardt sobre los N vecinos | base de q̄ y ξ |
| q̄4, q̄6 | Lechner & Dellago 2008: promedio de q_lm sobre el átomo y sus vecinos | robusto al ruido térmico; columnas para el paper |
| ξ | nº de vecinos j con Re(q̂6ᵢ·q̂6ⱼ*) > d_c (ten Wolde, Ruiz-Montero & Frenkel 1996; d_c = 0.5 por defecto, a calibrar) | criterio de orden |
| profundidad | BFS multi-fuente en el grafo de vecinos desde los átomos no desordenados | selección del núcleo |
| s̄ (opcional, fase 2) | entropía de pares de Piaggi & Parrinello; reusar el algoritmo de `CalculateLocalEntropyModifier` | la g(r) local que usan los colegas, como columna de respaldo |

## Clasificación

El núcleo crece hasta `minDepth` saltos por átomos desordenados. Cada componente conectado del conjunto alcanzado que reúne al menos `minRegionSize` átomos recibe la etiqueta Amorphous. Los componentes desordenados restantes reciben la etiqueta Linear, Planar o Point según su tamaño y radios de giro. Los átomos ordenados con coordinación inferior a `minCoordination` reciben la etiqueta Surface. En un cristal de coordinación baja esto puede ocurrir incluso en el interior periódico.

## Salidas

- Editor GUI `IdentifyAmorphousRegionsModifierEditor` (2026-12-04): seis parámetros, partículas seleccionadas, color por tipo y lista de estructuras. Lo cubre `GuiEditorsParticlesSelfTest`.

- Propiedades por partícula: `Coordination`, `q4`, `q6`, `Averaged q4`, `Averaged q6`, `Connected Bonds`, `Disorder Depth`,
  `Amorphous Region`, `Structure Type` = {Crystalline, Amorphous, Planar defect, Linear defect, Point defect, Surface}.
- Atributos: fracción amorfa, nº de regiones amorfas, tamaño de la mayor.
- DataTable por región: id, átomos, átomos de núcleo, profundidad máxima, radios principales de giro, q̄6 medio, ξ medio.
- (fase 2) g(r) y S(q) de cada región amorfa, para mostrar el halo sin picos de Bragg.

## Validación con casos de respuesta conocida (lo que justifica los umbrales ante referatos)

Primer material: Au FCC con el EAM que ya está en `research/dislocation_tracking/data/potentials/`.
Negativos (no puede aparecer Amorphous):
- FCC perfecto a 0 K y con ruido gaussiano equivalente a 300 K y 600 K, y snapshots NVT reales a esas T;
- vacancia aislada y cluster de vacancias; superficie libre;
- borde de grano Σ5 (y uno de ángulo alto general);
- dipolo de borde disociado (`calib_edge_Au`) y falla de apilamiento intrínseca.

Positivos:
- inherent structure del líquido (fundir, NVT a T > T_m, minimizar): amorfo por construcción;
- **esfera amorfa embebida**: fundir solo una esfera de radio R con el entorno fijo, templar y minimizar. Se conoce qué
  átomos están adentro, así que da precision/recall por átomo y prueba el borde de la región. Barrer R para obtener el
  tamaño mínimo detectable.

Métricas: tasa de falsos positivos en los negativos (objetivo ~0) y precision/recall en los positivos. Los umbrales
ξ_c, d_c, d_min y N_min salen de barrer sobre estos casos, no a ojo. Se hace la misma comparación contra
"PTM Other = amorfo" para mostrar cuantitativamente el error de ese criterio (figura para el paper).

Los scripts LAMMPS siguen la skill `lammp-simaf`. Lo versionado va en `research/amorphous_detection/` (docs, scripts,
simulations, results); los dumps van a `data/`.

## Unidades de trabajo

1. **Motor Steinhardt** (q_l, q̄_l, ξ) en `particles/modifier/analysis/amorphous/` + self-test ctest contra valores
   ideales: FCC q4 ≈ 0.191, q6 ≈ 0.575; HCP q4 ≈ 0.097, q6 ≈ 0.485; BCC con 8 vecinos q6 ≈ 0.629; icosaedro q4 = 0,
   q6 ≈ 0.663. Confirmar los valores en el test, no copiarlos de acá. ξ = N en cristal perfecto.
2. **Profundidad, regiones y clasificación** + ctest con geometrías sintéticas chicas (lámina desordenada de 2 capas →
   Planar; bloque desordenado → Amorphous).
3. **Casos de calibración** (LAMMPS) + script de barrido de umbrales + resultados/figura.
4. **Editor GUI**, colores de Structure Type y documentación (incluye la limitación líquido/amorfo).
5. **Fase 2 (opcional)**: g(r)/S(q) por región, s̄ como feature, fracción de caras pentagonales de Voronoi; luego un
   sistema covalente (Si o C) con anillos como evidencia positiva.

## Estado

- 2026-12-09. Batería de respuesta conocida en `research/amorphous_detection/tests/` (`make_cases.py` + `run_tests.py`): 25 PASS, 1 FAIL, 17 INFO. Cero falsos positivos en los negativos, incluido el ruido de hasta 0,50 Å. El FAIL es la esfera de vidrio embebida de R = 20 Å, con recall 0,42: el núcleo dilatado minDepth saltos deja como Point defect el vidrio contiguo cuando la inclusión tiene islas ordenadas. Detección mínima: R ≈ 10 Å, lámina ≈ 10 Å. [Acta](../../research/mesa-directiva.md#batería-de-pruebas-del-clasificador-amorfo--9-de-diciembre-de-2026).

- 2026-12-04. Publicada en el repositorio la [guía HTML en español](../../research/amorphous_detection/guia.html) con los criterios implementados, resultados de validación y límites de interpretación.

- 2026-12-04. Vidrio masivo re-relajado con tres minimizaciones. Los 240 IDs centrales conservaron las etiquetas PTM y del modificador. El contraste con las inclusiones centra la próxima prueba en la preparación de su interfaz. Build Particles al día y self-test aprobado. [Acta](../../research/mesa-directiva.md#control-de-estabilidad-del-vidrio-masivo--4-de-diciembre-de-2026).

- 2026-12-04. Piloto de vidrio insertado en Au completado a 20 y 26 Å. Tras relajar, 163 y 192 de los mismos 240 átomos centrales adquirieron orden FCC/HCP. Cero etiquetas amorfas finales. Sigue pendiente un control positivo embebido para calibrar cobertura. [Método, perfiles y tablas](../../research/mesa-directiva.md#piloto-de-inserción-de-vidrio--4-de-diciembre-de-2026).

- 2026-12-03, planificación. Próximo piloto propuesto a 0 K con una inclusión de vidrio de Au de radio inicial 20 Å. Verificar la estructura final por capas antes de usarla como referencia para sensibilidad y contaminación de matriz. [Protocolo y criterio de decisión](../../research/mesa-directiva.md#próximo-ensayo-propuesto--inclusión-de-vidrio-en-au).

- 2026-12-03, sexta ronda. Completadas las ocho inclusiones de Au. Cero regiones con los parámetros por defecto. La profundidad máxima fue de cero o un salto. Entre el 93,3 % y el 100 % de los átomos calentados presenta orden FCC en cada snapshot final. El radio mínimo detectable sigue abierto. Hay 25 de 27 casos disponibles. [Método y estado](../../research/mesa-directiva.md#sexta-ronda--inclusiones-de-au).

- 2026-12-03, quinta ronda. Reproducidos los 17 resúmenes de Au y los CSV de auditoría y distribución radial. Dos falsos positivos sintéticos con parámetros por defecto limitan la interpretación física de Amorphous. Ver [geometrías, conteos y alcance](../../research/mesa-directiva.md#quinta-ronda--controles-de-orden-y-espesor).

- 2026-12-03, cuarta ronda. La g(r) de los 2202 centros cristalinos con PTM Other presenta capas anchas y se aproxima a la del grupo amorfo (diferencia RMS de 0,061 entre 3,5 y 10 Å). Para los 2925 defectos puntuales la diferencia es 0,016. Se verificaron los conteos hasta el cutoff contra OVITO y las multiplicidades de las capas FCC. Próximo ensayo propuesto: sensibilidad por separado a enlaces conectados y profundidad, con controles de película y policristal. [Acta, figura, datos y reproducción](../../research/mesa-directiva.md).

- 2026-12-03, tercera ronda. Auditoría por ID del vidrio de Au con parámetros por defecto. Fuera de la región, PTM reconoce 170/2372 entre los clasificados cristalinos y 3/2925 entre los defectos puntuales. El 70,71 % de los vecinos de un átomo exterior también queda fuera (conteo ponderado por enlaces). El grafo periódico independiente reproduce las 16 384 coordinaciones. Próximo paso propuesto: distribución radial por grupo frente a FCC antes de variar los umbrales. [Acta con protocolo de reproducción y decisión pendiente](../../research/mesa-directiva.md) · [CSV auditable](../../research/amorphous_detection/results/glass_T0_audit.csv).

- 2026-12-03, segunda ronda de la mesa. Se añadió un criterio geométrico local para las semillas de la región. Con los vectores de enlace como filas de B, las extensiones RMS se obtienen de los autovalores de BᵀB divididos por el número de vecinos y tomando la raíz cuadrada. Se exige al menos tres vecinos y extensión menor/mayor > 0,3, además de la condición de profundidad. La cadena y la monocapa inclinada quedan como defectos lineal y planar, respectivamente. El vidrio de Au preparado con el protocolo de calibración da una región de 11 087/16 384. Los 16 negativos disponibles dan cero amorfos. El barrido completo exige los 27 casos y registra precisión, recall y F1. Conteos, limitaciones y revisión pendiente en el [acta de la mesa](../../research/mesa-directiva.md).

- 2026-12-02, unidad 1 hecha (sin commit): `IdentifyAmorphousRegionsModifier` calcula Coordination, q4, q6,
  Averaged q4/q6 y Connected Bonds; parámetros `cutoff` (3.5) y `connectionThreshold` (0.5). Test
  `AmorphousRegionsSelfTest` (125 comprobaciones: FCC, BCC 8 y 14 vecinos, SC, HCP, icosaedro, desplazados, sin vecinos, cutoff inválido) contra `research/amorphous_detection/scripts/steinhardt_reference.py`
  y la literatura. Primera señal: en el FCC muy desplazado, el q̄6 medio cae de 0.57 a 0.13 y ξ de 12 a ~1.

- 2026-12-02, unidad 2 hecha (sin commit): el modificador deriva de `StructureIdentificationModifier` (tipos Other,
  Crystalline, Amorphous, Planar/Linear/Point defect, Surface; tabla de conteos y colores estándar). Cambios de diseño
  frente al plan, medidos con el prototipo `amorphous_reference.py`:
  - el desorden se define sólo por ξ < 7; la coordinación ya no excluye átomos antes (el desorden sintético dejaba
    la mitad de un bloque amorfo con N < 10). "Surface" = átomo cristalino con N < 10 (superficie libre, pared de poro);
  - la apertura morfológica dilata d_min saltos (no d_min − 1): con d_min − 1 quedaba un borde de 1–2 capas de la
    esfera como "Point defect" (155/249 → 220/249 amorfos). Un defecto pegado a una región amorfa se absorbe sólo
    hasta ~3–6 Å del núcleo (caso esfera + lámina);
  - salidas `Disorder Depth`, `Amorphous Region`, tabla `amorphous-regions`, atributos `IdentifyAmorphousRegions.*`.
  Test: 253 comprobaciones (incluye lámina de 2 capas → Planar, caso sin ningún átomo cristalino, tabla de regiones);
  la mutación "dilatar d_min − 1" lo hace fallar. Verificador independiente: sin bloqueos; mismos resultados con
  regiones que cruzan bordes periódicos y con 1/3/16 hilos.
  Pendiente para la unidad 4: respetar los flags `enabled` de los tipos (como CNA/PTM) cuando el editor exponga la lista.
  Para la calibración (unidad 3), con los umbrales por defecto: lámina desordenada de 1 capa → Point, de 2–3 capas →
  Planar, de 5 capas (~8 Å) → Amorphous; si minConnectedBonds supera la coordinación, todo sale Amorphous.
  Límite conocido: el desorden sintético (desplazamiento senoidal de 0.7 Å) no es físico; la unidad 3 lo reemplaza por
  bordes de grano, dislocaciones y vidrio templado reales.

- 2026-12-02, unidad 3 arrancada. Decisiones del usuario: tolerancias de minimización de `calib_edge_Au/in.shear`
  (1e-8 1e-10 10000 100000); film con vacío en z relajando sólo x e y (`box/relax x 0.0 y 0.0`); bordes de grano con
  policristal de atomsk (granos de orientación fija, reproducible); snapshots a 0, 300 y 600 K (NPT a P = 0, prueba de
  plateau antes). Potencial Grochola (`mat_au.in`, a0 = 4.07011). Etiqueta de preparación: los átomos seleccionados para la fusión se marcan
  como tipo 2 (mismo potencial), así el dump lleva la etiqueta sin salidas extra.
  Armado: `simulations/calib_Au/` (`in.calib` + `geom_<caso>.in`, `relax.in`, `melt.in`, `thermal.in`,
  `build_cases.sh` con atomsk: policristal de 8 granos 80³ Å con `-remove-doubles 2.0`, dipolo de borde con a0 del
  potencial); `scripts/run_calib_cases.py` (27 casos: perfect/vacancy/void/film/poly/edge × 0/300/600 K, esferas
  R = 6–20 Å a 0 K, R = 15 Å a 300/600 K, vidrio = esfera de radio 1000); `scripts/sweep_calib.py` (grilla de umbrales
  vía el modo batch `--amorphous-regions-run`, que también cuenta "PTM Other" como línea de base).
  Plateau a 600 K verificado: T y Lx estables desde ~4 ps de 20 ps. LAMMPS con OpenMP (`-sf omp`); el `mpirun` de
  miniconda no corresponde al `lmp` del sistema (lanza copias seriales).

## Decisiones abiertas

- Vecindario: cutoff fijo (propuesto, más simple de explicar) frente a SANN o N vecinos más cercanos.
- Valores por defecto de los umbrales: se fijan después de la unidad 3.
