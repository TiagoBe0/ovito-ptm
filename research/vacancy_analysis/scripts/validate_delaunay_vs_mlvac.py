"""Kink DelaunayVacancyModifier (C++) vs the ML-VAC reference (software/mlvac/mlvac.py) on the labelled Fe cascades.

For each run of ML-VAC/database/fe_bcc_cascade/runs it compares, frame by frame:
  quench, hot              the dumps as they are
  local, rigid, strain     the deformations of score_deformed.py (Phase 0 of the mlvac framework), written to a temporary
                           dump because Kink reads files
Python side = what mlvac.count does: cm.detect_delaunay + cm.detect_local_lattice (a0 = 2.862 A, BCC) and the 2NN
clusters of bcc_geometry.clusters (R_VAC = (1 + sqrt 2) a0 / 2); domain = mlvac.domain (geometric part: a0 from the box
volume and BCC fraction; the species check of mlvac has no counterpart in a generic modifier).
C++ side = ovito --nogui --delaunay-vacancy-run with --delaunay-vacancy-a0 2.862 (same a0 as Python).
Checks: same number of sites, every site matched one-to-one within 0.25 A (max distance reported), identical cluster partition, same domain flag.
Also the ground truth (empty-site WS vacancies of labels.npz) for the undeformed frames: TP / FP / FN by position.

Usage (from the repo root): python3 research/vacancy_analysis/scripts/validate_delaunay_vs_mlvac.py --ovito build-release/bin/ovito
Output: research/vacancy_analysis/results/delaunay_vs_mlvac/frames.csv and a summary on stdout.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from multiprocessing import Pool
from pathlib import Path

import numpy as np
import pandas as pd
from scipy.optimize import linear_sum_assignment
from scipy.spatial import cKDTree

MLVAC = Path.home() / "Documents/ML-VAC"
CASC = MLVAC / "database/fe_bcc_cascade"
A0 = 2.862
R_MATCH_IMPL = 0.25  # C++ vs Python: same sites (< a0 / 10); the local lattice fit gathers atoms slightly differently
R_MATCH_TRUTH = 1.2  # detection vs truth, as in score_deformed.py
DEFORM = [("local", 0.25), ("local", 0.5), ("local", 1.0), ("rigid", 0.5), ("strain", -0.02), ("strain", 0.02)]

parser = argparse.ArgumentParser()
parser.add_argument("--ovito", required=True)
parser.add_argument("--out", default="research/vacancy_analysis/results/delaunay_vs_mlvac")
parser.add_argument("--nproc", type=int, default=6)
parser.add_argument("--limit", type=int, default=0, help="only the first N runs (smoke test)")
parser.add_argument("--no-deform", action="store_true")


def setup_imports():
    for p in (MLVAC / "software", MLVAC / "software/abtem_vac", MLVAC / "software/mlvac", CASC):
        sys.path.insert(0, str(p))
    argv, sys.argv = sys.argv, sys.argv[:1]  # compare_methods parses argv on import
    import compare_methods as cm
    sys.argv = argv
    return cm


def write_dump(path, pos, L):
    with open(path, "w") as f:
        f.write(f"ITEM: TIMESTEP\n0\nITEM: NUMBER OF ATOMS\n{len(pos)}\nITEM: BOX BOUNDS pp pp pp\n")
        for d in range(3):
            f.write(f"0 {float(L[d]):.10f}\n")
        f.write("ITEM: ATOMS id type x y z\n")
        np.savetxt(f, np.column_stack([np.arange(1, len(pos) + 1), np.ones(len(pos)), pos]), fmt="%d %d %.10f %.10f %.10f")


def box_lo(dump):
    with open(dump) as f:
        head = [next(f) for _ in range(8)]
    return np.array([float(l.split()[0]) for l in head[5:8]])


def run_cpp(ovito, dump):
    with tempfile.NamedTemporaryFile(suffix=".txt") as out:
        r = subprocess.run([ovito, "--nogui", "--delaunay-vacancy-run", str(dump), "--delaunay-vacancy-out", out.name,
                            "--delaunay-vacancy-a0", str(A0)], capture_output=True, text=True,
                           env=dict(os.environ, QT_QPA_PLATFORM="offscreen", OMP_NUM_THREADS="2"))
        if r.returncode:
            raise RuntimeError(f"ovito failed on {dump}: {r.stderr[-500:]}")
        a = np.loadtxt(out.name, ndmin=2)
    line = next(l for l in r.stderr.splitlines() if "Delaunay vacancy: frame" in l)
    in_domain = "in_domain true" in line
    frac = float(line.split("lattice_fraction")[1].split()[0])
    return (a[:, :3] - box_lo(dump), a[:, 3].astype(int)) if len(a) else (np.zeros((0, 3)), np.zeros(0, int)), in_domain, frac


def match(a, b, L, r):
    """One-to-one Hungarian matching by periodic distance; returns matched index pairs within r."""
    if len(a) == 0 or len(b) == 0:
        return np.zeros((0, 2), int)
    d = a[:, None] - b[None]
    d -= L * np.round(d / L)
    D = np.linalg.norm(d, axis=2)
    i, j = linear_sum_assignment(D)
    ok = D[i, j] < r
    return np.column_stack([i[ok], j[ok]])


def same_partition(la, lb, pairs):
    """True if the matched sites are grouped identically (cluster labels are a bijection)."""
    fwd, bwd = {}, {}
    for i, j in pairs:
        if fwd.setdefault(la[i], lb[j]) != lb[j] or bwd.setdefault(lb[j], la[i]) != la[i]:
            return False
    return True


def frames_of(rdir, deform):
    cm = setup_imports()
    from fe_bcc_eval import read_dump
    from score_deformed import transform, wrap
    out = []
    for kind in ("quench", "hot"):
        step, L, pos = read_dump(str(rdir / f"dump.{kind}"))
        out.append((kind, 0.0, rdir / f"dump.{kind}", pos % L, L, True))
    if deform:
        lab = np.load(rdir / "labels.npz")
        _, L, pos = read_dump(str(rdir / "dump.quench"))
        v = lab["vac_pos"]
        c = v[0] + (v - v[0] - L * np.round((v - v[0]) / L)).mean(axis=0)
        for mode, amp in DEFORM:
            p, Lt = transform(pos, mode, amp, c, L[0] / 6, L)
            out.append((mode, amp, None, wrap(p, Lt), Lt, False))
    return cm, out


def compare_run(job):
    rdir, ovito, deform = job
    os.environ["OMP_NUM_THREADS"] = "1"
    cm, frames = frames_of(rdir, deform)
    from bcc_geometry import R_VAC, clusters
    from mlvac import domain
    lab = np.load(rdir / "labels.npz")
    truth = np.mod(lab["vac_pos"][lab["vac_empty"]] - 0.0, lab["box_L"])
    rows = []
    for kind, amp, path, pos, L, has_truth in frames:
        cen, _ = cm.detect_delaunay(pos, L, cm.delaunay_threshold(A0, "bcc"))
        vp = cm.detect_local_lattice(pos, L, cen, A0, "bcc")
        lp = clusters(vp, L, R_VAC)
        dom = domain(pos, L, A0)
        with tempfile.TemporaryDirectory() as tmp:
            if path is None:
                path = Path(tmp) / "frame.dump"
                write_dump(path, pos, L)
            (vc, lc), cpp_dom, cpp_frac = run_cpp(ovito, path)
        pairs = match(vp, vc, L, R_MATCH_IMPL)
        dmax = float(np.max(np.linalg.norm((d := vp[:, None] - vc[None]) - L * np.round(d / L), axis=2).min(axis=1))) if len(vp) and len(vc) else 0.0
        row = dict(run=f"{rdir.parent.name}/{rdir.name}", frame=kind, amp=amp, n_py=len(vp), n_cpp=len(vc), n_matched=len(pairs), dmax=round(dmax, 4),
                   nclu_py=len(np.unique(lp)), nclu_cpp=len(np.unique(lc)),
                   same_partition=len(pairs) == len(vp) == len(vc) and same_partition(lp, lc, pairs),
                   dom_py=dom["in_domain"], dom_cpp=cpp_dom, bccfrac_py=dom["bcc_fraction"], bccfrac_cpp=round(cpp_frac, 4))
        if has_truth:
            # labels.npz positions are relative to box_lo like read_dump's, so they compare directly.
            tp = len(match(truth, vc, L, R_MATCH_TRUTH))
            row.update(n_true=len(truth), tp_cpp=tp, fp_cpp=len(vc) - tp, fn_cpp=len(truth) - tp)
        rows.append(row)
    return rows


def main():
    args = parser.parse_args()
    runs = sorted(CASC.glob("runs/E*/run_*"))
    if args.limit:
        runs = runs[:args.limit]
    ovito = str(Path(args.ovito).resolve())
    with Pool(args.nproc) as p:
        df = pd.DataFrame([r for rows in p.imap_unordered(compare_run, [(r, ovito, not args.no_deform) for r in runs]) for r in rows])
    df = df.sort_values(["run", "frame", "amp"])
    os.makedirs(args.out, exist_ok=True)
    df.to_csv(Path(args.out) / "frames.csv", index=False)
    df["identical"] = (df.n_py == df.n_cpp) & (df.n_matched == df.n_py) & df.same_partition
    df["dom_agree"] = df.dom_py == df.dom_cpp
    g = df.groupby(["frame", "amp"]).agg(frames=("run", "size"), identical=("identical", "sum"), dom_agree=("dom_agree", "sum"),
                                         vac_py=("n_py", "sum"), vac_cpp=("n_cpp", "sum"), clu_py=("nclu_py", "sum"),
                                         clu_cpp=("nclu_cpp", "sum"), in_domain_cpp=("dom_cpp", "sum"), dmax_A=("dmax", "max"))
    print(g.to_string())
    t = df.dropna(subset=["n_true"]).groupby("frame")[["n_true", "tp_cpp", "fp_cpp", "fn_cpp"]].sum()
    print("\nC++ vs truth (empty-site WS vacancies, labels.npz):\n" + t.to_string())
    bad = df[~df.identical | ~df.dom_agree]
    if len(bad):
        print("\nFrames that differ:\n" + bad.to_string())


if __name__ == "__main__":
    main()
