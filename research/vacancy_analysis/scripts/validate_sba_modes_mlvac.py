"""Kink's SBA on frames of the ML-VAC project with a known count, against the counts of delaunayvac.

    OMP_NUM_THREADS=1 python3 -B research/vacancy_analysis/scripts/validate_sba_modes_mlvac.py ../ML-VAC paper|tiled|senkov NPROC OUT.csv

paper: the frames of package_paper_v0.3.1.csv with a0 given. tiled: hot Fe repeated 2 and 4 times, lowest support first (TILED frames).
senkov: three frames of an alloy that flowed, without known count. The ML-VAC project is only read. OUT.csv must not exist."""
import os
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
import pandas as pd

ROOT, KIND, PROCS, OUT = Path(sys.argv[1]).resolve(), sys.argv[2], int(sys.argv[3]), Path(sys.argv[4])
TILED = 30
if OUT.exists():
    sys.exit(f"{OUT} exists")
sys.path[:0] = [str(ROOT / "REFERATO0/detector_v3"), str(ROOT / "software/mlvac")]
import cases  # noqa: E402

UNIFIED = ROOT / "REFERATO0/unificado"
KINK = Path("build-release/bin/kink").resolve()


def frame(q):
    if KIND == "senkov":
        z = np.load(ROOT / f"database/senkov_bcc_compression/analisis/{q['frame']}.npz")
        return z["p"], z["L"], 3.4155, "bcc"
    if KIND == "tiled":
        p, L, a0, lattice, _, _ = cases.raw("hot", q["frame"], "none")
        m = np.array([int(v) for v in q["cond"].strip("()[] ").replace(",", " ").split()])
        g = np.stack(np.meshgrid(*map(np.arange, m), indexing="ij"), -1).reshape(-1, 1, 3)
        return (p + g * L).reshape(-1, 3), L * m, a0, lattice
    return cases.raw(q["kind"], q["frame"], q["cond"])[:4]


def one(q, loaded):
    p, L, a0, lattice = loaded
    L, t = np.asarray(L, float), time.time()
    with tempfile.TemporaryDirectory() as folder:
        dump, out = Path(folder) / "a.dump", Path(folder) / "out.txt"
        dump.write_text(f"ITEM: TIMESTEP\n0\nITEM: NUMBER OF ATOMS\n{len(p)}\nITEM: BOX BOUNDS pp pp pp\n" + "".join(f"0 {v:.10g}\n" for v in L)
                        + "ITEM: ATOMS id type x y z\n" + "".join(f"{i + 1} 1 {a:.6g} {b:.6g} {c:.6g}\n" for i, (a, b, c) in enumerate(p)))
        run = subprocess.run([KINK, "--nogui", "--nthreads", "1", "--delaunay-vacancy-run", dump, "--delaunay-vacancy-out", out, "--delaunay-vacancy-lattice", lattice,
                              "--delaunay-vacancy-a0", str(a0), "--delaunay-vacancy-method", "combined"], capture_output=True, text=True,
                             env=os.environ | {"QT_QPA_PLATFORM": "offscreen"})
        log = run.stdout + run.stderr
        got = dict(line.split(" = ", 1) for line in log.splitlines() if " = " in line)
        r = dict(q, atoms=len(p), kink=len(out.read_text().splitlines()) if run.returncode == 0 else None)
    r |= {k: got.get(k) for k in ("mode", "status", "support", "doubtful_count", "delaunay_count", "delaunay_note")}
    return r | dict(error="" if run.returncode == 0 else log[-300:].replace("\n", " "), s=round(time.time() - t, 1))


if KIND == "paper":
    d = pd.read_csv(UNIFIED / "package_paper_v0.3.1.csv")
    d = d[d.a0.notna()].fillna({"cond": "none"}).rename(columns={"n_true": "true", "n": "package", "mode": "package_mode", "status": "package_status"})
    jobs = d[["set", "kind", "frame", "cond", "true", "package", "package_mode", "package_status"]].to_dict("records")
else:
    d = pd.read_csv(UNIFIED / "package_selector.csv")
    d = d[d.group == KIND].rename(columns={"n": "package", "mode": "package_mode", "status": "package_status", "support": "package_support", "doubtful": "package_doubtful"})
    if KIND == "tiled":
        d = d.sort_values("package_support").head(TILED)
    jobs = d[[c for c in ("frame", "cond", "true", "package", "package_mode", "package_status", "package_support", "package_doubtful") if c in d]].to_dict("records")
rows = []
# The frames are loaded in the main thread: some of them use the Python module of OVITO, which crashes in others.
with ThreadPoolExecutor(PROCS) as pool:
    for r in pool.map(one, jobs, [frame(q) for q in jobs]):
        rows.append(r)
        pd.DataFrame(rows).to_csv(OUT, index=False)
t = pd.DataFrame(rows)
t["same"], t["same_mode"], t["exact"] = t.kink == t.package, t["mode"] == t.package_mode, t.kink == t.true
print(f"{len(t)} frames: same count as the package {t.same.sum()}, same mode {t.same_mode.sum()}, same status {(t.status == t.package_status).sum()}, exact {t.exact.sum()}, errors {(t.error != '').sum()}, slowest {t.s.max()} s")
print(t[~t.same | ~t.same_mode | (t.status != t.package_status)].drop(columns=["kind"], errors="ignore").to_string())
