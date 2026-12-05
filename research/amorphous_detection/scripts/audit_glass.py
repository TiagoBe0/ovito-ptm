"""Cross-check the single-frame periodic Au glass with the default OVITO batch export."""
import argparse
import csv
import sys
from pathlib import Path

import numpy as np
import pandas as pd
from scipy.spatial import cKDTree


def read_dump(path):
    with path.open() as f:
        header = [f.readline().strip() for _ in range(9)]
        if header[4] != "ITEM: BOX BOUNDS pp pp pp" or header[8] != "ITEM: ATOMS id type x y z":
            raise ValueError("Expected the orthorhombic periodic calibration dump")
        bounds = np.array([line.split() for line in header[5:8]], dtype=float)
        coords = pd.read_csv(f, sep=r"\s+", names=["id", "type", "x", "y", "z"]).set_index("id")
    if len(coords) != int(header[3]) or not coords.index.is_unique:
        raise ValueError("Inconsistent dump particle count or IDs")
    box = bounds[:, 1] - bounds[:, 0]
    pos = (coords[["x", "y", "z"]].to_numpy() - bounds[:, 0]) % box
    return coords, pos, box


def read_glass_labels(path, coords):
    labels = pd.read_csv(path).set_index("id")
    if (not labels.index.is_unique
            or not coords.index.sort_values().equals(labels.index.sort_values())):
        raise ValueError("Inconsistent particle IDs or count")
    labels = labels.loc[coords.index]
    if not np.all((coords["type"] == 2) & (labels.input_type == 2)):
        raise ValueError("Expected the entirely melted calibration case")
    return labels


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dump", type=Path)
    parser.add_argument("labels", type=Path)
    args = parser.parse_args()
    coords, pos, box = read_dump(args.dump)
    labels = read_glass_labels(args.labels, coords)
    pairs = cKDTree(pos, boxsize=box).query_pairs(3.5, output_type="ndarray")
    left, right = pairs.T
    degree = np.bincount(pairs.ravel(), minlength=len(coords))
    np.testing.assert_array_equal(degree, labels.coordination)
    outside = (labels.region == 0).to_numpy()
    np.testing.assert_array_equal(outside, labels.structure != 2)
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["group", "atoms", "ptm_other", "ptm_matched", "depth_min", "depth_max",
                     "neighbor_ends", "neighbor_ends_outside", "fraction_neighbors_outside"])
    for name, mask in [("inside", ~outside), ("outside", outside), ("outside_crystalline", outside & (labels.structure == 1)),
                       ("outside_point", outside & (labels.structure == 5))]:
        mask = np.asarray(mask)
        subset = labels[mask]
        ends = degree[mask].sum()
        adjacent = np.count_nonzero(mask[left] & outside[right]) + np.count_nonzero(mask[right] & outside[left])
        writer.writerow([name, len(subset), (subset.ptm == 0).sum(), (subset.ptm != 0).sum(), subset.depth.min(),
                         subset.depth.max(), ends, adjacent, f"{adjacent / ends:.6f}" if ends else ""])


if __name__ == "__main__":
    main()
