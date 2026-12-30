# Vacancy analysis (Delaunay): llevar a Kink lo último de `delaunayvac` 0.3.1

## Pedido (Santi, 30/12/2026, textual)
> deja todos los detalles en /home/santi/Documents/ovito-DislocationTraking para agregar las ultimas funcionalidades al modifier delaunay en nuestro ovito

Este documento es el plan. **Implementado el 30/12/2026** (ver «RETOMAR AQUÍ»). Lo anterior del modificador está en [delaunay-ajuste-local.md](delaunay-ajuste-local.md).

## Resumen
Kink ya tiene el detector clásico y la SBA que numera todo el cristal. Coincide en conteo con el paquete en los cristales sanos. Le falta lo que se agregó el 29 y 30/12:

| # | Qué falta | Qué pasa hoy en Kink |
|---|---|---|
| 1 | Comprobar que los ejes del cristal son los de la caja antes de reescalar | **Error** con un cristal girado 45°, que el paquete resuelve (5 de 5) |
| 2 | Elegir solo entre `whole` (numerar todo) y `local` (parches) | Siempre numera todo |
| 3 | Modo `local`, para cristales que fluyeron | En Fe que fluyó da 106 vacancias y 6 átomos extra inventados |
| 4 | Estado `confirmed` / `flagged` / `estimate` y sitios dudosos | Sólo `certain` sí o no |
| 5 | Avisar cuando Delaunay cuenta de más por un cúmulo ancho | Dice sólo «Delaunay differs» (81 contra 48) |
| 6 | Que Delaunay no cambie el estado de la SBA | Un desacuerdo pone el modificador en Warning |
| 7 | Aplicar los dos métodos por defecto (decisión de Santi en el paquete) | La SBA viene apagada |

Orden: 1, 2, 3, 4, después 5 a 7. El 1 es chico, independiente y arregla una falla; conviene hacerlo primero.

## Fuentes
- Paquete: `../ML-VAC/software/delaunayvac/src/delaunayvac/`, commit `6c53848`, público en <https://github.com/TiagoBe0/delaunayvac>. Los números de línea de abajo son de ese commit.
  - `core.py`: selector, escala, estado, avisos. `local.py` y `_patch.py`: modo local. `sba.py`: SBA entera. `delaunay.py`: huecos y red local.
- `sba.py` es el mismo algoritmo que ya está portado (`detector_v4.py` `afafe0a9`; sólo cambian los `import` y el comentario inicial). **No hay que volver a portarlo.** (Al implementar aparecieron tres errores de ese port, ya corregidos: ver «RETOMAR AQUÍ».)
- Kink: `src/kink/particles/modifier/analysis/vacancy/`. `MLVacCrystal.cpp` es C++ puro; `MLVacV4.cpp` lo adapta a Kink; `DelaunayVacancyModifier.cpp` publica.
- La SBA actual quedó commiteada el 30/12 en `feature/ptm-dxa`. El árbol conserva cambios de otras tareas sin commit (Wigner-Seitz SiMAF, rediseño, macOS): no mezclarlos. `CMakeLists.txt`, `ModifierQuickBar.cpp` y `GuiEditorsSelfTestService.cpp` tienen partes de ambos.

## Línea de base, medida el 30/12/2026
`build-release/bin/kink` del 29/12, a₀ conocido, 2 hilos. «Coinciden» = sitios de Kink a menos de 1,2 Å de los del paquete, uno a uno. Es una muestra de casos elegidos, no una estadística.

| Caso | Sacados | Paquete (modo, estado) | Delaunay del paquete | Kink `combined` | Coinciden | Kink `classic` |
|---|---:|---|---:|---|---:|---:|
| `fe_300K` | 20 | 20 (whole, confirmed) | 20 | 20 | 20 | 20 |
| `fe_900K` | 10 | 10 (whole, flagged) | 1 | 10 | 6 | 2 |
| `fe_900K_2x2x1` | 40 | 40 (whole, flagged) | 4 | 40 | 34 | 8 |
| `ni_wave` | 20 | 20 (whole, confirmed) | 27 | 20 | 20 | 34 |
| `fe_flowed` | 100 | 104 + 2 dudosas (local, estimate) | 108 | 106, 6 extra, `certain=false` | 92 | 110 |
| `fe_turned45` | 5 | 5 (whole, flagged) | no aplica | **error** | – | 17 |
| `wide_48` | 48 | 48 (whole, confirmed) | 81, avisado | 48 (su Delaunay: 81, sin explicar) | 48 | 48 |
| `void_300_of_1024` | 300 | 300 (whole, confirmed) | no aplica | 300 | 300 | 300 |
| `void_1000_of_5488` | 1000 | 1000 (whole, confirmed) | no aplica | 1000 | 1000 | 997 |

A 900 K hay que comparar el **conteo**, no las posiciones. El sitio que queda vacío es inestable en el propio paquete: cambiar a₀ en una parte en 10⁵ mueve 2 de los 10 a 3–5 Å. No se investigó si las 4 diferencias de Kink tienen además otra causa.

El autotest actual (`--delaunay-vacancy-selftest --delaunay-vacancy-method combined`) pasa completo.

### Archivos de referencia
- Entradas: `research/vacancy_analysis/datasets/sba_modes/*.dump.gz` (Kink los lee comprimidos).
- Resultados: `research/vacancy_analysis/results/sba_modes/reference.json`, con cada etapa intermedia, y `CASO.sites.txt` (`x y z cluster`; cluster 0 = dudosa).
- Generador: `research/vacancy_analysis/scripts/make_sba_modes_reference.py`. No pisa carpetas que ya existan.

```bash
OMP_NUM_THREADS=2 python3 -B research/vacancy_analysis/scripts/make_sba_modes_reference.py \
  ../ML-VAC/software/delaunayvac CARPETA_NUEVA_DUMPS CARPETA_NUEVA_RESULTADOS
QT_QPA_PLATFORM=offscreen build-release/bin/kink --nogui --nthreads 2 \
  --delaunay-vacancy-run "$PWD/research/vacancy_analysis/datasets/sba_modes/fe_flowed.dump.gz" \
  --delaunay-vacancy-lattice bcc --delaunay-vacancy-a0 2.8569 \
  --delaunay-vacancy-method combined --delaunay-vacancy-out /ruta/sitios.txt
```

## 1. Escala y orientación
**Causa del error.** `latticeScale` (`MLVacCrystal.cpp:218`) busca el pico de los planos {200} entre 0,6 y 1,4 a₀ y `analyse` reescala siempre con él. Con [110] sobre la caja, los planos {110} dan un pico en a₀/√2: en `fe_turned45`, 2,022 Å en x e y contra 2,860 Å en z. El cristal queda estirado ~1,41 veces y ningún átomo conserva sus vecinos. Si no hay ningún pico, hoy también es error.

**Qué hacer** (`core.py:80–98` y `151–155`):
1. Altura del pico por eje, con **todos** los átomos: `|promedio de exp(4πi x/a)|`. Los planos «se ven» si la menor de las tres alturas es ≥ `max(0.02, 5/sqrt(n))`. Si no, o si no hay pico, escala (1, 1, 1) y `aligned = false`, sin error.
2. Si se ven: reescalar, armar enlaces (`bonds`, y `orientation` si menos de la mitad de los átomos está completa, como ya hace `number()`).
3. Con los enlaces de los átomos completos, ajustar por mínimos cuadrados un gradiente medio `G`, tal que `d = G · V` (`V` = vector ideal en Å). Los ejes son los de la caja si hay átomos completos y `max|G − I| < 0.15`.
4. Si no lo son: volver a las posiciones **sin escalar**, escala (1, 1, 1), `aligned = false`, y rehacer los enlaces.

Con `aligned = false` la SBA entera sigue funcionando y queda `flagged`; Delaunay y el modo local no se pueden usar.

## 2. Elegir el modo
`core.py:189–222`. `periods()` ya calcula lo necesario: el soporte es `votes[chosen].sum`, que hoy se descarta. Hay que devolverlo en `Result`, **el de la primera vuelta**, antes de que `number()` reescale.

```
support, certain, M = periods()          # primera vuelta, cristal ya escalado
whole = support > 0.5
if !whole:
    same = aligned && planes == sitesByPeriods
    if certain || same:                  # si no, ni se intenta: numerar un cristal con deslizamientos es lento y gasta mucha memoria
        r = analyse entero
        if r.dropped <= 1e-3 * n:
            whole = r.certain || (same && planes == r.sites)
if whole:    devolver r (o calcularlo)
elif !aligned: error: los ejes no son los de la caja y el cristal está deslizado o muy desordenado
else:        modo local
```

- `planes`: con `m = round(L/a0)` por eje (caja escalada), es `(2 en bcc, 4 en fcc) · mx·my·mz`, y no existe si algún `|L/a0 − m| ≥ 0.1`.
- `sitesByPeriods`: `|det M|/4` en bcc, `/2` en fcc; ya está en `out.sites`.

Valores para comprobar las dos ramas:

| Caso | support | certain | sitios por períodos | por planos | dropped | modo |
|---|---:|---|---:|---:|---:|---|
| `fe_900K` | 0,516 | sí | 9826 | 9826 | 0 | whole |
| `fe_900K_2x2x1` | 0,352 | no | 39304 | 39304 | 19 (4,8e-4 por átomo) | whole |
| `fe_flowed` | 0,328 | no | 27648 | 27600 | no se intenta | local |

**No elegir por enlaces contradictorios ni sólo por el soporte.** Ya se probó: el primer criterio mandaba cristales de 900 K al modo local, que ahí encuentra 0 de 40; el segundo falla cuando la caja es grande, porque el soporte baja con el tamaño (es lo que muestra `fe_900K_2x2x1`).

## 3. Modo local
`local.py` completo (60 líneas) más las piezas de `_patch.py`. Trabaja sobre el cristal escalado, con ejes en la caja y `F = N = I`.

1. **Huecos.** Centros de Delaunay con el umbral y el `pad` que ya usa `verifySites` (`MLVacV4.cpp`). Separar esa función en «centros» y «ajuste», y pasar los centros a `MLVacCrystal` como función o como datos, para que ese archivo siga sin depender de Kink.
2. **Un parche por grupo de huecos** (`_patch_sites`). Agrupar con `d1 + 0.5 Å`. Átomos a menos de `radio del grupo + 6 Å` del centro medio, llevados a la imagen más cercana al centro.
   - Enlaces del parche (`_bonds`): 3 vueltas, tolerancia `0.35 d1`, ajuste de `F` por átomo con al menos 6 enlaces; los que tienen menos usan el promedio de sus vecinos. Al final, sólo enlaces recíprocos.
   - Si explican menos del 80 % de los pares vecinos, probar con la orientación medida y quedarse con la que da más enlaces.
   - Numerar (`_labels`): árbol de mínimo costo con peso `residuo + 1e-3`, y el componente conexo más grande.
   - Sitios candidatos: puntos de red dentro de la bola que ocupan los números.
   - Posición (`_reference`): un solo ajuste afín si su residuo mediano es ≤ 1,5 veces el de los ajustes locales; si no, los locales (64 vecinos, pesos gaussianos). Ajustar con los átomos de al menos 6 enlaces si son 64 o más; si no, con todos los numerados.
   - Vacío = ningún átomo del parche lo tiene como sitio más cercano, y está a menos de `a0 + 0.45 Å` de un hueco.
   - Unir los de todos los parches quitando repetidos a menos de 2,0 Å, en orden.
3. **Lugares vacíos sin parche.** `Crystal::holes`, descartando los que están a ≤ `0.7 d1` de un sitio de parche.
4. **Decidir.** `Crystal::empty` sobre todos: con valor ≥ `1.3` es **vacancia**. Los demás, sólo si vienen de un parche, son **dudosos** si `room ≥ 0.70` y el átomo más cercano está a ≥ `0.60 d1`. El resto se descarta.

Valores de `fe_flowed`: 378 centros, 113 sitios de parche, 101 lugares vacíos de los que ninguno queda sin parche, 104 seguras, 2 dudosas. Cúmulos: uno de 96, uno de 3 y cinco de 1.

### Qué se reutiliza y dónde es fácil equivocarse
- Sirven tal cual: `Tree`, `Union`, `pieces`, `median`, `Crystal::holes`, `Crystal::missing`, `Crystal::empty`. Antes hay que poner `F = N = I` y `sharp` en cero.
- `empty` devuelve la posición corregida `c`. El modo local publica la posición **original** del sitio, no `c`.
- El `room` que calcula `empty` es en `c` y va sumado dentro de `value`. Para las dudosas hace falta `room` en la posición original: sacar ese cálculo a una función.
- Los parches **no son periódicos**. `Tree` siempre lo es: usar una caja mucho más grande, como `L * 10` en `Crystal::orientation`.
- `Crystal::orientation` elige sus propias semillas. La del parche toma las 24 más lejanas a los huecos: hay que pasarle los huecos.
- `Crystal::bonds` no reemplaza a `_bonds`: son búsquedas distintas.
- El árbol de SciPy, si el residuo difiere entre i→j y j→i, usa el menor de los dos.
- `number()` modifica `x`, `L`, `graph` y `F`. Si se probó numerar todo y se descarta, el modo local tiene que usar el cristal de la **primera vuelta**: guardar una copia o rehacerlo.
- En modo local no hay balance: no aplicar `len(vacancies) - extra == sites - n`, que lanza excepción.
- `periods()` lanza excepción si hay menos sitios que `n/1.5`; el paquete lo comprueba recién al numerar todo.
- Capturar `std::bad_alloc` al numerar todo. Con soporte bajo, pasar al modo local con un aviso.
- Mantener las llamadas a `check()`, para poder cancelar.

## 4. Resultado, estado y avisos
Campos nuevos en `MLVac::Result` y `MLVacV4Result`: `mode`, `status`, `support`, `aligned`, `doubtful`.

| Estado | Cuándo | Icono |
|---|---|---|
| `confirmed` | whole, `certain`, sin avisos y alineado | Success |
| `flagged` | whole con cualquier aviso, sin certeza o girado | Warning |
| `estimate` | local | Warning |

Atributos nuevos: `DelaunayVacancy.v4.mode`, `.status`, `.support`, `.doubtful_count`, `.delaunay_note`. Se conserva el prefijo `v4` por compatibilidad.

- En modo local **no publicar** `sites`, `extra`, `balance`, `dropped` ni `recombined`: no existen, y un 0 parecería un dato.
- Ojo con la caché interactiva: `evaluateModifier` decide si un resultado es de SBA mirando si existe `v4.sites`. Cambiarlo por `v4.mode`.
- `DelaunayVacancy.vacancy_count`, los clusters y el histograma cuentan sólo las seguras.
- Dudosas: objeto `Particles` aparte (por ejemplo `sba-doubtful-sites`), como los centros de huecos. **Visible por defecto** (decisión de Santi), con un color distinto. No mezclarlas con los sitios.
- `ML-VAC Contested` no tiene sentido en modo local: no crear la propiedad.
- Las capas de **SBA neighborhood** salen de `fill()`, que en modo local no corre. Lo más simple: no mostrarlas y decirlo en el estado.

Avisos del paquete, para traducir al estilo de Kink:
- Local, siempre: el conteo es una estimación, no un balance; el cristal está deslizado o muy desordenado (sólo X % de las caminatas coinciden); si no fluyó y sólo está cerca de fundir, pueden faltar casi todas las vacancias.
- Local con menos del 50 % de los átomos completos: nunca se probó con tanto desorden.
- Girado: no se deshizo la deformación antes de contar.

## 5 a 7. Delaunay al lado de la SBA
- **Cúmulo ancho** (`core._torn`, `core.py:122`). `fitVoids` lleva cada hueco a la imagen más cercana al primero del grupo. Si el grupo mide más de media caja, dos huecos vecinos quedan en lados opuestos y cuenta de más. Detectarlo: después de desenvolver, algún par a menos de `d1 + 0.5 Å` periódicos difiere en más de `L/2` en algún eje. Nota: «a group of vacancies is too wide for this box and the count is probably too high». Se **avisa, no se corrige**: es el mismo detector del artículo. `wide_48` da `true`; los demás casos en que Delaunay se aplica, `false`.
- **El estado no depende de Delaunay.** Quitar `warning |= !v.verified` y el `warning = true` de `checkError`; dejar el texto y los atributos. Hoy `ni_wave` sale en Warning aunque la SBA esté bien (20 de 20) y el que falle sea Delaunay (27). Actualizar el manual, que dice que un desacuerdo genera un aviso.
- Si `aligned = false`, no correr Delaunay y escribir el motivo en `delaunay_note`.
- **Los dos por defecto.** `verifyWithDelaunay` ya es `true`. Falta `useMLVacV4`. No cambiar el valor del campo en el `.h`: las escenas viejas que no lo guardaron pasarían a SBA. Activarlo sólo al crear un modificador nuevo y comprobarlo con una escena vieja. `checkSavedMode` afirma que nace apagado; ahí hay que cambiar la prueba a propósito.

## Interfaz y manual
- El modo se elige solo, sin opción nueva. La única que se agrega es una casilla para ocultar los sitios dudosos, encendida por defecto. Mostrar en el estado, en este orden: vacancias, modo, estado, dudosas, conteo de Delaunay y su nota.
- Actualizar el tooltip de `useMLVacV4` (`DelaunayVacancyModifierEditor.cpp`), `delaunay_vacancy.rst`, y el comentario de la clase.
- Batch (`DelaunayVacancySelfTestService.cpp`): agregar `mode`, `status`, `support`, `doubtful_count` y `delaunay_note` a las claves que imprime.
- En textos visibles usar «Site Balance Analysis», «whole crystal» y «local». No «v4», «parches» ni «LSA».

## Pruebas
1. **Primero ver fallar** cada una: `fe_turned45` (hoy error), `fe_flowed` (hoy sin modo local), `wide_48` (hoy sin nota).
2. Por etapa contra `reference.json`, en este orden: picos y escala, `support`, sitios por períodos y planos, centros, sitios de parche, lugares vacíos, seguras.
3. Resultado final:
   - `fe_300K`, `ni_wave`, `wide_48`, `void_*`: mismo conteo, modo y estado, y todos los sitios a menos de 1,2 Å. Hoy ya coinciden conteo y sitios: no se pueden perder.
   - `fe_900K` y `fe_900K_2x2x1`: conteo 10 y 40, modo `whole`, `flagged`.
   - `fe_turned45`: 5 vacancias, `whole`, `flagged`, Delaunay no aplicado.
   - `fe_flowed`: modo `local`, `estimate`. Lo ideal es 104 + 2. Geogram y Qhull no dan exactamente los mismos huecos, así que explicar toda diferencia sitio por sitio y no ajustar constantes para llegar al número.
4. Autotest nuevo con cristales sintéticos girado y ancho, generados en C++. `fe_flowed` no se puede sintetizar: decidir si el dump (comprimido) entra al repositorio.
5. Sin regresiones: `ctest --test-dir build-release --output-on-failure` (32/32 el 29/12) y `validate_ml_vac_v4.py --audit-archive`.
6. Después, más casos de `../ML-VAC/REFERATO0/unificado/`: `package_selector.csv` (82 cuadros calientes repetidos y las tres Senkov que fluyeron, que deben ir a `local`) y `package_paper_v0.3.1.csv`. La cascada HEA de 1 M de átomos, sólo con el visto bueno de Santi: en Python usó casi 4 GB.

## Límites que hay que decir en el manual
- Cristal que fluyó: el conteo es una estimación. Con verdad conocida se probó Fe en tracción (101 y 104 de 100) y HEA con átomos sacados **sin relajar**. Vacancias relajadas en una HEA que fluyó: sin probar.
- El modo local casi no encuentra vacancias en un cristal que no fluyó y está cerca de fundir (0 de 40 en `fe_900K_2x2x1`).
- El límite de 1e-3 pares descartados sale de un solo cristal que fluyó (2,4e-3).
- Caja ortogonal y periódica, un solo cristal bcc o fcc. Superficies, bordes de grano y hcp, no.

## Decidido por Santi (30/12/2026)
> que quede encendida sba , que se muestren los sitios dudosos , hace comit

1. La SBA queda **encendida por defecto** en los modificadores nuevos. Las escenas viejas no cambian.
2. Los sitios dudosos **se muestran por defecto**, en su objeto aparte y con un color distinto. No entran en el conteo.
3. Commit de lo que había antes de empezar.

## RETOMAR AQUÍ
**Hecho el 30/12/2026:** los puntos 1 a 7, la interfaz, el manual y las pruebas.

### Errores del port anterior que aparecieron
La comparación con más cristales mostró un cristal a 900 K donde Kink daba 0 de 40 vacancias, en modo local, y el paquete 40. Causas, las tres en `MLVacCrystal.cpp` y previas a este trabajo:
1. `latticeScale` refinaba el pico con la muestra de 20 000 átomos. El paquete usa la muestra sólo para el barrido y refina con todos. Error de ~2e-4 en la escala por encima de 20 000 átomos.
2. `bonds` recalculaba el gradiente de los átomos que ya tenían todos sus enlaces. El paquete conserva el que tenían.
3. `orientation` alineaba el vecino más cercano con `ideal.front()`, que en bcc es un segundo vecino. Se usa cuando menos de la mitad de los átomos está completa.

Después de corregirlos, en ese cristal los 489 032 enlaces son idénticos a los del paquete.

### Resultados
- `validate_sba_modes.py`: los nueve casos coinciden en conteo, modo, estado, soporte, dudosas y Delaunay. Única diferencia: en `fe_flowed` Kink da 105 y la referencia 104. El sitio de más, (30,52; 33,45; 39,08), también lo da el paquete si a₀ cambia en 1e-5. Está anotado en `KNOWN`.
- `validate_sba_modes_mlvac.py`: mismo conteo, modo y estado que el paquete en 135 de 135: 102 cuadros del artículo (101 exactos), los 30 cristales calientes repetidos de menor soporte (30 exactos) y 3 Senkov que fluyeron (sin verdad conocida). Tablas en `results/sba_modes/kink_*.csv`.
- Posiciones a 900 K: siguen sin ser comparables. El paquete contra sí mismo conserva 8 de 40 si a₀ cambia en 1e-7.
- CTest 33/33 con `XDG_CONFIG_HOME` en una carpeta vacía. Con la configuración de Santi falla `ConstructSurfaceSelfTest`, por el `ConstructSurfaceModifier\probeSphereRadius=2` guardado en `~/.config/Kink/Kink.conf`; ya estaba en la mesa directiva (22/12).

### Diferencia explicada con el paquete
En cristales sintéticos muy dañados (4 de 80) el conteo difiere en una vacancia, y en otro cambia el modo. Viene de cómo se resuelven los empates de distancia al ubicar un sitio, no de un error. En esos cristales el conteo cambia con sólo trasladarlos, en Kink y en el paquete. Casos y detalle en `research/vacancy_analysis/datasets/sba_modes_ties/`.

En daño denso también difiere el conteo del Delaunay de comparación (140 contra 164 en un caso), sin causa buscada. No afecta a la SBA.

### Sin probar
- Modo local en fcc con dinámica molecular. En cristales sintéticos dio el mismo conteo que el paquete (9 de 9).
- Falta de memoria al numerar todo. La cascada HEA de 1 M de átomos. Windows y macOS. Inspección visual en el escritorio.
