import argparse
import os
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

import pandas as pd

from audit_glass import read_dump
from run_calib_cases import cases
from sweep_calib import DATADIR, PARAMS, REPO, scores


def evaluate(name, params, ovito, work):
    dump = DATADIR / f"{name}.dump"
    summary = work / f"{name}_summary.csv"
    labels = work / f"{name}_labels.csv"
    subprocess.run([ovito, "--nogui", "--nthreads", "2", "--amorphous-regions-run", dump,
                    "--amorphous-regions-summary", summary, "--amorphous-regions-out", labels],
                   env=dict(os.environ, QT_QPA_PLATFORM="offscreen"), check=True)
    report = scores(pd.read_csv(summary)).iloc[0]
    coords, _, _ = read_dump(dump)
    atoms = pd.read_csv(labels).set_index("id")
    if not atoms.index.is_unique or not coords.index.sort_values().equals(atoms.index.sort_values()):
        raise ValueError(f"{name}: inconsistent particle IDs")
    atoms = atoms.loc[coords.index]
    if not atoms.input_type.equals(coords.type) or set(coords.type) != {1, 2}:
        raise ValueError(f"{name}: inconsistent preparation labels")
    if not (atoms.structure == 2).equals(atoms.region > 0):
        raise ValueError(f"{name}: inconsistent region labels")
    for t, group in atoms.groupby("input_type"):
        counts = [len(group), (group.structure == 2).sum(), (group.ptm == 0).sum()]
        cols = [f"n_type{t}", f"amorphous_type{t}", f"ptm_other_type{t}"]
        if counts != report[cols].tolist():
            raise ValueError(f"{name}: inconsistent counts for input type {t}")
    inside = atoms[atoms.input_type == 2]
    cols = PARAMS + ["n_type1", "n_type2", "amorphous_type2", "amorphous_type1", "recall", "precision", "f1",
                     "ptm_other_type2", "ptm_other_type1", "ptm_recall", "ptm_precision", "ptm_f1",
                     "region_count", "largest_region"]
    return dict(case=name, radius_A=params["radius"], target_T_K=params["temp"], **report[cols].to_dict(),
                ptm_fcc_type2=(inside.ptm == 1).sum(), ptm_hcp_type2=(inside.ptm == 2).sum(),
                max_depth=atoms.depth.max(), unreachable=(atoms.depth < 0).sum())


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    parser.add_argument("--ovito", type=Path, default=REPO / "build-release/bin/ovito")
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        rows = [evaluate(name, params, args.ovito, Path(tmp)) for name, params in cases()
                if name.startswith("sphere_")]
    pd.DataFrame(rows).to_csv(args.output, index=False, float_format="%.8f")


if __name__ == "__main__":
    main()
