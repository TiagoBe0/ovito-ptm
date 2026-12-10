# Voronoi 2D en VoronoiAnalysisModifier

## Pedido (Santi, 2026-12-09)

> podemos planificar la implementacion de un checkbox para usar voronoi en 2D ? Debemos probarlo con un caso conocido que sepamos lo que da

> revisemos por si cometimos un error

> dale corrijamos los erroees

## Estado

**Implementado (2026-12-09, sin commitear).** `VoronoiSelfTest` (ctest) cubre los casos 1, 2, 3, 5, 6, 7, 9, 10,
radios uniformes, umbrales relativo/absoluto/de arista contra scipy (también por el camino triclínico) y una
regresión 3D (fcc: a³/4, 12 vecinos, radio a/2): 42/42 PASS; suite 29/29.
Verifier: un bloqueante (umbral de arista ignorado en 2D; RED 21 celdas → arreglado: el lado es una arista de
Voronoi y cuenta si su largo ≥ umbral). También aplicado: `Voronoi Order` de bonds no se publica en 2D; el
chequeo de tilt tolera redondeo (ε·tamaño de celda).
Abierto: coordinación de borde de la caja abierta no fijada en el test; dos capas con la misma proyección xy dan
el error genérico de voro++ sin pista 2D; con `use2D` sobre celda con pbc z, los bonds se dibujan sobre las
posiciones originales (z sin aplanar); una muestra 3D multicapa con `use2D` da resultados sin sentido físico
sin aviso.
RED observado antes: todos los casos 2D fallaban (excepción o valores 3D), el fcc pasaba.
Caso 8 (independencia de h) verificado a mano: con h × 0,05 y h × 7 pasan los 37 chequeos (no queda en ctest).
Sin umbral, el honeycomb da 66/96 celdas con 4 vecinos (degeneración esperada); la red cuadrada sale exacta.
Checkbox en el editor sin verificación visual (GUI no abierta).

Plan revisado y corregido (seis errores del primer borrador, ver abajo).
Decisiones tomadas por defecto (recomendación aceptada con "dale"; reabrir si Santi decide otra cosa):

1. El modo 2D se activa si el checkbox `use2D` está marcado **o** si la celda tiene `is2D()`.
2. El área se guarda en la propiedad existente `Atomic Volume` (en 2D contiene un área).
3. Índices de Voronoi y poliedros quedan fuera de la primera versión en 2D (aviso al usuario).

## Método: prisma de altura h

voro++ es sólo 3D. En modo 2D:

- **Posiciones aplanadas**: el motor trabaja con una copia de las posiciones con z = 0
  (no sólo en `nplane`; también los bonds calculan `pbcShift` desde las posiciones).
- **z nunca periódica**: contenedor voro++ con `pbcZ = false` y límites ±h/2; en el camino
  triclínico, `SimulationCellData` del `NearestNeighborFinder` con z no periódica.
  Motivo: un dump LAMMPS 2D con columna z llega como celda 3D `pp pp pp`
  (`LAMMPSTextDumpImporter.cpp:448` sólo marca 2D si falta la columna z), y las imágenes
  periódicas en z del propio átomo darían delta = 0.
- **Tapas por id de pared**, no por normal (la normal sólo se calcula con umbral de área,
  poliedros o bonds): voro++ usa −5 (z baja) y −6 (z alta) (`cell.cc:2108`); en el camino
  triclínico se cortan las tapas con −5/−6 explícitos (hoy los bordes usan −1).
- **Caras laterales**: se cuentan por la longitud de su lado horizontal = área de cara / h,
  comparada con el umbral; no con `faceOrder >= 3` (las 2 aristas verticales de largo h
  harían coordinación 0 si h < `edgeThreshold`, o contarían lados de largo ~0).
  Umbral relativo: sobre el perímetro = (superficie − 2·vol/h) / h.
- **Área** = volumen del prisma / h. **Radio de cavidad** = √(r² − (h/2)²) (el átomo está en el
  plano medio). **Bonds** con desplazamiento periódico z = 0.
- **Volumen de referencia** = `volume2D()` desde el retorno temprano
  (`_simulationBoxVolume == 0` hoy sale de `volume3D()`, que puede ser 0 en celdas 2D) y en
  el control de suma.
- **Validación de celda**: rechazar en modo 2D si a o b tienen componente z o si c tiene
  componentes x/y (xz, yz ≠ 0): la proyección al plano xy no sería válida.
- Las caras contra paredes x/y (caja no periódica) cuentan en la coordinación, igual que en 3D.

## Casos de respuesta conocida (self-test `VoronoiAnalysisSelfTestService`, ctest)

| # | Caso | Esperado |
|---|---|---|
| 1 | Red triangular periódica, distancia a (único caso limpio: 3 celdas por vértice) | área (√3/2)a², coordinación 6, radio de cavidad a/√3, suma = área de la caja |
| 2 | Honeycomb, enlace d (degenerado: vértice equidistante de 6 átomos) | área (3√3/4)d²; coordinación 3 sólo con umbral > 0 |
| 3 | Red cuadrada a (degenerada: 4 celdas por vértice) | área a²; coordinación 4 con umbral > 0 |
| 4 | Caso 1 con z al azar, celda 2D | igual al caso 1 |
| 5 | Caso 1 en celda triclínica (inclinación xy) | igual al caso 1 por el camino propio |
| 6 | Caja no periódica | suma de áreas = área de la caja; coordinación de borde fijada explícitamente (incluye paredes) |
| 7 | Puntos al azar | áreas por átomo = `scipy.spatial.Voronoi` con imágenes periódicas (script fuera de ctest, scipy 1.17.0) |
| 8 | Dos valores de h | resultados idénticos |
| 9 | Celda 3D `pp pp pp`, z dispersas, checkbox activado | igual al caso 1 |
| 10 | Celda 2D o checkbox sin resolver xz/yz ≠ 0 | excepción clara |

Polidisperso (`useRadii`): funciona con el prisma; agregar un caso o excluirlo en la v1.

## Orden de trabajo

1. RED: casos 1 y 9 (hoy fallan por la excepción de `VoronoiAnalysisModifier.cpp:186`).
2. GREEN: parámetro `use2D` + checkbox en `VoronoiAnalysisModifierEditor.cpp` + motor.
3. TRIANGULAR: casos 2–8 y 10.
4. Script scipy (caso 7).

Riesgo: ítem 3 (parámetro nuevo serializado en archivos de sesión; aditivo) → `verifier` al cerrar.
