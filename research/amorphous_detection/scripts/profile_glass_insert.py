import argparse

import numpy as np
import pandas as pd
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

from audit_glass import read_dump
from glass_rdf import radial_counts
from sweep_calib import DATADIR, ROOT


def profile(radius):
    name = f"insert_R{radius}_T0"
    coords, pos, box = read_dump(DATADIR / f"{name}.dump")
    labels = pd.read_csv(DATADIR / f"{name}_labels.csv").set_index("id")
    if not labels.index.is_unique or set(labels.index) != set(coords.index):
        raise ValueError("Inconsistent particle IDs")
    labels = labels.loc[coords.index]
    np.testing.assert_array_equal(labels.input_type, coords.type)
    distance = np.linalg.norm(pos - box / 2, axis=1)
    shell = np.floor(distance / 2).astype(int)
    groups = {s: shell == s for s in np.unique(shell)}
    edges = np.linspace(0, 10, 41)
    curves = radial_counts(pos, box, groups, edges)
    refs = {}
    for sample in ["glass", "perfect"]:
        _, ref_pos, ref_box = read_dump(DATADIR / f"{sample}_T0.dump")
        ref = radial_counts(ref_pos, ref_box, {sample: np.ones(len(ref_pos), bool)}, edges)
        refs[sample] = ref.g.to_numpy()
    rows = []
    for s, curve in curves.groupby("group", sort=True):
        mask = groups[s]
        ptm = labels.ptm[mask]
        diff = {key: np.sqrt(np.mean((curve.g.to_numpy()[14:] - val[14:]) ** 2))
                for key, val in refs.items()}
        rows.append(dict(lo_A=2*s, hi_A=2*s+2, atoms=mask.sum(), other=(ptm == 0).mean(),
                         fcc=(ptm == 1).mean(), rms_glass=diff["glass"], rms_fcc=diff["perfect"]))
    table = pd.DataFrame(rows)
    core = ((table.other >= 0.9) & (table.rms_glass < table.rms_fcc)).cummin()
    matrix = ((table.fcc >= 0.95) & (table.rms_fcc < table.rms_glass))[::-1].cummin()[::-1]
    table["zone"] = np.select([core, matrix], ["core", "matrix"], default="unresolved")
    result = ROOT / "results"
    table["amorphous"] = [int((labels.structure[mask] == 2).sum()) for mask in groups.values()]
    table["from_matrix_amorphous"] = [int(((labels.structure == 2) & (coords.type == 1) & mask).sum())
                                      for mask in groups.values()]
    table.to_csv(result / f"{name}_profile.csv", index=False, float_format="%.8f")
    initial = pd.read_csv(DATADIR / f"{name}_initial_labels.csv").set_index("id")
    np.testing.assert_array_equal(initial.sort_index().input_type, labels.sort_index().input_type)
    glass, source, source_box = read_dump(DATADIR / "glass_T0.dump")
    matrix_sites, _, _ = read_dump(DATADIR / "perfect_T0.dump")
    central_ids = matrix_sites.index.max() + glass.index[np.linalg.norm(source - source_box / 2, axis=1) < 10]
    stages = []
    for stage, frame in [("assembled", initial), ("relaxed", labels)]:
        for population, subset in [("central_source_r_lt_10", frame.loc[central_ids]),
                                   ("insert_source", frame[frame.input_type == 2]),
                                   ("matrix_source", frame[frame.input_type == 1])]:
            stages.append(dict(stage=stage, population=population, atoms=len(subset),
                               ptm_other=(subset.ptm == 0).sum(), ptm_fcc=(subset.ptm == 1).sum(),
                               ptm_hcp=(subset.ptm == 2).sum(), amorphous=(subset.structure == 2).sum()))
    pd.DataFrame(stages).to_csv(result / f"{name}_stages.csv", index=False)
    x = table.lo_A + 1
    fig, ax = plt.subplots(figsize=(6.6, 5), layout="constrained")
    for y, label, color, marker in [(table.other, "PTM Other", "#126791", "o"),
                                    (table.amorphous / table.atoms, "Amorphous region", "#BA4B19", "s")]:
        ax.plot(x, y, marker=marker, ms=4, color=color, label=label)
    ax.set(xlabel="Distance from box center (Å)", ylabel="Fraction of atoms", ylim=(-0.04, 1.04))
    ax.xaxis.label.set_size(17)
    ax.yaxis.label.set_size(17)
    ax.tick_params(labelsize=14)
    ax.spines[["top", "right"]].set_visible(False)
    ax.legend(frameon=False, fontsize=13)
    for ext in ["pdf", "png"]:
        fig.savefig(result / f"{name}_profile.{ext}", dpi=300)
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("radius", type=int)
    profile(parser.parse_args().radius)
