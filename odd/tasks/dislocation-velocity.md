# Velocidad de dislocaciones: matriz de casos de respuesta conocida

## Pedido (verbatim)

> quiero que retomemos el dislocation tracking que quedo frenado , para medir velocidad de dislocacionnes , actualiza la mesa directiva para hacer esta tarea con la revision de codex tambien

> 0.1 ára RMSD . Midamos un caso controlado que sabemos lo que deberia dar y asi con muchas vriaciones porq sino no se puede confiar en ningun resultado

## Decisiones

- 2026-12-04, Santi: cutoff RMSD de PTM dentro de DXA = 0,1 (el cambio sin commitear de
  `StructureAnalysis.cpp`; `build-release` ya lo incluye).
- Ningún resultado físico de velocidad antes de que la matriz de casos conocidos pase.

## Casos y verdad de terreno

Fuente común: primer frame de `data/calib_edge_Au/dump.shear_au.lammpstrj` (4 parciales de
Shockley relajados, línea ‖ z, glide ‖ x, normal al plano ‖ y; 15 776 átomos).

- `translate` (exacto): traslación rígida (dx, dy, dz) por frame + ruido gaussiano. Verdad por
  track = |componente de (dx,dy,dz) ⊥ a z| / dt. Una traslación ‖ z debe dar 0 (prueba la
  proyección). No prueba glide.
- `glide` (atomsk sobre red fija): una línea se mueve dx por frame, su compañera del dipolo
  queda quieta (verdad 0).

## Matriz (primera ronda, PTM salvo indicación)

| Eje | Valores | Qué protege |
|---|---|---|
| Velocidad | dx ∈ {0,01; 0,05; 0,2; 1; 3; 5} Å/frame | rango dinámico y límite del gate de matching |
| Dirección | x, −x, y, z, 45° en xz, 30° en xy | proyección ⊥ línea, signo |
| Ruido | σ ∈ {0; 0,05; 0,1; 0,15; 0,2} Å | robustez ante jitter térmico |
| Largo | N ∈ {6; 10; 20; 60; 150} frames | `minDriftSpan`, estadística de la deriva |
| Semillas | 5 en el caso base | dispersión |
| Método | PTM vs CNA en el caso base y en glide | dependencia del detector |
| glide | dx ∈ {0,1; 0,5; 1}, ±x | glide real sobre red fija |

El criterio actual exige una identidad completa por línea esperada, una aparición por frame, cero altas y bajas, y |v − v_verdad| ≤ máx(1 % de v_verdad, 0,01 Å/ps, 3·0,0135·(σ/0,05)·(0,1/dt)·√(60·3599/(N(N²−1))) Å/ps). El último término es la dispersión entre semillas escalada como el error de la pendiente (decisión de Santi, 2026-12-05). Para este Au se asignan las identidades por posición transversal con periodicidad y radio de 3 Å.

## Estado

- [x] `make_known_case.py translate` acepta dy, dz (2026-12-04).
- [x] Driver `scripts/known_answer_matrix.py` (reanudable; saltea casos ya en el CSV).
- [x] Ronda 1: 32 casos, `results/known_answer_matrix*.csv`. Resumen y lectura en la mesa
      (entrada "Matriz de velocidad con respuesta conocida, primera ronda").
- [x] Revisión de Codex de la ronda 1. Cuatro filas reproducidas. Hallazgos y criterios de cierre en la mesa.
- [x] Corregir la validación de identidad, cobertura y reanudación. Distinguir rapidez ausente y cero en los agregados, y corregir la mediana para muestras pares.
- [x] Claude: documentar el fallo del centroide con una polilínea periódica de geometría conocida y dos velocidades impuestas. [Protocolo de ronda 2](../../research/mesa-directiva.md#próximo-paso-con-claude--prueba-del-centroide-de-línea)
- [x] Claude: compartir el centroide ponderado por arco entre tracker y exportador, verificar el sintético y comparar cuatro controles de Au antes de completar la matriz.
- [ ] Codex: recalcular desde los vértices, reproducir los controles sin ruido y paralelos a z, y registrar el error residual por identidad.
- [x] A/B controlado en `glide0.5`: el cutoff explica la pérdida del móvil con 0,1.
- [ ] Medir el efecto en los otros tres casos de glide PTM.
- [ ] Un frame con fallo de DXA no debe abortar la corrida.
- [ ] Error estándar de la pendiente por track en tracks.csv.
- 2026-12-05, ronda 2 (centroide por arco): 8/32 aprueban; residuo ~0,015–0,03 Å/ps con σ=0,05 Å. SIGSEGV en glide0.1 con `--jobs 1` (no requiere solapamiento); el reintento terminó. Detalle en la mesa.
- Abiertos los fallos intermitentes en paralelo. En la ronda 1 hubo SIGABRT en seed4 y cna. Durante los controles posteriores ocurrió un SIGSEGV en noise0.15 con corridas solapadas. En otro intento el mismo caso terminó.
- El Shockley a 0,198 Å/ps de agosto se reprodujo con PTM 0,12. El ajuste recoge un salto en y de 1,98 Å entre los frames 33 y 34. Queda por identificar la causa geométrica.

En esta caja y con esta semilla, a 3 Å/frame ya se corta una identidad. Con ruido de 0,15 Å las cuatro líneas principales sobreviven y aparecen tres fragmentos de un frame. Con 0,20 Å, DXA abortó en la primera ronda. En el control posterior terminó con 61 tracks y ninguna identidad completa. A 200 m/s, las cinco semillas del caso base de 60 frames dan un error máximo inferior al 3 %. El mínimo de frames y el alcance físico de este resultado siguen abiertos.
