"""Parity of the Kink port of CSaransh (CSaranshDefectModifier) with the original csaransh-pp binary.

Every frame of ML-VAC/database/fe_bcc_vac (--dataset vac, a0 2.866, vacancies only) or every quenched and hot frame
of the 120 Fe cascades of ML-VAC/database/fe_bcc_cascade/runs (--dataset cascade, a0 2.862, Frenkel pairs) is written
as csaransh_vac/run_csaransh.py writes it (positions shifted by a0/4 and wrapped, LAMMPS dump "id x y z" plus the .in
file with latticeConstant and offset), then analyzed by csaransh-pp and by `kink --nogui --csaransh-run` on the same
file. A frame counts as identical only if both sides
  - succeed with the same defect list (same order, same flags and cluster ids, coordinates equal at the 6 significant
    digits of the csaransh-pp JSON) and the same n_defects, n_clusters, max_cluster_size_I/V, in_cluster_I/V and
    clusterSizes; or
  - reject the frame with the same kind of error (csaransh-pp writes no frame then; its stderr names the error).
Crashes, timeouts and unknown errors never count as identical. Unreadable (truncated) dumps are listed and counted
separately.

Run from the repo root:
  python3 research/vacancy_analysis/scripts/csaransh_parity.py --port build-release/bin/kink [--dataset vac|cascade]
      [--sb] [--sc] [--sd] [--sz] [--pt F] [--limit N]
The switches are those of csaransh-pp: --sb keep boundary defects; --sc skip the safe-run checks (the ML-VAC benchmark
run_csaransh.py uses "-sm -sc"; -sm does not change the detection); --sd no pairs for displaced atoms; --sz drop fully
recombined clusters; --pt displacement threshold factor.
Writes research/vacancy_analysis/results/csaransh_parity_DATASET[_sb][_sc][_sd][_sz][_ptF][_limN].csv, also when the
run is interrupted.
"""
import argparse
import csv
import glob
import json
import os
import subprocess
import sys
import tempfile

import numpy as np

ML_VAC = os.path.expanduser("~/Documents/ML-VAC")
CSARANSH = os.path.join(ML_VAC, "software", "csaransh", "csaransh_pp", "_build", "csaransh-pp")
DATASETS = {
    "vac": (2.866, os.path.join(ML_VAC, "database", "fe_bcc_vac", "nvac_*", "seed_*", "dump.fe_bcc.*")),
    "cascade": (2.862, os.path.join(ML_VAC, "database", "fe_bcc_cascade", "runs", "E*", "run_*", "dump.[hq]*")),
}
RESULTS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "results")
TIMEOUT = 900   # seconds per program and frame

# Error kinds by a distinctive part of their message (csaransh-pp errToStr and CSaransh::errorText).
ERROR_KINDS = [("too many vacancies", "vac"), ("too many interstitials", "sia"), ("too many defects for a crystal", "limit"),
               ("too many defects", "defect"), ("threshold based", "thresh"), ("huge difference", "siavacdiff")]


def error_kind(text):
    low = text.lower()
    return next((kind for key, kind in ERROR_KINDS if key in low), "unknown")


def read_positions(path):
    with open(path) as f:
        lines = [f.readline() for _ in range(9)]
    n = int(lines[3])
    lo = np.array([float(lines[5 + d].split()[0]) for d in range(3)])
    L = np.array([float(lines[5 + d].split()[1]) for d in range(3)]) - lo
    pos = np.loadtxt(path, skiprows=9, usecols=(2, 3, 4), max_rows=n, ndmin=2)
    if len(pos) != n:
        raise ValueError(f"{len(pos)} of {n} atoms")
    return np.mod(pos - lo, L), L


def write_frame(wd, pos, L, a0):
    shift = a0 / 4
    pos = np.mod(pos + shift, L)
    with open(os.path.join(wd, "frame.xyz"), "w") as f:
        f.write(f"ITEM: TIMESTEP\n0\nITEM: NUMBER OF ATOMS\n{len(pos)}\nITEM: BOX BOUNDS pp pp pp\n")
        f.writelines(f"0.0 {l}\n" for l in L)
        f.write("ITEM: ATOMS id x y z\n")
        np.savetxt(f, np.column_stack([np.arange(1, len(pos) + 1), pos]), fmt="%d %.5f %.5f %.5f")
    with open(os.path.join(wd, "frame.in"), "w") as f:
        f.write(f"LAMMPS-XYZ\nsubstrate = Fe\nlatticeConstant = {a0}\nncell = {int(round(L[0] / a0))}\n"
                f"recen = 1\noffset = {shift}\n")


def g6(x):
    return f"{float(x):.6g}"


def run(args, cwd=None):
    """Return (status, CompletedProcess or None); status is 'ok', 'crash' or 'timeout'."""
    try:
        p = subprocess.run(args, cwd=cwd, capture_output=True, text=True, timeout=TIMEOUT,
                           env={**os.environ, "QT_QPA_PLATFORM": "offscreen"})
    except subprocess.TimeoutExpired:
        return "timeout", None
    return ("ok" if p.returncode == 0 else "crash"), p


def reference(wd, a):
    flags = (["-sb"] if a.sb else []) + (["-sc"] if a.sc else []) + (["-sd"] if a.sd else []) + \
            (["-sz"] if a.sz else []) + (["-pt", str(a.pt)] if a.pt is not None else [])
    st, p = run([CSARANSH, *flags, "-ln", "-o", "out.json", "frame.xyz"], cwd=wd)
    out = os.path.join(wd, "out.json")
    if st != "ok" or not os.path.exists(out):
        return st if st != "ok" else "crash", [], {}
    with open(out) as f:
        data = json.load(f)["data"]
    if not data:     # csaransh-pp writes no frame when the detection raises an error; stderr names it
        msg = next((l for l in p.stderr.splitlines() if l.startswith("Error:")), "")
        return "error:" + error_kind(msg), [], {}
    d = data[0]
    rows = [(g6(c[0]), g6(c[1]), g6(c[2]), int(c[3]), int(c[4]), int(c[5])) for c in d["coords"]]
    summary = {k: int(d[k]) for k in ("n_defects", "n_clusters", "max_cluster_size_I", "max_cluster_size_V")}
    summary.update({k: g6(d[k]) for k in ("in_cluster_I", "in_cluster_V")})
    summary["clusterSizes"] = {int(k): int(v) for k, v in d["clusterSizes"].items()}
    return "ok", rows, summary


def port(wd, a, exe, a0):
    out = os.path.join(wd, "port.txt")
    args = [exe, "--nogui", "--csaransh-run", os.path.join(wd, "frame.xyz"), "--csaransh-a0", str(a0), "--csaransh-out", out,
            "--csaransh-faithful"]     # parity with the original, flaws included; the port corrects them by default
    args += (["--csaransh-keep-boundary"] if a.sb else []) + ([] if a.sc else ["--csaransh-safe-checks"]) + \
            (["--csaransh-no-threshold-defects"] if a.sd else []) + (["--csaransh-filter-zero"] if a.sz else []) + \
            (["--csaransh-threshold", str(a.pt)] if a.pt is not None else [])
    st, _ = run(args)
    if st != "ok" or not os.path.exists(out):
        return st if st != "ok" else "crash", [], {}
    with open(out) as f:
        lines = f.read().splitlines()
    if lines and lines[0].startswith("ERROR"):
        return "error:" + error_kind(lines[0]), [], {}
    if not lines or not lines[-1].startswith("SUMMARY"):
        return "crash", [], {}
    rows = []
    for line in lines[:-1]:
        v = line.split()
        if len(v) != 6:
            return "crash", [], {}
        rows.append((g6(v[0]), g6(v[1]), g6(v[2]), int(v[3]), int(v[4]), int(v[5])))
    kv = dict(item.split("=", 1) for item in lines[-1].split()[1:])
    summary = {k: int(kv[k]) for k in ("n_defects", "n_clusters", "max_cluster_size_I", "max_cluster_size_V")}
    summary.update({k: g6(kv[k]) for k in ("in_cluster_I", "in_cluster_V")})
    summary["clusterSizes"] = {int(i): int(n) for i, n in (c.split(":") for c in kv["clusterSizes"].split(",") if c)}
    return "ok", rows, summary


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", required=True, help="kink executable")
    ap.add_argument("--dataset", choices=sorted(DATASETS), default="vac")
    ap.add_argument("--sb", action="store_true", help="do not ignore boundary defects (csaransh-pp -sb)")
    ap.add_argument("--sc", action="store_true", help="skip the safe-run checks (csaransh-pp -sc)")
    ap.add_argument("--sd", action="store_true", help="no pairs for displaced atoms (csaransh-pp -sd)")
    ap.add_argument("--sz", action="store_true", help="drop fully recombined clusters (csaransh-pp -sz)")
    ap.add_argument("--pt", type=float, help="displacement threshold factor (csaransh-pp -pt)")
    ap.add_argument("--limit", type=int, default=0, help="every k-th frame so that at most N frames are used")
    a = ap.parse_args()
    for exe in (CSARANSH, a.port):
        if not os.access(exe, os.X_OK):
            sys.exit(f"not executable: {exe}")
    a0, pattern = DATASETS[a.dataset]
    paths = sorted(glob.glob(pattern))
    if not paths:
        sys.exit(f"no frames match {pattern}")
    if a.limit and len(paths) > a.limit:
        paths = paths[::int(np.ceil(len(paths) / a.limit))]
    suffix = "".join(f"_{s}" for s in ("sb", "sc", "sd", "sz") if getattr(a, s))
    suffix += (f"_pt{a.pt:g}" if a.pt is not None else "") + (f"_lim{a.limit}" if a.limit else "")
    os.makedirs(RESULTS, exist_ok=True)
    out_csv = os.path.join(RESULTS, f"csaransh_parity_{a.dataset}{suffix}.csv")
    base = os.path.join(ML_VAC, "database")
    exe = os.path.abspath(a.port)
    rows, unreadable = [], []
    try:
        for k, path in enumerate(paths):
            frame = os.path.relpath(path, base)
            try:
                pos, L = read_positions(path)
            except (ValueError, IndexError) as e:
                print(f"UNREADABLE {frame}: {e}")
                unreadable.append(frame)
                continue
            with tempfile.TemporaryDirectory() as wd:
                write_frame(wd, pos, L, a0)
                rs, ref, rsum = reference(wd, a)
                ps, got, psum = port(wd, a, exe, a0)
            comparable = rs == "ok" or (rs.startswith("error:") and not rs.endswith("unknown"))
            same = comparable and rs == ps and ref == got and rsum == psum
            first = next((i for i, (x, y) in enumerate(zip(ref, got)) if x != y), min(len(ref), len(got)))
            rows.append({"frame": frame, "ref_status": rs, "port_status": ps, "ref_defects": len(ref),
                         "port_defects": len(got), "ref_surv_vac": sum(1 for d in ref if d[3] == 0 and d[5] == 1),
                         "ref_surv_sia": sum(1 for d in ref if d[3] == 1 and d[5] == 1),
                         "ref_clusters": rsum.get("n_clusters", ""), "summary_equal": int(rsum == psum),
                         "identical": int(same), "first_difference": "" if same else first})
            if not same:
                print(f"DIFF {frame}: {rs}/{ps}, {len(ref)} vs {len(got)} defects, first difference at {first}:"
                      f" {ref[first] if first < len(ref) else None} vs {got[first] if first < len(got) else None};"
                      f" summary equal {rsum == psum}")
            if (k + 1) % 50 == 0:
                print(f"{k + 1}/{len(paths)} frames, {sum(r['identical'] for r in rows)} identical", flush=True)
    finally:
        if rows:
            with open(out_csv, "w", newline="") as f:
                w = csv.DictWriter(f, fieldnames=list(rows[0]))
                w.writeheader()
                w.writerows(rows)
    n_same = sum(r["identical"] for r in rows)
    statuses = {}
    for r in rows:
        statuses[r["ref_status"]] = statuses.get(r["ref_status"], 0) + 1
    print(f"{n_same}/{len(rows)} frames identical (reference status {statuses}), {len(unreadable)} unreadable -> {out_csv}")
    sys.exit(0 if rows and n_same == len(rows) else 1)


if __name__ == "__main__":
    main()
