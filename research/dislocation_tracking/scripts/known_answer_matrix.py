#!/usr/bin/env python3
"""Matriz de casos de velocidad de dislocacion con respuesta conocida.

Para cada caso: genera la trayectoria con make_known_case.py, corre el tracker C++ en batch
(build-release/bin/ovito --nogui --dislocation-track), compara cada track con la velocidad
impuesta y borra el dump (el disco esta casi lleno; los dumps se regeneran con la semilla).

Verdad de terreno:
  translate : todas las lineas (paralelas a z) se trasladan (dx, dy, dz) por frame. La velocidad
              medida es la componente perpendicular a la linea: |(dx, dy)| / dt.
  glide     : una linea se mueve dx por frame sobre red fija y su compañera del dipolo queda
              quieta. Se exige un track a |dx|/dt y el resto en 0.

Se corre desde la raiz del repositorio:
    python3 research/dislocation_tracking/scripts/known_answer_matrix.py --jobs 3 --threads 4
    python3 research/dislocation_tracking/scripts/known_answer_matrix.py --only base cna
Cada ronda tiene una huella de sus entradas, herramientas y criterio. Los abortos se reintentan.
"""
import argparse
import csv
import fcntl
import hashlib
import json
import math
import os
import subprocess
import sys
import tempfile
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
BASE = ROOT / "research/dislocation_tracking"
GEN = BASE / "simulations/calib_edge_Au/make_known_case.py"
SOURCE = BASE / "data/calib_edge_Au/dump.shear_au.lammpstrj"
SUPER = BASE / "data/calib_edge_Au/au_super.lmp"
OVITO = ROOT / "build-release/bin/ovito"
WORK = BASE / "data/known_matrix"
# Calibración del Au patrón: centroides xy del frame relajado sin ruido (noise0).
# El radio de 3 Å cubre el jitter observado y separa las identidades en esta matriz.
PARTIALS = {"partial1": (45.94, 50.11), "partial2": (20.90, 97.85),
            "partial3": (44.15, -1.24), "partial4": (22.17, 50.35)}
BOX_XY = (67.7641648, 98.88624466)
POSITION_TOL = 3.0

# Tolerancia: 1 % relativo, con un piso absoluto para los tracks de verdad cero (A/ps).
REL_TOL = 0.01
ABS_TOL = 0.01
# Dispersion del error por track entre semillas (A/ps): desvio estandar de 20 tracks (base y
# seed2-5; sigma = 0,05 A, 60 frames, dt = 0,1 ps) con el centroide por arco (ronda 2, 2026-12-05).
# Con ruido, la tolerancia admite 3 veces esa dispersion, escalada como el error estandar de una
# pendiente de minimos cuadrados: proporcional a sigma y a 1/(dt*sqrt(N(N^2-1))).
SEED_SPREAD = 0.0135
SEED_CASE = dict(noise=0.05, frames=60, dt=0.1)


def translate(name, dx=0.2, dy=0.0, dz=0.0, noise=0.05, frames=60, seed=1, method="ptm", dt=0.1):
    return dict(name=name, kind="translate", dx=dx, dy=dy, dz=dz, noise=noise, frames=frames,
                seed=seed, method=method, dt=dt, v_true=math.hypot(dx, dy) / dt)


def glide(name, dx=0.5, x0=20.0, frames=60, method="ptm", dt=0.25):
    return dict(name=name, kind="glide", dx=dx, dy=0.0, dz=0.0, noise=0.0, frames=frames, seed=0,
                method=method, dt=dt, x0=x0, v_true=abs(dx) / dt)


CASES = [
    translate("base"),
    # velocidad
    translate("v0.01", dx=0.01), translate("v0.05", dx=0.05), translate("v1", dx=1.0),
    translate("v3", dx=3.0), translate("v5", dx=5.0),
    # direccion
    translate("neg_x", dx=-0.2), translate("dir_y", dx=0.0, dy=0.2),
    translate("dir_z", dx=0.0, dz=0.2),
    translate("xz45", dx=0.2 / math.sqrt(2), dz=0.2 / math.sqrt(2)),
    translate("xy30", dx=0.2 * math.cos(math.radians(30)), dy=0.2 * math.sin(math.radians(30))),
    # ruido
    translate("noise0", noise=0.0), translate("noise0.10", noise=0.10),
    translate("noise0.15", noise=0.15), translate("noise0.20", noise=0.20),
    # largo
    translate("N6", frames=6), translate("N10", frames=10), translate("N20", frames=20),
    translate("N150", frames=150),
    # semillas
    *[translate(f"seed{s}", seed=s) for s in (2, 3, 4, 5)],
    # detector
    translate("cna", method="cna"),
    # glide sobre red fija
    glide("glide0.1", dx=0.1), glide("glide0.5", dx=0.5), glide("glide1", dx=1.0, frames=40),
    glide("glide-0.5", dx=-0.5, x0=60.0),
    glide("glide0.1_cna", dx=0.1, method="cna"), glide("glide0.5_cna", dx=0.5, method="cna"),
    glide("glide1_cna", dx=1.0, frames=40, method="cna"),
    glide("glide-0.5_cna", dx=-0.5, x0=60.0, method="cna"),
]


def generate(case, wdir):
    dump = wdir / "dump.lammpstrj"
    if case["kind"] == "translate":
        cmd = [sys.executable, str(GEN), "translate", "--source", str(SOURCE),
               "--dx", str(case["dx"]), "--dy", str(case["dy"]), "--dz", str(case["dz"]),
               "--frames", str(case["frames"]), "--noise", str(case["noise"]),
               "--seed", str(case["seed"]), "--dt", str(case["dt"]), "--out", str(dump)]
    else:
        # glide escribe un temporal en el directorio actual: cada caso en su propio directorio.
        cmd = [sys.executable, str(GEN), "glide", "--super", str(SUPER), "--dx", str(case["dx"]),
               "--x0", str(case["x0"]), "--frames", str(case["frames"]), "--dt", str(case["dt"]),
               "--out", str(dump)]
    subprocess.run(cmd, cwd=wdir, check=True, capture_output=True, text=True)
    return dump


def read_csv(path):
    with path.open(newline="") as f:
        return list(csv.DictReader(f))


def tolerance(case, truth):
    n, n0 = case["frames"], SEED_CASE["frames"]
    scale = (case["noise"] / SEED_CASE["noise"]) * (SEED_CASE["dt"] / case["dt"]) \
        * math.sqrt(n0 * (n0**2 - 1) / (n * (n**2 - 1)))
    return max(REL_TOL * truth, ABS_TOL, 3 * SEED_SPREAD * scale)


def evaluate(case, frames, tracks, assignments):
    n = case["frames"]
    expected_frames = set(range(n))
    translating = case["kind"] == "translate"
    anchors = PARTIALS if translating else {"mobile": (case["x0"], 49.443), "static": (0, 49.443)}
    observations = defaultdict(list)
    hits = defaultdict(list)
    appearances = {t["track_id"]: int(t["appearances"]) for t in tracks}
    for a in assignments:
        frame = int(a["source_frame"])
        x, y = float(a["centroid_x"]), float(a["centroid_y"])
        candidates = []
        for label, (x0, y0) in anchors.items():
            if label != "static":
                x0 += frame * case["dx"]
                y0 += frame * case["dy"]
            rx = math.remainder(x - x0, BOX_XY[0])
            ry = math.remainder(y - y0, BOX_XY[1])
            distance = math.hypot(rx, ry)
            if distance <= POSITION_TOL:
                candidates.append((distance, label))
        tid = a["track_id"]
        if not candidates:
            observations[tid].append((frame, None))
            continue
        distance, label = min(candidates)
        hits[frame, label].append((-appearances.get(tid, 0), distance, tid))

    # One physical line per reference position per frame. Prefer its persistent track
    # when DXA also reports nearby short fragments, then use the spatial residual.
    for (frame, label), candidates in hits.items():
        for index, (_, _, tid) in enumerate(sorted(candidates)):
            observations[tid].append((frame, label if index == 0 else None))

    counts = {int(r["track_count"]) for r in frames}
    births = sum(int(r["births"]) for r in frames)
    deaths = sum(int(r["deaths"]) for r in frames)
    frame_ok = ([int(r["source_frame"]) for r in frames] == list(range(n))
                and all(r["status_type"] == "success" for r in frames))
    missing = sum(not hits[f, label] for f in expected_frames for label in anchors)
    rows = []
    complete = set()
    errors, relative, measured = [], [], []
    ok_v = True
    for t in tracks:
        obs = observations.get(t["track_id"], [])
        labels = {label for _, label in obs}
        label = next(iter(labels)) if len(labels) == 1 else None
        covered = (len(obs) == n and {f for f, _ in obs} == expected_frames
                   and int(t["appearances"]) == n and int(t["lifetime_frames"]) == n
                   and int(t["first_frame"]) == 0 and int(t["last_frame"]) == n - 1)
        if covered and label:
            complete.add(label)
        truth = (0.0 if label == "static" else case["v_true"]) if label else None
        v = float(t["velocity"]) if t["velocity"] else math.nan
        error = None
        if math.isfinite(v):
            measured.append(v)
            if truth is not None:
                error = abs(v - truth)
                errors.append(error)
                if truth > 0:
                    relative.append(error / truth)
        ok_v &= error is not None and error <= tolerance(case, truth)
        rows.append(dict(case=case["name"], track_id=t["track_id"], identity=label,
                         burgers_family=t["burgers_family"], lifetime_frames=t["lifetime_frames"],
                         mean_length=t["mean_length"], full_coverage=covered, v_true=truth,
                         v_measured=v if math.isfinite(v) else None, abs_err=error))
    ids = {t["track_id"] for t in tracks}
    ok = (frame_ok and counts == {len(anchors)} and len(tracks) == len(anchors)
          and set(observations) == ids and complete == set(anchors)
          and not missing and not births and not deaths and ok_v)
    summary = dict(case=case["name"], **{k: v for k, v in case.items() if k != "name"},
                   track_counts="/".join(map(str, sorted(counts))), n_tracks=len(tracks),
                   measured_tracks=len(measured), full_identities=len(complete),
                   missing_identity_frames=missing, births=births, deaths=deaths,
                   v_min=min(measured, default=None), v_max=max(measured, default=None),
                   max_abs_err=max(errors, default=None), max_rel_err_moving=max(relative, default=None),
                   tolerance=tolerance(case, case["v_true"]), passed=ok, error="")
    return summary, rows


def run_case(case, threads, keep, directory):
    directory.mkdir(parents=True, exist_ok=True)
    # A retry gets fresh outputs, including the Atomsk temporary.
    wdir = Path(tempfile.mkdtemp(prefix="attempt-", dir=directory))
    dump = wdir / "dump.lammpstrj"
    try:
        generate(case, wdir)
        cmd = [str(OVITO), "--nogui", "--nthreads", str(threads), "--dislocation-track",
               "--dislocation-track-input", str(dump), "--dislocation-track-output", str(wdir / "frames.csv"),
               "--dislocation-track-tracks-output", str(wdir / "tracks.csv"),
               "--dislocation-track-structure", "fcc", "--dislocation-track-structure-method", case["method"],
               "--dislocation-track-time-per-frame", str(case["dt"])]
        with (wdir / "run.log").open("w") as log:
            subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, check=True,
                           env={**os.environ, "QT_QPA_PLATFORM": "offscreen"})
        return evaluate(case, read_csv(wdir / "frames.csv"), read_csv(wdir / "tracks.csv"),
                        read_csv(wdir / "frames_assignments.csv"))
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as exc:
        if isinstance(exc, subprocess.CalledProcessError) and exc.stderr:
            (wdir / "generate.log").write_text(exc.stderr)
        return dict(case=case["name"], **{k: v for k, v in case.items() if k != "name"},
                    passed=False, error=f"{exc} (see {wdir})"), []
    finally:
        if not keep:
            dump.unlink(missing_ok=True)


def write_csv(path, fields, rows):
    tmp = path.with_suffix(".tmp")
    with tmp.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
    tmp.replace(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", nargs="+", choices=[c["name"] for c in CASES])
    ap.add_argument("--jobs", type=int, default=1)
    ap.add_argument("--threads", type=int, default=4)
    ap.add_argument("--keep-dumps", action="store_true")
    ap.add_argument("--list", action="store_true")
    args = ap.parse_args()
    if args.list:
        for c in CASES:
            print(c["name"], c["kind"], c["method"], f"v_true={c['v_true']:.4f} A/ps")
        return 0
    if min(args.jobs, args.threads) < 1:
        ap.error("--threads and --jobs must be positive")
    plugin_dir = ROOT / "build-release/lib/ovito/plugins"
    inputs = [Path(__file__), GEN, SOURCE, SUPER, OVITO, Path.home() / "miniconda3/bin/atomsk",
              *(plugin_dir / name for name in ("CrystalAnalysis.so", "Particles.so", "Core.so"))]
    import numpy as np
    manifest = dict(cases=CASES, threads=args.threads, numpy=np.__version__,
                    sha256={p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs})
    metadata = json.dumps(manifest, sort_keys=True, indent=2)
    version = hashlib.sha256(metadata.encode()).hexdigest()[:16]
    directory = WORK / version
    directory.mkdir(parents=True, exist_ok=True)
    output = BASE / "results/known_matrix" / version
    output.mkdir(parents=True, exist_ok=True)
    selected = [c for c in CASES if not args.only or c["name"] in args.only]
    with (directory / "lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        (output / "manifest.json").write_text(metadata + "\n")
        records = {}
        for c in CASES:
            path = directory / c["name"] / "result.json"
            if path.exists():
                records[c["name"]] = json.loads(path.read_text())
        todo = [c for c in selected if c["name"] not in records or records[c["name"]][0]["error"]]
        print(f"{len(todo)} casos por correr; resultados en {output}", flush=True)
        with ThreadPoolExecutor(args.jobs) as pool:
            tasks = {pool.submit(run_case, c, args.threads, args.keep_dumps, directory / c["name"]): c
                     for c in todo}
            for future in as_completed(tasks):
                name = tasks[future]["name"]
                result = future.result()
                path = directory / name / "result.json"
                tmp = path.with_suffix(".tmp")
                tmp.write_text(json.dumps(result, allow_nan=False))
                tmp.replace(path)
                records[name] = result
                summary = result[0]
                print(name, summary["error"] or ("OK" if summary["passed"] else "fuera de criterio"), flush=True)
        summaries, rows = [], []
        for c in CASES:
            if c["name"] in records:
                summary, detail = records[c["name"]]
                summaries.append(summary)
                rows.extend(detail)
        fields = list(dict.fromkeys(k for s in summaries for k in s))
        write_csv(output / "summary.csv", fields, summaries)
        write_csv(output / "tracks.csv", ["case", "track_id", "identity", "burgers_family", "lifetime_frames",
                  "mean_length", "full_coverage", "v_true", "v_measured", "abs_err"], rows)
        return int(any(not records[c["name"]][0]["passed"] for c in selected))


if __name__ == "__main__":
    sys.exit(main())
