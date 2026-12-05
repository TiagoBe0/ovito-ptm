# Uniones de dislocación (junctions) con el DXA original

Nota de traspaso, 2026-11-16. Resume cómo contar las uniones de una red DXA y el
primer resultado, para continuar en una sesión nueva.

## Objetivo pendiente (pedido del director)

Una curva de **número de uniones vs dpa** en dos condiciones:

| Condición | Muestras | Puntos de dpa |
|---|---|---|
| 0 % de strain | `/home/santi/Documents/claude-gera/muestras/magerit_mcra50_importante` | 0, 0.1, 0.3, 0.45 |
| 20 % de strain | las está pasando Majo (todavía no están en disco) | 0, 0.1, 0.3, 0.45 |

## Método

**Usar el DXA original, no el de PTM.** Es el paquete `ovito` 3.14.1 instalado
con pip en miniconda (`/home/santi/miniconda3/bin/python3`), que es el OVITO
upstream: su DXA identifica la estructura local con CNA. El build del fork
(`build-release/bin/ovito`) usa PTM por defecto y no tiene un servicio que
exporte `.ca`, así que no sirve para esto tal cual.

Dos scripts en `research/dislocation_tracking/scripts/`:

1. `dxa_cna_export_ca.py <dump> <salida.ca>` — corre CNA para elegir la red
   (FCC/HCP/BCC por mayoría), aplica `DislocationAnalysisModifier` con esa red,
   imprime los atributos de DXA (longitudes por familia) y exporta la red a `.ca`.
   Tarda unos minutos por frame con ~1 M de átomos.
2. `count_junctions_ca.py <red.ca>` — lee el bloque `DISLOCATION_JUNCTIONS` del
   `.ca`, reconstruye los anillos de nodos y cuenta:
   - nodos por número de brazos (1 = extremo suelto, 2 = continuación/lazo,
     ≥3 = **unión**);
   - composición de Burgers de cada unión;
   - verifica la regla de Frank (suma de Burgers saliente = 0) en cada nodo.
   Escribe `junctions.csv` (una fila por unión: brazos, posición, segmentos).

Ejecutar con `python3 -I` y los warnings del pip de OVITO en miniconda son
inofensivos (el script ya los filtra).

### Detalles del formato `.ca` que hacen falta

- Sección `DISLOCATIONS N`: por segmento, `id`, Burgers en el marco de la red
  local (3 números), id de cluster, número de puntos, puntos.
- Sección `DISLOCATION_JUNCTIONS`: 2 líneas por segmento (nodo forward, luego
  backward); cada una es `isForwardNode otroSegmento` = el siguiente nodo del
  anillo de unión (`CAExporter.cpp`, ~línea 183).
- Burgers saliente de un nodo: `+b` si es forward, `-b` si es backward.
- Los Burgers del `.ca` están en el marco de red del cluster. En un monocristal
  todos los clusters comparten orientación, así que sumarlos directamente es
  válido (la regla de Frank lo confirma). En policristales habría que usar el
  Burgers espacial.

## Primer resultado: `dump5.mono100_0.45dpa.compress.dirz200000.config`

Archivo en `~/Downloads`, BCC, 986 078 átomos, timestep 200000. A qué serie
pertenece (¿0 % o 20 % de strain?) no está confirmado: el nombre dice
`compress.dirz`.

- CNA: 846 368 BCC, 136 792 Other → DXA con red BCC.
- Longitud total: 15 298 Å (1/2<111>: 13 692 Å; <100>: 1 606 Å). 365 segmentos.
- Nodos por número de brazos: 1→129, 2→1, 3→109, 4→53, 5→7, 6→3, 7→1.
- **173 uniones (≥3 brazos)**, todas cumplen la regla de Frank.

| Uniones | Composición |
|---|---|
| 109 | 1/2<111> + 1/2<111> + <100> (binaria clásica BCC) |
| 46 | 4 × 1/2<111> |
| 7 | 4 × 1/2<111> + <100> |
| 7 | 2 × 1/2<111> + 2 × <100> |
| 3 | 6 × 1/2<111> |
| 1 | 4 × 1/2<111> + 3 × <100> |

Detalle por unión: `research/dislocation_tracking/results/junctions_0.45dpa_compress/junctions.csv`.

### Cuidado al interpretar

- Los nodos de 4+ brazos pueden ser dos nodos triples muy cercanos que DXA
  agrupa; no son necesariamente uniones de orden alto. Para la curva conviene
  reportar el total de nodos ≥3 brazos **y** por separado los de 3 brazos.
- Los 129 extremos sueltos son puntos donde DXA pierde la línea (zonas muy
  dañadas); no son uniones.
- El cambio sin commitear en `src/ovito/crystalanalysis/modifier/dxa/StructureAnalysis.cpp`
  (RMSD de PTM 0.12 → 0.1) solo afecta al camino PTM del fork; no influye en esto.

## Muestras de 0 % de strain: lo que hay y lo que falta saber

Contenido de `magerit_mcra50_importante` (todas BCC, 986 078 átomos, caja cúbica
de ~253 Å, columnas `id x y z vx vy vz type ...`):

- `dump-start.0.10dpa` (timestep 3704; según `analyze.out` DXA da sólo 3 segmentos, 67 Å)
- `dump-FP.2501`, `.3001`, `.3501`, `.4101`, `.5701`, `.6901`, `.7901`
- `.ca` ya existentes para FP.2501/3001/3501 (generados el 2026-11-14; **no se sabe
  con qué DXA** — regenerar con el script para que todo salga del mismo método)
- `analyze.out`: resumen CNA/PTM/DXA de 4 frames.

**Pendiente antes de calcular:** la correspondencia archivo → dpa no está
documentada. No se sabe qué representa el número de `dump-FP.N` ni cuál es el
frame de 0 dpa (¿`dump-start.0.10dpa` es el inicio del tramo a 0.1 dpa o el
cristal prístino?). Preguntarle al usuario / a Majo la regla (pares de Frenkel
por ciclo, N átomos) antes de asignar dpa; no inferirla del nombre.

## Próximos pasos

1. Confirmar el mapeo archivo → dpa (0, 0.1, 0.3, 0.45) para ambas series.
2. Correr `dxa_cna_export_ca.py` + `count_junctions_ca.py` en los 4 frames de cada serie.
3. Tabla dpa / uniones (≥3) / uniones de 3 brazos / longitud total / densidad,
   y graficar las dos curvas (0 % y 20 % de strain) juntas.
