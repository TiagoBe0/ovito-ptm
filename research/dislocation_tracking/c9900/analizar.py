"""Preparación y seguimiento DXA de la compresión c9900."""
import argparse
import csv
import os
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = Path("/home/santi/Documents/claude-gera/majo_movie_pristine_clementina/c9900_comb_movie")
BINARY = HERE.parents[2] / "build-release/bin/ovito"


def presion_axial():
    log = (SOURCE / "log.1388648").read_text()
    compresion = log.rsplit("reset_timestep", 1)[1]
    tabla = compresion.split("Loop time", 1)[0]
    valores = {}
    for line in tabla.splitlines():
        fields = line.split()
        if len(fields) == 10 and fields[0].isdigit():
            valores[int(fields[0])] = float(fields[6]) / 10000  # bar a GPa
    return valores


def inventario():
    pzz = presion_axial()
    steps = list(range(0, 300001, 2000))
    paths = sorted(SOURCE.glob("dump.comp.*"), key=lambda p: int(p.suffix[1:]))
    if [int(p.suffix[1:]) for p in paths] != steps:
        raise ValueError("Secuencia de dumps distinta de la prevista")
    rows = []
    for step, path in zip(steps, paths):
        with path.open() as stream:
            head = [stream.readline().strip() for _ in range(9)]
        if head[:5] != ["ITEM: TIMESTEP", str(step), "ITEM: NUMBER OF ATOMS",
                        "986078", "ITEM: BOX BOUNDS pp pp pp"] or head[8] != "ITEM: ATOMS id type x y z":
            raise ValueError(f"Cabecera inesperada en {path}")
        lo, hi = map(float, head[7].split())
        lz = hi - lo
        if step == 0:
            lz0 = lz
        rows.append((step, step * 0.001, lz, lz / lz0 - 1, pzz[step], path.name))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("modo", choices=["preparar", "piloto", "completa"])
    parser.add_argument("--salida", type=Path)
    parser.add_argument("--metodo", choices=["ptm", "cna"], default="ptm")
    args = parser.parse_args()
    rows = inventario()
    if args.modo == "piloto":
        rows = rows[100:102]
    out = (args.salida or HERE / (args.modo + "_" + args.metodo)).resolve()
    out.mkdir(parents=True, exist_ok=False)
    with (out / "serie.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["timestep", "tiempo_ps", "Lz_A", "deformacion_z", "Pzz_GPa_compresion_positiva", "archivo"])
        writer.writerows(rows)
    if args.modo == "preparar":
        return
    with tempfile.TemporaryDirectory() as temp:
        for step, _, _, _, _, name in rows:
            (Path(temp) / f"dump.{step:06d}").symlink_to(SOURCE / name)
        command = [str(BINARY), "--nogui", "--dislocation-track",
                   "--dislocation-track-input", str(Path(temp) / "dump.*"),
                   "--dislocation-track-output", str(out / "frames.csv"),
                   "--dislocation-track-structure", "bcc",
                   "--dislocation-track-structure-method", args.metodo,
                   "--dislocation-track-time-per-frame", "2"]
        with (out / "ovito.log").open("w") as log:
            subprocess.run(command, env={**os.environ, "QT_QPA_PLATFORM": "offscreen"},
                           stdout=log, stderr=subprocess.STDOUT, check=True)
    with (out / "frames.csv").open() as stream:
        frames = list(csv.DictReader(stream))
    if [int(f["timestep"]) for f in frames] != [r[0] for r in rows] or any(
        f["status_type"] != "success" or not f["total_density"] for f in frames
    ):
        raise ValueError(f"Revisar cobertura y estado en {out}/frames.csv")


if __name__ == "__main__":
    main()
