import argparse

import numpy as np
import pandas as pd
from scipy.spatial import cKDTree

from audit_glass import read_dump
from sweep_calib import DATADIR


def build(radius):
    matrix, sites, box = read_dump(DATADIR / "perfect_T0.dump")
    glass, atoms, glass_box = read_dump(DATADIR / "glass_T0.dump")
    offset = box / 2
    outside = np.linalg.norm(sites - offset, axis=1) > radius
    local = atoms - glass_box / 2
    inside = np.linalg.norm(local, axis=1) <= radius
    insert = local[inside] + offset
    clearance = cKDTree(sites[outside], boxsize=box).query(insert)[0]
    keep = clearance >= 2.0
    ids = np.r_[matrix.index[outside], matrix.index.max() + glass.index[inside][keep]]
    types = np.r_[np.ones(outside.sum(), int), np.full(keep.sum(), 2)]
    positions = np.vstack([sites[outside], insert[keep]])
    path = DATADIR / f"insert_R{radius}_T0.data"
    with path.open("w") as f:
        f.write(f"Au glass insertion\n\n{len(ids)} atoms\n2 atom types\n\n")
        for length, axis in zip(box, "xyz"):
            f.write(f"0 {length:.12g} {axis}lo {axis}hi\n")
        f.write("\nAtoms\n\n")
        np.savetxt(f, np.column_stack([ids, types, positions]), fmt="%d %d %.10f %.10f %.10f")
    pd.DataFrame(dict(source_glass_id=glass.index[inside], matrix_distance_A=clearance,
                      retained=keep)).to_csv(path.with_suffix(".csv"), index=False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("radius", type=int)
    build(parser.parse_args().radius)
