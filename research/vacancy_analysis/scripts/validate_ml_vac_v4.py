"""Compare Kink's combined mode with ML-VAC's frozen afafe0a9 waves and strained cascades.

From the checkout root, run python3 research/vacancy_analysis/scripts/validate_ml_vac_v4.py
with NumPy and SciPy. The ML-VAC checkout is read-only. Only temporary frames are written.
"""
import argparse
import csv
from collections import Counter
import os
from pathlib import Path
import subprocess
import tempfile

import numpy as np
from scipy.optimize import linear_sum_assignment


def select_cases(rows):
    # Empty crystal, agreement, count mismatch and equal counts with different sites.
    for lattice in ("bcc", "fcc"):
        material = [r for r in rows if r["lat"] == lattice]
        yield next(r for r in material if r["n_v4"] == r["n_dl"] == "0")
        yield next(r for r in material if r["n_v4"] == r["n_dl"] == r["same"] == "2")
        yield next(r for r in material if r["n_v4"] != r["n_dl"])
        yield next(r for r in material if r["n_v4"] == r["n_dl"] != r["same"])


def frame(source, dest, a0, stretch=None):
    with source.open() as file:
        header = [next(file) for _ in range(9)]
        bounds = np.loadtxt(header[5:8])
        columns = header[8].split()[2:]
        x = np.loadtxt(file, usecols=[columns.index(k) for k in "xyz"])
    box = bounds[:, 1] - bounds[:, 0]
    x = (x - bounds[:, 0]) % box
    if stretch is None:
        x[:, 0] += 0.5 * a0 * np.sin(2 * np.pi * x[:, 2] / box[2])
    else:
        x *= stretch
        box *= stretch
    # Keep a nonzero origin and unwrapped positions to check the Kink coordinate conversion.
    origin = np.array([-7.25, 5.1, -3.75])
    with dest.open("w") as file:
        file.writelines(header[:5])
        np.savetxt(file, np.column_stack([origin, origin + box]), fmt="%.17g")
        file.write("ITEM: ATOMS id type x y z\n")
        np.savetxt(file, np.column_stack([np.arange(len(x)) + 1, np.ones(len(x)), x + origin]),
                   fmt="%d %d %.17g %.17g %.17g")
    return box, origin


def check(row, args, temp):
    name = row["frame"].split("|")[1]
    a0 = 2.8569 if row["lat"] == "bcc" else 3.533
    source, output = temp / "wave.dump", temp / "sites.txt"
    box, origin = frame(args.mlvac / "database" / name, source, a0)
    cmd = [args.kink, "--nogui", "--delaunay-vacancy-run", source,
           "--delaunay-vacancy-lattice", row["lat"], "--delaunay-vacancy-a0", str(a0),
           "--delaunay-vacancy-method", "combined", "--delaunay-vacancy-overlay", "v4",
           "--delaunay-vacancy-out", output]
    proc = subprocess.run(cmd, env=dict(os.environ, XDG_CONFIG_HOME=str(temp), PATH=str(temp)),
                          capture_output=True, text=True, timeout=180)
    log = proc.stdout + proc.stderr
    values = dict(line.split(" = ", 1) for line in log.splitlines() if " = " in line)
    verified = row["n_v4"] == row["n_dl"] == row["same"]
    expected = dict(focus="0" if row["n_v4"] == "0" else "1", extra=row["extra"], balance=row["balance"], certain=row["certain"].lower(),
                    warning_count=row["warn"], delaunay_count=row["n_dl"], matched=row["same"],
                    verified=str(verified).lower(), sites=str(int(row["atoms"]) + int(row["balance"])))
    if proc.returncode or any(values.get(k) != v for k, v in expected.items()):
        raise AssertionError(f"{name}: expected {expected}\n{log}")
    got = np.fromstring(output.read_text(), sep=" ").reshape(-1, 4)[:, :3] - origin
    reference = np.fromstring(row["at_v4"], sep=" ").reshape(-1, 3)
    if len(got) != len(reference):
        raise AssertionError(f"{name}: {len(got)} vacancies instead of {len(reference)}")
    delta = got[:, None] - reference
    dist = np.linalg.norm(delta - np.rint(delta / box) * box, axis=2)
    error = dist[linear_sum_assignment(dist)].max(initial=0)
    if error > 0.009:  # The archive rounds each component to 0.01 Angstrom.
        raise AssertionError(f"{name}: vacancy position differs by {error} A")
    print(f"{name}  v4={len(got)}  Delaunay={row['n_dl']}  matched={row['same']}  max={error:.5f} A", flush=True)


def grouping(points, box, cut):
    """Independent periodic 2NN connectivity for the small sets of archived vacancies."""
    d = (points[:, None] - points) / box
    same = np.linalg.norm((d - np.rint(d)) * box, axis=2) < cut
    for k in range(len(points)):
        same |= same[:, k, None] & same[k]
    return same


def audit_archive(args):
    """Recheck the distance convention on stored positions, without running Kink or refitting the axes."""
    base = args.mlvac / "REFERATO0/detector_v4/paper/cascade_hist/methods"
    totals, changed, differences = Counter(), Counter(), Counter()
    for path in sorted(base.glob("*_main.npz")):
        with np.load(path) as z:
            sites, box, rest, a0 = z["v4"], z["Lt"], z["L0"], float(z["a0"])
        key = (path.name[:2], path.stem.split("_")[-2])
        cut = a0 * (1 + np.sqrt(2 if key[0] == "fe" else 1.5)) / 2
        expected = grouping(sites * rest / box, rest, cut)
        # Only this independent check knows the undeformed lengths and cell repeats.
        # Kink estimates the scale from the frame, tested separately in cascades().
        ideal = np.rint(rest / a0) * a0
        totals[key] += 1
        changed[key] += int(not np.array_equal(grouping(sites, box, cut), expected))
        differences[key] += int(not np.array_equal(grouping(sites * ideal / box, ideal, cut), expected))
    if sum(totals.values()) != 720 or sum(differences.values()):
        raise AssertionError((totals, differences))
    for key in sorted(totals):
        print(*key, totals[key], "archived frames, mismatches before/after correction", changed[key], differences[key])


def cascades(args, temp):
    """Compression must not join distinct clusters, nor tension split one at the 2NN cutoff."""
    base = args.mlvac / "REFERATO0/detector_v4/paper/cascade_hist/methods"
    for metal, lat, n, run, strain in (("fe", "bcc", 25, 1, 0.3), ("ni", "fcc", 20, 1, -0.3),
                                       ("ni", "fcc", 20, 16, 0.3)):
        name = f"{metal}_{lat}_cascade/runs/E01keV_N{n}/run_{run:02d}"
        stored = name.replace("/runs/", "_").replace("/", "_") + f"_uni{strain}_main.npz"
        with np.load(base / stored) as z:
            ref, box, rest, a0 = z["v4"], z["Lt"], z["L0"], float(z["a0"])
        source, output = temp / "strain.dump", temp / "sites.txt"
        lengths, origin = frame(args.mlvac / "database" / name / "dump.quench", source, a0, box / rest)
        np.testing.assert_allclose(lengths, box)
        cmd = [args.kink, "--nogui", "--delaunay-vacancy-run", source, "--delaunay-vacancy-lattice", lat,
               "--delaunay-vacancy-a0", str(a0), "--delaunay-vacancy-method", "v4", "--delaunay-vacancy-overlay", "v4",
               "--delaunay-vacancy-out", output]
        proc = subprocess.run(cmd, env=dict(os.environ, XDG_CONFIG_HOME=str(temp), PATH=str(temp)),
                              capture_output=True, text=True, timeout=180)
        if proc.returncode:
            raise AssertionError(proc.stdout + proc.stderr)
        data = np.loadtxt(output, ndmin=2)
        assert len(data) == len(ref), name
        delta = (data[:, None, :3] - origin - ref) / box
        dist = np.linalg.norm((delta - np.rint(delta)) * box, axis=2)
        rows, cols = linear_sum_assignment(dist)
        assert dist[rows, cols].max() < 1e-4, (name, dist[rows, cols])
        # Independent transitive closure on the unstrained box, with the archived cell lengths.
        cut = a0 * (1 + np.sqrt(2 if lat == "bcc" else 1.5)) / 2
        same = grouping(ref[cols] * rest / box, rest, cut)
        labels = data[rows, 3]
        np.testing.assert_array_equal(labels[:, None] == labels, same, err_msg=stored)
        print(f"{stored}  vacancies={len(ref)}  clusters={len(set(labels))}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kink", type=Path, default=Path("build-release/bin/kink"))
    parser.add_argument("--mlvac", type=Path, default=Path.home() / "Documents/ML-VAC")
    parser.add_argument("--cascades-only", action="store_true")
    parser.add_argument("--audit-archive", action="store_true", help="also compare grouping metrics on 720 stored frames")
    args = parser.parse_args()
    if args.audit_archive:
        audit_archive(args)
    archive = args.mlvac / "REFERATO0/detector_v4/paper/combined/out/afafe0a9/A/wave_ctrl.csv"
    with tempfile.TemporaryDirectory() as directory:
        cascades(args, Path(directory))
        if not args.cascades_only:
            with archive.open() as handle:
                for row in select_cases(list(csv.DictReader(handle))):
                    check(row, args, Path(directory))
