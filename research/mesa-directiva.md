# Mesa directiva de Santi, Claude y Codex

## Rebrand para abrir el repositorio · 5 de diciembre de 2026

Santi pidió una rama para quitar el rastro de OVITO y poder publicar el repositorio. Se acordó cambiar la marca respetando la licencia, sin borrar la atribución: GPL v3 y MIT exigen conservar los avisos de copyright, y el historial de git queda intacto. Se creó la rama `feature/rebrand` desde `feature/ptm-dxa` @ ef6b9f66f. El plan y el inventario de puntos de marca están en [rebrand.md](../odd/tasks/rebrand.md). `rea-main/`, `MultiSOM-main/`, `releases/` y el manual HTML de Pro nunca se commitearon (verificado con `git log --all`). **Abierto:** el nombre nuevo de la herramienta y si se renombran los identificadores internos `ovito::`/`OVITO_*`.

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
