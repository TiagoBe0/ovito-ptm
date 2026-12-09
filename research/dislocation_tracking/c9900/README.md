# Compresión BCC c9900

El lanzador usa el OVITO de `build-release` y los archivos locales de `/home/santi/Documents/claude-gera/majo_movie_pristine_clementina/c9900_comb_movie`. Desde la raíz del repositorio, la serie completa con DXA y PTM se procesa con

```bash
python3 research/dislocation_tracking/c9900/analizar.py completa
```

Los resultados quedan en `research/dislocation_tracking/c9900/completa_ptm/`. Para repetir una corrida, usar `--salida` con un directorio nuevo. El modo `piloto` selecciona los pasos 200000 y 202000. La opción `--metodo cna` permite repetir la misma selección con el otro detector estructural. El modo `preparar` verifica la secuencia y extrae los datos mecánicos.

## Lectura de los resultados

- `preparar_ptm/serie.csv` contiene los 151 cuadros. El tiempo en ps empieza en el reinicio previo a la compresión. La deformación ingenieril axial es Lz/Lz(0) − 1. Pzz viene del último tramo del log, en GPa y con signo positivo en compresión.
- `frames.csv` se une a la serie por `timestep`. Para una primera curva, usar `total_density` frente a la deformación. La densidad es la longitud total de línea dividida por el volumen instantáneo de la caja, en Å⁻². Multiplicar por 10²⁰ para obtener m⁻².
- `frames_assignments.csv` relaciona cada segmento con su identidad, centroide y longitud. `frames_tracks.csv` recoge la familia de Burgers asignada al track, sus apariciones y la rapidez de deriva en Å/ps cuando hay datos suficientes. Los índices de cuadro son locales a la selección.
- Con 151 cuadros, el ajuste de velocidad exige una separación de al menos siete intervalos entre primera y última aparición (14 ps). Revisar además la continuidad, los centroides y el cambio de forma, especialmente cerca de uniones. El ajuste usa desplazamientos cartesianos con periodicidad y puede incluir el movimiento afín de la caja bajo compresión.
- El puenteo permite dos cuadros ausentes. Una aparición o pérdida de identidad puede reflejar un cambio de segmentación de DXA. Para atribuir nucleación o aniquilación conviene inspeccionar los segmentos vecinos en cuadros consecutivos.
