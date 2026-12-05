"""Center-conditioned radial distribution of the Au glass against its perfect FCC control."""
import argparse
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from scipy.spatial import cKDTree

from audit_glass import read_dump, read_glass_labels


def radial_counts(pos, box, groups, edges):
    if 2 * edges[-1] >= min(box):
        raise ValueError("The analysis radius must be smaller than half the shortest box length")
    pairs = cKDTree(pos, boxsize=box).query_pairs(edges[-1], output_type="ndarray")
    left, right = pairs.T
    delta = pos[left] - pos[right]
    delta -= box * np.rint(delta / box)
    distance = np.linalg.norm(delta, axis=1)
    # Each endpoint contributes once when it belongs to the center group.
    shell = np.searchsorted(edges[1:], distance, side="left")
    volume = (4 * np.pi / 3) * np.diff(edges ** 3)
    rows = []
    for name, mask in groups.items():
        mask = np.asarray(mask)
        centers = np.count_nonzero(mask)
        if not centers:
            raise ValueError(f"Empty center group: {name}")
        counts = sum(np.bincount(shell[mask[idx]], minlength=len(volume)) for idx in (left, right))
        g = counts / (centers * (len(pos) / np.prod(box)) * volume)
        rows.append(pd.DataFrame(dict(group=name, centers=centers, r_low=edges[:-1],
                                      r_high=edges[1:], neighbors=counts, g=g)))
    return pd.concat(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ["glass", "labels", "perfect", "csv", "figure"]:
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    coords, pos, box = read_dump(args.glass)
    labels = read_glass_labels(args.labels, coords)
    groups = {
        "Amorfo": labels.structure == 2,
        "Cristalino / PTM reconocido": (labels.structure == 1) & (labels.ptm != 0),
        "Cristalino / PTM Other": (labels.structure == 1) & (labels.ptm == 0),
        "Defecto puntual": labels.structure == 5,
    }
    if not np.all(np.sum(list(groups.values()), axis=0) == 1):
        raise ValueError("The four center groups must partition the glass")
    edges = np.linspace(0, 10, 101)
    glass = radial_counts(pos, box, groups, edges)
    # Integrating through the classifier cutoff must reproduce every group's mean coordination.
    for name, mask in groups.items():
        inside = (glass.group == name) & (glass.r_high <= 3.5)
        assert glass.loc[inside, "neighbors"].sum() == labels.loc[mask, "coordination"].sum()
    _, pos, box = read_dump(args.perfect)
    fcc = radial_counts(pos, box, {"FCC perfecto": np.ones(len(pos), dtype=bool)}, edges)
    data = pd.concat([glass, fcc], ignore_index=True)
    data.to_csv(args.csv, index=False, float_format="%.8f")
    fig, axes = plt.subplots(2, 1, sharex=True, figsize=(8, 6), layout="constrained",
                             gridspec_kw={"height_ratios": [2, 1]})
    for name, frame in data.groupby("group", sort=False):
        ax = axes[1] if name == "FCC perfecto" else axes[0]
        ax.stairs(frame.g, edges, label=f"{name} (n={frame.centers.iloc[0]})")
    for ax in axes:
        ax.set_ylabel("g(r)")
        ax.legend(frameon=False)
        ax.set_xlim(0, 10)
    axes[1].set_xlabel("Distancia r (Å)")
    fig.savefig(args.figure, dpi=180)


if __name__ == "__main__":
    main()
