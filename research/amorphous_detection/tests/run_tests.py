"""Known-answer tests for the Identify amorphous regions modifier (default parameters).

Runs the batch mode of the Kink binary on the synthetic cases of make_cases.py and on the LAMMPS calibration dumps,
compares each result against the expectation stated below and prints a PASS/FAIL/INFO table. Exit code 1 if any
check fails.

Expectations, fixed before looking at the results:
  NEG   no atom may be Amorphous (crystal, thermal noise up to 0.20 A rms, surfaces, grain boundaries, vacancies,
        voids, dislocation).
  POS   random packing: >= 90 % Amorphous; bulk melt-quenched glass: >= 1 region and >= 50 % Amorphous;
        glass sphere R >= 15 A and glass slab t >= 15 A embedded in the crystal: recall >= 0.5 and precision >= 0.8
        over the inserted (type 2) atoms.
  FAR   in every embedded case, no crystal atom farther than 10 A from the inserted volume is Amorphous.
  INFO  measured without a verdict: stronger noise, smaller spheres and thinner slabs (detection limit), the relaxed
        LAMMPS spheres (they recrystallize, so the preparation label is not a ground truth).
"""
import argparse
import os
import re
import subprocess
import sys
from datetime import date
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
import pandas as pd

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
REPO = ROOT.parents[1]
AMORPHOUS, PTM_OTHER = 2, 0
FAR_MARGIN = 10.0
NEGATIVE_CALIB = ("perfect_T", "film_T", "poly_T", "vacancy_T", "void_T", "edge_T")


def read_positions(path):
    with path.open() as f:
        header = [f.readline() for _ in range(9)]
        bounds = np.array([line.split() for line in header[5:8]], dtype=float)
        data = np.loadtxt(f)
    box = bounds[:, 1] - bounds[:, 0]
    return pd.DataFrame((data[:, 2:5] - bounds[:, 0]) % box, index=data[:, 0].astype(int), columns=list("xyz")), box


def distance_outside(case, pos, box):
    """Distance of each atom to the inserted volume of an embedded case (<= 0 inside), or None."""
    d = pos.to_numpy() - box / 2
    d -= box * np.round(d / box)
    if m := re.fullmatch(r"glass_sphere_R(\d+)", case):
        return np.linalg.norm(d, axis=1) - float(m[1])
    if m := re.fullmatch(r"glass_slab_t(\d+)", case):
        return np.abs(d[:, 2]) - float(m[1]) / 2
    return None


def expectation(case):
    if case in ("fcc_perfect", "fcc_noise_0.10", "fcc_noise_0.20") or case.startswith(NEGATIVE_CALIB):
        return "NEG"
    if case == "random_packing":
        return "POS_FRACTION", 0.90
    if case in ("glass_T0", "glass_repeat_T0"):
        return "POS_FRACTION", 0.50
    if m := re.fullmatch(r"glass_(?:sphere_R|slab_t)(\d+)", case):
        return "POS_EMBEDDED" if int(m[1]) >= 15 else "INFO"
    return "INFO"


def collect_cases(dirs):
    cases = []
    for d in dirs:
        for dump in sorted(d.glob("*.dump")):
            name = dump.stem
            if d.name == "calib_Au" and not (name.startswith(NEGATIVE_CALIB) or name.startswith(("glass_", "sphere_"))):
                continue  # pilots (insert_*, plateau_*) have their own analysis
            cases.append((name, dump))
    return cases


def run_case(ovito, name, dump, work, bulk=None):
    labels = work / f"{name}.csv"
    summary = work / f"{name}_summary.csv"
    subprocess.run([str(ovito), "--nogui", "--nthreads", "4", "--amorphous-regions-run", str(dump),
                    "--amorphous-regions-summary", str(summary), "--amorphous-regions-out", str(labels)],
                   env=dict(os.environ, QT_QPA_PLATFORM="offscreen"), check=True, capture_output=True)
    atoms = pd.read_csv(labels).set_index("id")
    run = pd.read_csv(summary).iloc[0]
    pos, box = read_positions(dump)
    atoms = atoms.loc[pos.index]

    amorphous = atoms.structure == AMORPHOUS
    truth = atoms.input_type == 2
    ptm_other = atoms.ptm == PTM_OTHER
    row = dict(case=name, atoms=len(atoms), inserted=int(truth.sum()), amorphous=int(amorphous.sum()),
               amorphous_frac=amorphous.mean(), regions=int(run.region_count), largest=int(run.largest_region),
               ptm_other=int(ptm_other.sum()), max_depth=int(atoms.depth.max()))
    if truth.any() and not truth.all():
        tp = (amorphous & truth).sum()
        row.update(recall=tp / truth.sum(), precision=tp / amorphous.sum() if amorphous.any() else np.nan,
                   ptm_recall=(ptm_other & truth).sum() / truth.sum(),
                   ptm_precision=(ptm_other & truth).sum() / ptm_other.sum() if ptm_other.any() else np.nan)
    source = dump.with_suffix(".source.csv")
    if bulk is not None and source.exists():
        # Recall over the inserted atoms that are Amorphous in the bulk glass: separates the effect of the interface
        # from the ordered patches the source glass already has.
        glass_id = pd.read_csv(source).set_index("id").glass_id.loc[atoms.index]
        was = truth & glass_id.map(bulk).eq(True)
        row["recall_vs_bulk"] = (amorphous & was).sum() / was.sum() if was.any() else np.nan
    outside = distance_outside(name, pos, box)
    if outside is not None:
        row["far_amorphous"] = int((amorphous & (outside > FAR_MARGIN)).sum())
    return row


def judge(row):
    kind = expectation(row["case"])
    tag = kind if isinstance(kind, str) else kind[0]
    failures = []
    if tag == "NEG" and row["amorphous"]:
        failures.append(f"{row['amorphous']} Amorphous atoms in a negative case")
    if tag == "POS_FRACTION":
        if row["amorphous_frac"] < kind[1]:
            failures.append(f"Amorphous fraction {row['amorphous_frac']:.3f} < {kind[1]}")
        if row["regions"] < 1:
            failures.append("no amorphous region")
    if tag == "POS_EMBEDDED":
        if not row["recall"] >= 0.5:
            failures.append(f"recall {row['recall']:.3f} < 0.5")
        if not row["precision"] >= 0.8:
            failures.append(f"precision {row['precision']:.3f} < 0.8")
    if row.get("far_amorphous", 0) > 0:
        failures.append(f"{row['far_amorphous']} Amorphous crystal atoms > {FAR_MARGIN:g} A from the insert")
    verdict = "FAIL" if failures else ("INFO" if tag == "INFO" else "PASS")
    return dict(check=tag, verdict=verdict, reason="; ".join(failures))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ovito", type=Path, default=REPO / "build-release/bin/ovito")
    parser.add_argument("--cases", type=Path, nargs="+",
                        default=[ROOT / "data/tests", ROOT / "data/calib_Au"])
    parser.add_argument("--glass", type=Path, default=ROOT / "data/calib_Au/glass_T0.dump",
                        help="source glass of make_cases.py, for the recall over atoms already Amorphous in bulk")
    parser.add_argument("--output", type=Path, default=HERE / f"results/results_{date.today()}.csv")
    parser.add_argument("-k", dest="pattern", help="only cases whose name contains this text")
    args = parser.parse_args()

    cases = [c for c in collect_cases([d for d in args.cases if d.is_dir()])
             if not args.pattern or args.pattern in c[0]]
    if not cases:
        sys.exit("No dumps found: run make_cases.py first")
    rows = []
    with TemporaryDirectory() as tmp:
        bulk = None
        if args.glass.exists():
            run_case(args.ovito, "_bulk_glass", args.glass, Path(tmp))
            labels = pd.read_csv(Path(tmp) / "_bulk_glass.csv").set_index("id")
            bulk = labels.structure == AMORPHOUS
        for name, dump in cases:
            row = run_case(args.ovito, name, dump, Path(tmp), bulk)
            row.update(judge(row))
            rows.append(row)
    table = pd.DataFrame(rows)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    table.to_csv(args.output, index=False, float_format="%.4f")

    shown = [c for c in ["verdict", "check", "case", "atoms", "inserted", "amorphous", "amorphous_frac", "recall",
                         "recall_vs_bulk", "precision", "far_amorphous", "regions", "ptm_other", "ptm_recall", "ptm_precision",
                         "reason"] if c in table]
    with pd.option_context("display.width", 250, "display.max_rows", None, "display.max_colwidth", 70):
        print(table[shown].to_string(index=False, float_format=lambda v: f"{v:.3f}", na_rep="-"))
    counts = table.verdict.value_counts()
    print(f"\n{counts.get('PASS', 0)} PASS, {counts.get('FAIL', 0)} FAIL, {counts.get('INFO', 0)} INFO -> {args.output}")
    sys.exit(1 if counts.get("FAIL", 0) else 0)


if __name__ == "__main__":
    main()
