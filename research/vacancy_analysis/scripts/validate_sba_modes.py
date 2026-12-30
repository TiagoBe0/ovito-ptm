"""Compare Kink's SBA with the reference of delaunayvac made by make_sba_modes_reference.py.

    python3 research/vacancy_analysis/scripts/validate_sba_modes.py [--kink build-release/bin/kink]

Run it from the checkout root, with NumPy and SciPy. Counts, mode, status and warnings about Delaunay must agree. Positions must too, within
1.2 A, except at 900 K, where the package itself moves the empty sites by several A if a0 changes by one part in 10^7 (8 of 40 stay).
Exit code 1 if a check fails."""
import argparse
import gzip
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from scipy.optimize import linear_sum_assignment

# Sites that Kink finds and the reference does not. The package finds this one too if a0 changes by one part in 10^5.
KNOWN = {"fe_flowed": [[30.52, 33.45, 39.08]]}
HERE = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("--kink", default="build-release/bin/kink")
kink = Path(parser.parse_args().kink).resolve()
reference = json.loads((HERE / "results/sba_modes/reference.json").read_text())["cases"]
failed = False
for name, ref in reference.items():
    dump = HERE / f"datasets/sba_modes/{name}.dump.gz"
    with gzip.open(dump, "rt") as f:
        L = np.array([float(line.split()[1]) for line in [next(f) for _ in range(8)][5:]])
    with tempfile.TemporaryDirectory() as folder:
        out = Path(folder) / "sites.txt"
        run = subprocess.run([kink, "--nogui", "--nthreads", "2", "--delaunay-vacancy-run", dump, "--delaunay-vacancy-out", out, "--delaunay-vacancy-lattice",
                              ref["lattice"], "--delaunay-vacancy-a0", str(ref["a0"]), "--delaunay-vacancy-method", "combined"], capture_output=True, text=True,
                             env=os.environ | {"QT_QPA_PLATFORM": "offscreen"}, timeout=600)
        log = run.stdout + run.stderr
        if run.returncode:
            print(f"FAIL {name}: exit code {run.returncode}\n{log[-1500:]}")
            failed = True
            continue
        text = out.read_text()
    sites = np.array([line.split()[:3] for line in text.splitlines()], float).reshape(-1, 3)
    got = dict(line.split(" = ", 1) for line in log.splitlines() if " = " in line)
    true = np.loadtxt(HERE / f"results/sba_modes/{name}.sites.txt", ndmin=2)
    true = true[true[:, 3] > 0, :3]
    known = np.array(KNOWN.get(name, [])).reshape(-1, 3)
    if len(known):
        print(f"     {name}: the reference lacks {known.tolist()}, see KNOWN")
        true = np.r_[true, known]
    d = sites[:, None] - true[None]
    d = np.linalg.norm(d - L * np.rint(d / L), axis=2)
    i, j = linear_sum_assignment(np.minimum(d, 1.2))
    ok = d[i, j] < 1.2
    same = int(ok.sum())
    wide = bool(ref["stages"].get("torn"))
    delaunay = int(got["delaunay_count"]) if "delaunay_count" in got else None
    checks = dict(count=len(sites) == ref["vacancies"] + len(known), mode=got["mode"] == ref["mode"], status=got["status"] == ref["status"],
                  support=abs(float(got["support"]) - ref["stages"]["support"]) < .01, doubtful=int(got.get("doubtful_count", 0)) == ref["doubtful"],
                  delaunay=delaunay == ref["delaunay"], wide=("too wide" in got.get("delaunay_note", "")) == wide,
                  sites="900K" in name or same == len(true) == len(sites))
    bad = [k for k, v in checks.items() if not v]
    failed |= bool(bad)
    print(f"{'FAIL' if bad else 'PASS'} {name}: {len(sites)} of {ref['vacancies']} (removed {ref['removed']}), {same} at the same place, {got['mode']}, {got['status']}, "
          f"support {float(got['support']):.3f} of {ref['stages']['support']:.3f}, doubtful {got.get('doubtful_count', 0)} of {ref['doubtful']}, "
          f"Delaunay {delaunay} of {ref['delaunay']}" + (f" | differs in: {', '.join(bad)}" if bad else ""))
    if "900K" not in name:
        for who, points, matched in (("only Kink", sites, i[ok]), ("only package", true, j[ok])):
            for p in np.delete(points, matched, 0):
                print(f"     {who}: {p.round(2).tolist()}")
sys.exit(failed)
