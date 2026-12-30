"""Stage-by-stage reference of the delaunayvac package for porting its mode selection and local mode to Kink.

    OMP_NUM_THREADS=2 python3 -B research/vacancy_analysis/scripts/make_sba_modes_reference.py ../ML-VAC/software/delaunayvac OUT_DATASETS OUT_RESULTS

Needs NumPy and SciPy. The package checkout is only read. The two output directories must not exist.
OUT_DATASETS: one LAMMPS dump (.gz) per case. OUT_RESULTS: reference.json (every stage) and CASE.sites.txt (x y z cluster, or x y z 0 for a doubtful site).
Positions are in the box of the input, whose lower corner is the origin. Units: Angstrom."""
import gzip
import json
import subprocess
import sys
from pathlib import Path

import numpy as np

PACKAGE, DATA, OUT = (Path(p).resolve() for p in sys.argv[1:4])
sys.path.insert(0, str(PACKAGE / "src"))
from delaunayvac import core, delaunay, local, sba  # noqa: E402
from delaunayvac.io import read_dump  # noqa: E402


def turned():
    """bcc with [110] [-110] [001] along the box, 5 atoms removed: its {110} planes give a false {200} peak at 0.71 a0."""
    a, rng = 2.86, np.random.default_rng(1)
    R = np.array([[1, 1, 0], [-1, 1, 0], [0, 0, np.sqrt(2)]]) / np.sqrt(2)
    g = np.stack(np.meshgrid(*[np.arange(-30, 31)] * 3, indexing="ij"), -1).reshape(-1, 3)
    s, L = np.vstack([g, g + .5]) @ R.T * a, np.array([10 * np.sqrt(2), 10 * np.sqrt(2), 14]) * a
    s = s[np.all((s > -1e-6) & (s < L - 1e-6), axis=1)]
    s = np.delete(s, rng.choice(len(s), 5, replace=False), 0)
    return np.mod(s + rng.normal(0, .05, s.shape), L), L


def void(n, many):
    """bcc box of n cells without the `many` sites closest to its center."""
    a, rng = 2.86, np.random.default_rng(2)
    g = np.stack(np.meshgrid(*[np.arange(n)] * 3, indexing="ij"), -1).reshape(-1, 3)
    s, L = np.vstack([g, g + .5]) * a, np.full(3, n * a)
    s = np.delete(s, np.argsort(np.linalg.norm(s - L / 2, axis=1), kind="stable")[:many], 0)
    return np.mod(s + rng.normal(0, .05, s.shape), L), L


def slab():
    """bcc box of 10 cells without a block of 6 x 2 x 2: wider than half the box, delaunay counts too many."""
    a, rng = 2.86, np.random.default_rng(3)
    g = np.stack(np.meshgrid(*[np.arange(10)] * 3, indexing="ij"), -1).reshape(-1, 3)
    s, L = np.vstack([g, g + .5]) * a, np.full(3, 10 * a)
    s = s[~np.all(s < np.array([6, 2, 2]) * a - 1e-6, axis=1)]
    return np.mod(s + rng.normal(0, .05, s.shape), L), L


def example(name, tiles=(1, 1, 1)):
    _, _, L, x = read_dump(PACKAGE / "examples" / name)
    g = np.stack(np.meshgrid(*map(np.arange, tiles), indexing="ij"), -1).reshape(-1, 1, 3)
    return (x + g * L).reshape(-1, 3), L * tiles


CASES = {  # removed atoms, lattice, a0, frame
    "fe_300K": (20, "bcc", 2.8569, lambda: example("fe_300K.dump")),
    "fe_900K": (10, "bcc", 2.866, lambda: example("fe_900K.dump")),
    "fe_900K_2x2x1": (40, "bcc", 2.866, lambda: example("fe_900K.dump", (2, 2, 1))),
    "ni_wave": (20, "fcc", 3.533, lambda: example("ni_wave.dump")),
    "fe_flowed": (100, "bcc", 2.8569, lambda: example("fe_flowed.dump")),
    "fe_turned45": (5, "bcc", 2.86, turned),
    "wide_48": (48, "bcc", 2.86, slab),
    "void_300_of_1024": (300, "bcc", 2.86, lambda: void(8, 300)),
    "void_1000_of_5488": (1000, "bcc", 2.86, lambda: void(14, 1000)),
}


def write(path, x, L):
    head = f"ITEM: TIMESTEP\n0\nITEM: NUMBER OF ATOMS\n{len(x)}\nITEM: BOX BOUNDS pp pp pp\n" + "".join(f"0 {v:.10f}\n" for v in L)
    text = head + "ITEM: ATOMS id type x y z\n" + "".join(f"{i + 1} 1 {a:.6f} {b:.6f} {c:.6f}\n" for i, (a, b, c) in enumerate(x))
    path.write_bytes(gzip.compress(text.encode(), mtime=0))


def stages(pos, L, lattice, a0):
    """The steps of core.find, one by one."""
    x0 = sba._inbox(pos, L)
    a = core.lattice_a(x0, L, a0)
    peak = np.abs(np.exp(4j * np.pi * x0 / a).mean(0))
    scale, seen = core._axis_scale(x0, L, a0)
    x, box = sba._checked(x0 * scale, L * scale, a0, lattice)
    crystal = sba._crystal(x, box, a0, lattice, None)
    along = seen and core._along_axes(x, box, a0, lattice, crystal)
    out = dict(peak_a=a, peak_height=peak, peaks_seen=seen, bonds_along_axes=along)
    if seen and not along:
        scale = np.ones(3)
        x, box = sba._checked(x0, L, a0, lattice)
        crystal = sba._crystal(x, box, a0, lattice, None)
    M, support, around, certain = sba.periods(x, box, a0, lattice, *crystal[0][:4])
    out |= dict(scale=scale, full_fraction=crystal[1].mean(), bonds=len(crystal[0][0]), support=support, certain=certain, goes_around=around,
                sites_by_periods=abs(sba._adjugate(M)[1]) // (4 if lattice == "bcc" else 2),
                sites_by_planes=core._planes(box, a0, lattice) if along else None)
    if not along:
        return out
    try:
        centers, _ = delaunay.void_centers_widening(x, box, delaunay.delaunay_threshold(a0, lattice))
    except ValueError as e:
        return out | dict(delaunay_error=str(e))
    out |= dict(hole_centers=len(centers), torn=core._torn(centers, box, a0, lattice))
    if support > core.MAJORITY:
        return out
    (i, j, k, w, _), _ = crystal
    B, F, d1 = sba._bond_vectors(lattice), np.eye(3), a0 * delaunay.D1NN_REL[lattice]
    p, places = local._patch_sites(x, box, centers, a0, lattice), sba._holes(x, box, B, F, a0, lattice, i, k)
    out |= dict(local_patch_sites=len(p), local_empty_places=len(places))
    if len(p) and len(places):
        places = places[local.cKDTree(p, boxsize=box).query(places)[0] > sba.SAME * d1]
    q = np.vstack([p, places])
    sure = sba._empty(q, x, box, B, F, F, a0, lattice, i, j, k, w, np.zeros(len(x), bool))[0]
    return out | dict(local_places_without_site=len(places), local_sure=int((sure >= sba.SOUND).sum()))


def plain(v):
    return v.tolist() if isinstance(v, (np.ndarray, np.generic)) else str(v)


DATA.mkdir(parents=True), OUT.mkdir(parents=True)
commit = subprocess.run(["git", "-C", PACKAGE, "rev-parse", "HEAD"], capture_output=True, text=True, check=True).stdout.strip()
dirty = bool(subprocess.run(["git", "-C", PACKAGE, "status", "--porcelain"], capture_output=True, text=True, check=True).stdout.strip())
report = dict(package_commit=commit, package_modified=dirty, cases={})
for name, (removed, lattice, a0, frame) in CASES.items():
    write(DATA / f"{name}.dump.gz", *frame())
    _, _, L, pos = read_dump(DATA / f"{name}.dump.gz")
    r = core.find(pos, L, lattice, a0)
    np.savetxt(OUT / f"{name}.sites.txt", np.vstack([np.c_[r.vacancies, r.clusters + 1], np.c_[r.doubtful, np.zeros(len(r.doubtful))]]), fmt="%.6f %.6f %.6f %d")
    row = dict(lattice=lattice, a0=a0, atoms=len(pos), removed=removed, vacancies=len(r.vacancies), doubtful=len(r.doubtful), mode=r.mode, status=r.status,
               delaunay=None if r.delaunay is None else len(r.delaunay), delaunay_note=r.delaunay_note, size_histogram=r.size_histogram, warnings=r.warnings,
               stages=stages(pos, L, lattice, a0))
    if r.mode == "whole":
        try:
            row["whole_dropped"] = sba.analyse(sba._inbox(pos * r.scale, L * r.scale), L * r.scale, a0, lattice)["dropped"]
        except ValueError as e:
            row["whole_dropped"] = str(e)
    report["cases"][name] = row
    print(name, {q: row[q] for q in ("removed", "vacancies", "doubtful", "mode", "status", "delaunay")}, flush=True)
(OUT / "reference.json").write_text(json.dumps(report, indent=1, default=plain) + "\n")
