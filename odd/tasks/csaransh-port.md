# Port de la detección de CSaransh a Kink

## Pedido

> «podemos incluir el codigo de CSaransh en nuestro ovito mas actualizado para linux? el codigo esta en /home/santi/Documents/ML-VAC   y en /home/santi/Documents/ML-VAC/biblio esta el paper»
>
> «si, avanzá con el port de detección»

Alcance acordado (propuesta aceptada): portar la detección (vacancias, intersticiales y clusters; sólo BCC; bajo GPL-3), sin la clasificación de morfología (`csaranshpp_ml.py`, Python + sklearn).

## Fuente

- `ML-VAC/software/csaransh/csaransh_pp` (CSaransh, commit 3480ae8 = release 0.4 + 10 commits, haptork/csaransh, GPL-3.0; Bhardwaj et al., JOSS 4(34) 1461, 2019; PDF en `ML-VAC/10.21105.joss.01461.pdf`).
- Camino que usa el benchmark de ML-VAC (`software/csaransh_vac/run_csaransh.py`): archivo `.in` LAMMPS con `offset=…` → `originType=1` (sólo origen estimado), `boxSize` sin leer → una única combinación (origen estimado, a0 dado).
- Funciones a portar: `AddOffset` (bcc), `NextExpected`, `estimateOrigin`/`correctOrigin`, `getInitialMax`, `atoms2defects` (+`clean`, `cmpApprox`, `existAnchorInter`), `groupDefects` + `UnionFind`, `clusterSizes`, `filterZeroClusters`, `ignoreSmallClusters`, `clusterMapping`, `getNDefectsAndClusterFractions`, `getMaxClusterSizes`.
- Fuera: lectores de archivo, JSON, logger, `displacedAtoms2defects`, `cluster2features`, `optimizeLatticeConst` (no se llama en el camino principal).

## Diseño

1. `CSaranshCore.{h,cpp}` (vacancy/): port fiel en C++ estándar, sin dependencias de Kink; licencia GPL-3.0 sólo (no MIT), con crédito a los autores.
2. `CSaranshDefectModifier`: entrada posiciones + a0; salida defectos como partículas (posición, Cluster, intersticial, sobreviviente, color), atributos y tabla de clusters.
3. Editor GUI y registro en ModifierQuickBar / self-test de editores.
4. `CSaranshSelfTestService`: `--csaransh-selftest` (ctest) y batch `--csaransh-run/--csaransh-out` que escribe los defectos en el mismo orden que el campo `coords` del JSON.
5. Paridad: `research/vacancy_analysis/scripts/csaransh_parity.py` corre `csaransh-pp` y `kink --csaransh-run` sobre `database/fe_bcc_vac` y `fe_bcc_cascade` y exige listas, resúmenes y tipo de error idénticos.

## Estado

Ver la mesa directiva para el registro de avances.

**2026-12-14:** implementado, revisado (4R + verificador) y corregido; paridad 14/14 configuraciones idéntica, self-test y ctest en verde salvo el fallo conocido de ConstructSurface. Sin commit. Detalle en la mesa directiva.
