#!/usr/bin/env python3
import argparse
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import pandas as pd
from run_calib_cases import cases

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
DATADIR = ROOT / "data" / "calib_Au"
RESULTS = ROOT / "results" / "calib_Au"

GRID = {
    "cutoff": [3.5],
    "connectionThreshold": [0.5, 0.6, 0.7],
    "minConnectedBonds": [5, 6, 7, 8, 9],
    "minDepth": [2, 3, 4],
    "minRegionSize": [50],
    "minCoordination": [10],
}
PARAMS = list(GRID)


def evaluate(dump, ovito, outdir):
    summary = outdir / f"{dump.stem}.csv"
    summary.unlink(missing_ok=True)
    cmd = [ovito, "--nogui", "--amorphous-regions-run", str(dump), "--amorphous-regions-summary", str(summary)]
    for name, values in GRID.items():
        cmd += ["--amorphous-regions-set", f"{name}={','.join(str(v) for v in values)}"]
    subprocess.run(cmd, check=True, capture_output=True)
    return pd.read_csv(summary)


def scores(table):
    table = table.copy()
    table["case"] = table["file"].str.replace(".dump", "", regex=False)
    table["positive"] = table["n_type2"] > 0
    table["fp_rate"] = table["amorphous_type1"] / table["n_type1"]
    table["recall"] = (table["amorphous_type2"] / table["n_type2"]).where(table["positive"])
    table["ptm_fp_rate"] = table["ptm_other_type1"] / table["n_type1"]
    table["ptm_recall"] = (table["ptm_other_type2"] / table["n_type2"]).where(table["positive"])
    for predicted, prefix in [("amorphous", ""), ("ptm_other", "ptm_")]:
        tp = table[f"{predicted}_type2"]
        total = tp + table[f"{predicted}_type1"]
        table[prefix + "precision"] = tp.div(total.where(total > 0)).where(table["positive"])
        table[prefix + "f1"] = (2 * tp / (total + table["n_type2"]).where(table["positive"]))
    return table


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ovito", default=str(REPO / "build-release" / "bin" / "ovito"))
    parser.add_argument("--jobs", type=int, default=4)
    args = parser.parse_args()
    expected = {name: params for name, params in cases()}
    dumps = [DATADIR / f"{name}.dump" for name in expected]
    missing = [d.name for d in dumps if not d.is_file()]
    if missing:
        parser.exit(1, "Incomplete calibration. Missing: " + ", ".join(missing) + "\n")
    raw = RESULTS / "raw"
    raw.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(args.jobs) as pool:
        tables = list(pool.map(lambda d: evaluate(d, args.ovito, raw), dumps))
    table = scores(pd.concat(tables, ignore_index=True))
    positive_cases = {name for name, p in expected.items() if p["case"] == "sphere"}
    if (table["positive"] != table["case"].isin(positive_cases)).any():
        raise ValueError("Particle type labels disagree with the calibration case definitions")
    table.to_csv(RESULTS / "sweep.csv", index=False)

    negatives = table[~table["positive"]]
    positives = table[table["positive"]]
    agg = negatives.groupby(PARAMS)["fp_rate"].agg(max_fp="max", mean_fp="mean").join(
        positives.groupby(PARAMS).agg(min_recall=("recall", "min"), mean_recall=("recall", "mean"),
                                      mean_f1=("f1", "mean"))).reset_index()
    agg.sort_values(["max_fp", "mean_f1"], ascending=[True, False]).to_csv(RESULTS / "grid_ranking.csv", index=False)

    ptm = table.drop_duplicates("case")[["case", "positive", "n_type1", "n_type2", "ptm_fp_rate", "ptm_recall", "ptm_precision", "ptm_f1"]]
    ptm.to_csv(RESULTS / "ptm_other_baseline.csv", index=False)


if __name__ == "__main__":
    main()
