"""Build synthetic known-answer snapshots for the Identify amorphous regions modifier.

All cases are periodic Au at the FCC density of the Grochola potential (a0 = 4.07011 A). Type 2 marks the atoms that
are disordered by construction, so every case carries its own ground truth. No relaxation is applied: the cases test
the classifier on a known geometry, not the stability of the structure.
"""
import argparse
from pathlib import Path

import numpy as np
from scipy.spatial import cKDTree

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
A0 = 4.07011
CELLS = 16
NOISE_RMS = [0.10, 0.20, 0.30, 0.40, 0.50]
SPHERE_RADII = [6, 8, 10, 12, 15, 20]
SLAB_THICKNESS = [6, 10, 15, 20]
MIN_DISTANCE = 2.2  # removes inserted atoms that overlap the crystal (Au nearest-neighbor distance 2.88 A)


def fcc():
    basis = np.array([[0, 0, 0], [.5, .5, 0], [.5, 0, .5], [0, .5, .5]])
    cells = np.stack(np.meshgrid(*[np.arange(CELLS)] * 3, indexing="ij"), -1).reshape(-1, 1, 3)
    return ((cells + basis).reshape(-1, 3) * A0), np.full(3, CELLS * A0)


def read_positions(path):
    with path.open() as f:
        header = [f.readline() for _ in range(9)]
        bounds = np.array([line.split() for line in header[5:8]], dtype=float)
        data = np.loadtxt(f)
    box = bounds[:, 1] - bounds[:, 0]
    return (data[:, 2:5] - bounds[:, 0]) % box, box, data[:, 0].astype(int)


def write_dump(path, pos, types, box):
    with path.open("w") as f:
        f.write(f"ITEM: TIMESTEP\n0\nITEM: NUMBER OF ATOMS\n{len(pos)}\nITEM: BOX BOUNDS pp pp pp\n")
        for length in box:
            f.write(f"0 {length:.10f}\n")
        f.write("ITEM: ATOMS id type x y z\n")
        np.savetxt(f, np.column_stack([np.arange(1, len(pos) + 1), types, pos % box]),
                   fmt=["%d", "%d", "%.6f", "%.6f", "%.6f"])


def insert(crystal, glass, glass_ids, box, inside):
    """Replace the crystal atoms where inside(pos) holds by the glass atoms in the same volume.

    Also returns the glass ID of each atom (0 for crystal atoms), so that the runner can compare every inserted atom
    with its own label in the bulk glass."""
    keep = crystal[~inside(crystal)]
    chosen = inside(glass)
    fill, ids = glass[chosen], glass_ids[chosen]
    dist, _ = cKDTree(keep, boxsize=box).query(fill)
    fill, ids = fill[dist >= MIN_DISTANCE], ids[dist >= MIN_DISTANCE]
    return (np.vstack([keep, fill]), np.concatenate([np.ones(len(keep), int), np.full(len(fill), 2)]),
            np.concatenate([np.zeros(len(keep), int), ids]))


def write_embedded(path, pos, types, source, box):
    write_dump(path, pos, types, box)
    np.savetxt(path.with_suffix(".source.csv"), np.column_stack([np.arange(1, len(pos) + 1), source]),
               fmt="%d", delimiter=",", header="id,glass_id", comments="")


def periodic_offset(pos, center, box):
    d = pos - center
    return d - box * np.round(d / box)


def random_packing(rng, n, box, min_distance):
    """Random sequential addition with a hard-core distance: a dense structure without any order."""
    pos = np.empty((0, 3))
    while len(pos) < n:
        cand = rng.random((4000, 3)) * box
        if len(pos):
            dist, _ = cKDTree(pos, boxsize=box).query(cand)
            cand = cand[dist >= min_distance]
        clash = set()
        for i, j in sorted(cKDTree(cand, boxsize=box).query_pairs(min_distance)):
            if i not in clash:
                clash.add(j)
        cand = np.delete(cand, sorted(clash), axis=0)
        pos = np.vstack([pos, cand[:n - len(pos)]])
    return pos


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--glass", type=Path, default=ROOT / "data/calib_Au/glass_T0.dump",
                        help="melt-quenched Au glass used as the source of amorphous atoms")
    parser.add_argument("--out", type=Path, default=ROOT / "data/tests")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(20261209)
    crystal, box = fcc()
    center = box / 2

    write_dump(args.out / "fcc_perfect.dump", crystal, np.ones(len(crystal), int), box)
    for rms in NOISE_RMS:
        noisy = crystal + rng.normal(scale=rms / np.sqrt(3), size=crystal.shape)
        write_dump(args.out / f"fcc_noise_{rms:.2f}.dump", noisy, np.ones(len(crystal), int), box)

    # A dense random packing at the FCC number density (packing fraction 0.30 with a 2.0 A core).
    packing = random_packing(rng, len(crystal), box, 2.0)
    write_dump(args.out / "random_packing.dump", packing, np.full(len(packing), 2), box)

    if not args.glass.exists():
        print(f"{args.glass} not found: skipping the embedded glass cases")
        return
    glass, glass_box, glass_ids = read_positions(args.glass)
    glass = glass * (box / glass_box)
    for radius in SPHERE_RADII:
        embedded = insert(crystal, glass, glass_ids, box,
                          lambda p: np.linalg.norm(periodic_offset(p, center, box), axis=1) < radius)
        write_embedded(args.out / f"glass_sphere_R{radius:02d}.dump", *embedded, box)
    for thickness in SLAB_THICKNESS:
        embedded = insert(crystal, glass, glass_ids, box,
                          lambda p: np.abs(periodic_offset(p, center, box)[:, 2]) < thickness / 2)
        write_embedded(args.out / f"glass_slab_t{thickness:02d}.dump", *embedded, box)
    print(f"cases written to {args.out}")


if __name__ == "__main__":
    main()
