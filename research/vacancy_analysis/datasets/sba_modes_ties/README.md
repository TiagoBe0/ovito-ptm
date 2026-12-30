# Cristales sintéticos en los que Kink y `delaunayvac` 0.3.1 difieren

Discos de deslizamiento sin relajar, más ruido. Los generó el `verifier` el 30/12/2026.

| Archivo | a₀ (Å) | Paquete | Kink |
|---|---|---|---|
| `sfcc_109` | 3,52 | 13 | 12 |
| `sfcc_119`, `sfcc_120` | 3,52 | 11 | 10 |
| `sbcc_113` | 2,86 | 18 (19 con a₀ algo distinto) | 19 |
| `fcc_loops6_2` | 3,52 | 24, local | 20, whole |

**Causa.** El ajuste que ubica cada sitio usa los 64 átomos más cercanos. Si hay empates de distancia en el borde, el paquete toma unos cualesquiera; Kink compara con la capa completa (`Places` en `MLVacCrystal.cpp`). Los enlaces, los átomos sin sitio y los lugares vacíos son idénticos. Con la regla de Kink, el paquete da lo mismo que Kink en los cuatro casos fcc; `sbcc_113`, que tiene un deslizamiento, no se probó.

**El conteo de estos cristales no es robusto en ninguno de los dos.** Trasladar `sfcc_109` lo lleva de 11 a 14, igual en Kink y en el paquete.

`fcc_loops6_1` coincide en los dos: modo local en fcc, 22 vacancias y 30 dudosas. Sirve para una prueba.
