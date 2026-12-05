#!/usr/bin/env python3
import argparse
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SIMDIR = ROOT / "simulations" / "calib_Au"
DATADIR = ROOT / "data" / "calib_Au"

NEGATIVE = ["perfect", "vacancy", "void", "film", "poly", "edge"]
TEMPS = [0, 300, 600]
SPHERE_RADII = [6, 8, 10, 12, 15, 20]
GLASS_RADIUS = 1000


def cases():
    for case in NEGATIVE:
        for t in TEMPS:
            yield f"{case}_T{t}", {"case": case, "temp": t}
    for r in SPHERE_RADII:
        yield f"sphere_R{r}_T0", {"case": "sphere", "radius": r, "temp": 0}
    for t in (300, 600):
        yield f"sphere_R15_T{t}", {"case": "sphere", "radius": 15, "temp": t}
    yield "glass_T0", {"case": "sphere", "radius": GLASS_RADIUS, "temp": 0}


def run(name, params, threads, lmp):
    if (DATADIR / f"{name}.dump").exists():
        return name, 0
    cmd = [lmp, "-sf", "omp", "-pk", "omp", str(threads), "-in", str(SIMDIR / "in.calib"),
           "-var", "run", name, "-var", "simdir", str(SIMDIR), "-var", "datadir", ".",
           "-log", f"{name}.log", "-screen", "none"]
    for key, value in params.items():
        cmd += ["-var", key, str(value)]
    env = dict(os.environ, OMP_NUM_THREADS=str(threads))
    return name, subprocess.run(cmd, cwd=DATADIR, env=env).returncode


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--threads", type=int, default=6)
    parser.add_argument("--lmp", default="lmp")
    parser.add_argument("--only", nargs="*")
    args = parser.parse_args()
    selected = [(n, p) for n, p in cases() if not args.only or n in args.only]
    with ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(lambda c: run(c[0], c[1], args.threads, args.lmp), selected))
    failed = [n for n, rc in results if rc != 0]
    if failed:
        raise SystemExit("failed: " + " ".join(failed))


if __name__ == "__main__":
    main()
