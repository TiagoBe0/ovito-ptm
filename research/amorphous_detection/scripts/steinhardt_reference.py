#!/usr/bin/env python3
"""Independent NumPy/SciPy reference for the Steinhardt features of the amorphous-region modifier.

Builds the same periodic test crystals as AmorphousRegionsSelfTestService (C++) and prints, per structure,
the values the self-test compares against:
  - q_l (Steinhardt, Nelson & Ronchetti 1983) for l = 4, 6, over the neighbors within the cutoff;
  - averaged q_l (Lechner & Dellago 2008): q_lm averaged over the particle and its neighbors;
  - connected bonds xi (ten Wolde, Ruiz-Montero & Frenkel 1996): neighbors j with
    Re(q6(i) . q6(j)*) / (|q6(i)| |q6(j)|) > threshold.
Distances are minimum-image brute force (every box edge > 2 * cutoff), spherical harmonics from
scipy.special.sph_harm_y, so nothing is shared with the C++ implementation.

Run: python3 research/amorphous_detection/scripts/steinhardt_reference.py
"""
import numpy as np
from scipy.special import sph_harm_y

THRESHOLD = 0.5


def lattice(basis, cell, reps):
    """Periodic crystal: basis in fractional coordinates of the orthogonal unit cell 'cell' (3 edge lengths)."""
    pos = []
    for i in range(reps[0]):
        for j in range(reps[1]):
            for k in range(reps[2]):
                for b in basis:
                    pos.append([(i + b[0]) * cell[0], (j + b[1]) * cell[1], (k + b[2]) * cell[2]])
    return np.array(pos), np.array(cell) * np.array(reps)


def icosahedron(edge=2.885, box=40.0):
    """13-atom icosahedral cluster (center first) in a large periodic box."""
    phi = (1 + np.sqrt(5)) / 2
    v = [(0, s1, s2 * phi) for s1 in (-1, 1) for s2 in (-1, 1)]
    v += [(s1, s2 * phi, 0) for s1 in (-1, 1) for s2 in (-1, 1)]
    v += [(s2 * phi, 0, s1) for s1 in (-1, 1) for s2 in (-1, 1)]
    v = np.array(v, dtype=float) * edge / 2          # the unscaled edge length is 2
    return np.vstack([[0, 0, 0], v]) + box / 2, np.array([box] * 3)


def displace(pos, amplitude=0.05):
    """Same deterministic displacement as the C++ test: atom id = index + 1."""
    ids = np.arange(1, len(pos) + 1)
    d = amplitude * np.stack([np.sin(1.3 * ids), np.sin(2.1 * ids + 0.5), np.cos(0.7 * ids)], axis=1)
    return pos + d


def features(pos, box, cutoff, threshold=THRESHOLD):
    n = len(pos)
    delta = pos[None, :, :] - pos[:, None, :]          # r_j - r_i
    delta -= box * np.round(delta / box)
    dist = np.linalg.norm(delta, axis=2)
    neigh = (dist <= cutoff) & ~np.eye(n, dtype=bool)
    count = neigh.sum(axis=1)
    offdiag = dist[~np.eye(n, dtype=bool)]
    margin = np.abs(offdiag - cutoff).min()

    qlm = {}
    ql = {}
    qlbar = {}
    for l in (4, 6):
        q = np.zeros((n, 2 * l + 1), dtype=complex)
        for i in range(n):
            if count[i] == 0:
                continue
            v = delta[i, neigh[i]]
            r = np.linalg.norm(v, axis=1)
            polar = np.arccos(np.clip(v[:, 2] / r, -1, 1))
            azimuth = np.arctan2(v[:, 1], v[:, 0])
            for mi, m in enumerate(range(-l, l + 1)):
                q[i, mi] = sph_harm_y(l, m, polar, azimuth).mean()
        qlm[l] = q
        ql[l] = np.sqrt(4 * np.pi / (2 * l + 1) * (np.abs(q) ** 2).sum(axis=1))
        qbar = np.array([(q[i] + q[neigh[i]].sum(axis=0)) / (count[i] + 1) for i in range(n)])
        qlbar[l] = np.sqrt(4 * np.pi / (2 * l + 1) * (np.abs(qbar) ** 2).sum(axis=1))

    norm6 = np.sqrt((np.abs(qlm[6]) ** 2).sum(axis=1))
    xi = np.zeros(n, dtype=int)
    for i in range(n):
        if norm6[i] == 0:
            continue
        for j in np.nonzero(neigh[i])[0]:
            if norm6[j] == 0:
                continue
            if np.real(np.vdot(qlm[6][j], qlm[6][i])) / (norm6[i] * norm6[j]) > threshold:
                xi[i] += 1
    return margin, count, ql[4], ql[6], qlbar[4], qlbar[6], xi


def report(name, pos, box, cutoff, atoms=(0, 49, 199)):
    margin, count, q4, q6, q4b, q6b, xi = features(pos, box, cutoff)
    print(f"== {name}: {len(pos)} atoms, box {box}, cutoff {cutoff}, closest pair distance to cutoff {margin:.4f}")
    for label, v in (("coordination", count), ("q4", q4), ("q6", q6), ("q4bar", q4b), ("q6bar", q6b), ("xi", xi)):
        sel = ", ".join(f"atom {a + 1} = {v[a]!r}" for a in atoms if a < len(v))
        print(f"  {label:12s} sum = {v.sum()!r}  min = {v.min()!r}  max = {v.max()!r}  {sel}")


if __name__ == "__main__":
    a_hcp = 2.885
    c_hcp = np.sqrt(8 / 3) * a_hcp
    fcc, fcc_box = lattice([(0, 0, 0), (.5, .5, 0), (.5, 0, .5), (0, .5, .5)], (4.08,) * 3, (4, 4, 4))
    bcc, bcc_box = lattice([(0, 0, 0), (.5, .5, .5)], (3.3,) * 3, (4, 4, 4))
    sc, sc_box = lattice([(0, 0, 0)], (3.0,) * 3, (5, 5, 5))
    hcp, hcp_box = lattice([(0, 0, 0), (.5, .5, 0), (.5, 1 / 6, .5), (0, 2 / 3, .5)],
                           (a_hcp, a_hcp * np.sqrt(3), c_hcp), (4, 3, 3))
    report("fcc", fcc, fcc_box, 3.5)
    report("fcc displaced", displace(fcc), fcc_box, 3.5)
    report("bcc 14 neighbors", bcc, bcc_box, 3.6)
    report("bcc 8 neighbors", bcc, bcc_box, 3.0)
    report("sc", sc, sc_box, 3.5)
    report("hcp", hcp, hcp_box, 3.5)
    report("hcp displaced", displace(hcp), hcp_box, 3.5)
    report("fcc strongly displaced", displace(fcc, 0.7), fcc_box, 3.5)
    report("fcc no neighbors", fcc, fcc_box, 2.0)
    ico, ico_box = icosahedron()
    report("icosahedron (check atom 1, the center)", ico, ico_box, 2.9, atoms=(0,))
