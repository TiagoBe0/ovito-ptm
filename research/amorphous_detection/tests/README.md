# Pruebas de respuesta conocida del clasificador de amorfo

Batería que corre `Identify amorphous regions` con los parámetros por defecto sobre casos donde se sabe la respuesta. Imprime PASS/FAIL/INFO por caso. Complementa el self-test C++ (`--amorphous-regions-selftest`), que verifica q_l y la lógica sobre geometrías mínimas. Esta batería responde otra pregunta: si el resultado es razonable en muestras del tamaño real.

## Uso

Desde esta carpeta, con `build-release/bin/ovito` compilado:

```bash
python3 make_cases.py     # genera ../data/tests/*.dump en ~1 s (determinista, semilla fija)
python3 run_tests.py      # ~15 s; tabla en pantalla + results/results_<fecha>.csv
python3 run_tests.py -k sphere   # sólo los casos cuyo nombre contiene "sphere"
```

Si `--ovito` no se indica, se usa `build-release/bin/ovito`. Para probar un paquete, pasá `--ovito /ruta/al/binario`. El código de salida es 1 si algún caso da FAIL. Requiere NumPy, SciPy y pandas.

## Casos

Los sintéticos son Au periódico a la densidad FCC del potencial Grochola (a0 = 4,07011 Å, 16³ celdas), sin relajar. El tipo 2 marca los átomos desordenados por construcción, de modo que cada dump lleva su verdad.

| Caso | Construcción | Expectativa |
|---|---|---|
| `fcc_perfect`, `fcc_noise_0.10/0.20` | FCC con ruido gaussiano de 0,10 y 0,20 Å rms 3D (≈ vibración térmica de Au a 300–600 K) | **NEG**: cero Amorphous |
| `fcc_noise_0.30/0.40/0.50` | ruido más fuerte, cristal "caliente" sin fundir | INFO |
| `random_packing` | adición secuencial aleatoria con núcleo duro de 2,0 Å a la densidad del FCC | **POS**: ≥ 90 % Amorphous |
| `glass_sphere_R06…R20` | se vacía una esfera del FCC y se rellena con los átomos de `glass_T0` del mismo volumen. Se quitan los que quedan a < 2,2 Å del cristal | **POS** si R ≥ 15 Å: recall ≥ 0,5 y precisión ≥ 0,8 sobre el tipo 2. INFO si R < 15 |
| `glass_slab_t06…t20` | igual, con una lámina de vidrio de espesor t en z | **POS** si t ≥ 15 Å; INFO si es más fina |
| `calib_Au/{perfect,film,poly,vacancy,void,edge}_T*` | dumps LAMMPS relajados de la unidad 3 | **NEG** |
| `calib_Au/glass_T0`, `glass_repeat_T0` | Au fundido, templado y minimizado | **POS**: ≥ 1 región y ≥ 50 % Amorphous |
| `calib_Au/sphere_R*_T*` | esferas fundidas en LAMMPS y relajadas. Recristalizan, así que el tipo 2 no es la verdad | INFO |

Además, en todo caso embebido rige **FAR**: ningún átomo del cristal a más de 10 Å del volumen insertado puede salir Amorphous.

Las expectativas se fijaron antes de ver los resultados. Si un caso falla, no se afloja el umbral: se registra el hallazgo en la mesa directiva.

## Columnas

- `recall`: fracción de los átomos insertados que sale Amorphous.
- `recall_vs_bulk`: lo mismo, contando sólo los átomos que ya son Amorphous en `glass_T0` masivo. Como el vidrio masivo detecta el 67,7 %, esta columna separa el efecto de la interfaz del orden que el vidrio de origen ya tiene.
- `precision`: fracción de los Amorphous que son insertados.
- `far_amorphous`: los átomos que violan FAR.
- `ptm_other`, `ptm_recall` y `ptm_precision`: la misma cuenta con el criterio "PTM Other = amorfo", como línea de base.

## Limitaciones

- Las inclusiones sintéticas no están relajadas: la interfaz tiene huecos y solapamientos que no existirían en una muestra real. Prueban el clasificador sobre una geometría conocida, no la estabilidad de la inclusión. Las versiones relajadas en LAMMPS recristalizaron (ver mesa directiva, 3 y 4 de diciembre).
- El vidrio de origen tiene islas que el propio clasificador llama cristalinas. Por eso el recall crudo tiene un techo cercano a 0,68.
- Todo es Au. Un sistema covalente queda para la fase 2.
