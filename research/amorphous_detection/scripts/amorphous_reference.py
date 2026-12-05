#!/usr/bin/env python3
"""Independent NumPy reference for the region classification of the amorphous-region modifier (work unit 2).

Per particle (features from steinhardt_reference.py): Crystalline if connected bonds >= min_connected, else Disordered.
Depth: hops in the neighbor graph to the nearest Crystalline particle (-1 if none is reachable).
Amorphous: disordered particles within min_depth hops, through disordered particles, of a core particle
(depth >= min_depth or -1, local shell RMS narrowest/widest extent > 0.3)
in connected regions of at least min_region_size particles.
A defect attached to an amorphous region is absorbed only up to min_depth hops from the core.
Every other disordered particle belongs to a defect region (connected disordered particles), labeled by size and by
the gyration radii r1 >= r2 >= r3 of its periodically unwrapped positions:
  Point   fewer than min_region_size particles, or compact (neither linear nor planar)
  Linear  r2 < 0.3 r1
  Planar  r3 < 0.3 r2
Finally, Crystalline particles with coordination < min_coordination (free surfaces, pore walls) are labeled Surface.

Run: python3 research/amorphous_detection/scripts/amorphous_reference.py
"""
from collections import deque

import numpy as np

from steinhardt_reference import displace, features, lattice

CRYSTALLINE, AMORPHOUS, PLANAR, LINEAR, POINT, SURFACE = 1, 2, 3, 4, 5, 6
NAMES = {1: "Crystalline", 2: "Amorphous", 3: "Planar defect", 4: "Linear defect", 5: "Point defect", 6: "Surface"}
SHAPE_RATIO = 0.3


def neighbor_lists(pos, box, cutoff):
    delta = pos[None, :, :] - pos[:, None, :]
    delta -= box * np.round(delta / box)
    dist = np.linalg.norm(delta, axis=2)
    neigh = (dist <= cutoff) & ~np.eye(len(pos), dtype=bool)
    return [np.nonzero(row)[0] for row in neigh], delta


def components(members, nbrs):
    """Connected components of the particle subset 'members' (boolean mask); returns lists of indices."""
    seen = np.zeros(len(members), dtype=bool)
    comps = []
    for s in np.nonzero(members)[0]:
        if seen[s]:
            continue
        seen[s] = True
        comp, queue = [], deque([s])
        while queue:
            i = queue.popleft()
            comp.append(i)
            for j in nbrs[i]:
                if members[j] and not seen[j]:
                    seen[j] = True
                    queue.append(j)
        comps.append(comp)
    return comps


def gyration_radii(comp, nbrs, delta, members):
    """Gyration radii of a component, unwrapping positions along a BFS tree with minimum-image bond vectors."""
    unwrapped = {comp[0]: np.zeros(3)}
    queue = deque([comp[0]])
    while queue:
        i = queue.popleft()
        for j in nbrs[i]:
            if members[j] and j not in unwrapped:
                unwrapped[j] = unwrapped[i] + delta[i, j]
                queue.append(j)
    x = np.array([unwrapped[i] for i in comp])
    x -= x.mean(axis=0)
    eig = np.sort(np.linalg.eigvalsh(x.T @ x / len(comp)))[::-1]
    return np.sqrt(np.maximum(eig, 0))


def classify(pos, box, cutoff, threshold=0.5, min_coordination=10, min_connected=7, min_depth=3, min_region_size=50):
    _, count, _, _, _, _, xi = features(pos, box, cutoff, threshold)
    nbrs, delta = neighbor_lists(pos, box, cutoff)
    n = len(pos)
    crystalline = xi >= min_connected
    disordered = ~crystalline

    depth = np.full(n, -1)
    queue = deque(np.nonzero(crystalline)[0])
    depth[crystalline] = 0
    while queue:
        i = queue.popleft()
        for j in nbrs[i]:
            if depth[j] < 0:
                depth[j] = depth[i] + 1
                queue.append(j)

    core = disordered & ((depth >= min_depth) | (depth < 0))
    for i in np.flatnonzero(core):
        bonds = delta[i, nbrs[i]]
        eig = np.linalg.eigvalsh(bonds.T @ bonds)
        core[i] = len(bonds) >= 3 and eig[0] > SHAPE_RATIO**2 * eig[-1]
    hops = np.full(n, -1)
    hops[core] = 0
    queue = deque(np.nonzero(core)[0])
    while queue:
        i = queue.popleft()
        if hops[i] == min_depth:
            continue
        for j in nbrs[i]:
            if disordered[j] and hops[j] < 0:
                hops[j] = hops[i] + 1
                queue.append(j)

    stype = np.full(n, CRYSTALLINE)
    region = np.zeros(n, dtype=int)
    regions = []
    for comp in components(hops >= 0, nbrs):
        if len(comp) >= min_region_size:
            regions.append(comp)
            stype[comp] = AMORPHOUS
            region[comp] = len(regions)
    rest = disordered & (stype != AMORPHOUS)
    for comp in components(rest, nbrs):
        if len(comp) < min_region_size:
            stype[comp] = POINT
            continue
        r = gyration_radii(comp, nbrs, delta, rest)
        stype[comp] = LINEAR if r[1] < SHAPE_RATIO * r[0] else PLANAR if r[2] < SHAPE_RATIO * r[1] else POINT
    stype[(count < min_coordination) & crystalline] = SURFACE
    return stype, depth, region, regions, xi, count


def fcc_block(reps=8, a=4.08):
    return lattice([(0, 0, 0), (.5, .5, 0), (.5, 0, .5), (0, .5, .5)], (a,) * 3, (reps,) * 3)


def disorder(pos, mask, amplitude=0.7):
    """Applies the deterministic strong displacement only to the particles in mask."""
    return np.where(mask[:, None], displace(pos, amplitude), pos)


def cases():
    """(name, positions, box, mask of the displaced particles)."""
    pos, box = fcc_block()
    rel = pos - box / 2
    r = np.linalg.norm(rel, axis=1)
    masks = {
        "ideal fcc": np.zeros(len(pos), dtype=bool),
        "planar slab (3 layers)": np.abs(rel[:, 2]) < 3.0,
        "column (radius 3)": np.linalg.norm(rel[:, :2], axis=1) < 3.0,
        "small cluster (radius 3)": r < 3.0,
        "sphere (radius 10)": r < 10.0,
        "sphere (radius 10) + slab (3 layers)": (r < 10.0) | (np.abs(rel[:, 2]) < 3.0),
        "fully disordered": np.ones(len(pos), dtype=bool),
    }
    for name, mask in masks.items():
        yield name, disorder(pos, mask), box, mask
    # Free surfaces: a 6-cell-thick fcc film with 12 A of vacuum along z.
    film, fbox = lattice([(0, 0, 0), (.5, .5, 0), (.5, 0, .5), (0, .5, .5)], (4.08,) * 3, (8, 8, 6))
    yield "free surfaces (film)", film, fbox + np.array([0, 0, 12.0]), np.zeros(len(film), dtype=bool)


def tally(stype):
    return {NAMES[t]: int((stype == t).sum()) for t in NAMES if (stype == t).any()}


if __name__ == "__main__":
    for name, pos, box, mask in cases():
        stype, depth, region, regions, xi, count = classify(pos, box, 3.5)
        print(f"== {name}: {len(pos)} atoms; max depth {depth.max()}; amorphous regions {[len(c) for c in regions]}")
        print(f"    displaced ({mask.sum()}): {tally(stype[mask])}")
        print(f"    not displaced ({(~mask).sum()}): {tally(stype[~mask])}")
        print(f"    total: {tally(stype)}")
    # Only the particles in the lower half of the fully disordered block are analyzed; the rest are not neighbors.
    pos, box = fcc_block()
    pos = disorder(pos, np.ones(len(pos), dtype=bool))
    selected = pos[:, 2] < box[2] / 2
    stype, depth, region, regions, xi, count = classify(pos[selected], box, 3.5)
    print(f"== fully disordered, lower half selected ({selected.sum()}): max depth {depth.max()}; "
          f"amorphous regions {[len(c) for c in regions]}")
    print(f"    total: {tally(stype)}")
