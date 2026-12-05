"""Regression checks for measurement identity and coverage on the calibrated Au geometry."""
import os
import sys
import subprocess
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

import known_answer_matrix as matrix

import numpy as np

from known_answer_matrix import OVITO, evaluate, glide, read_csv
from make_dense_case import write_frame


class GlideEvaluationTest(unittest.TestCase):
    def setUp(self):
        self.case = glide("test", x0=45.0, dx=-0.5, frames=10)
        # Keep the two lines separated even when testing a periodic image.
        self.frames = [dict(source_frame=f, track_count=2, births=0, deaths=0,
                            status_type="success") for f in range(10)]
        self.tracks = [dict(track_id=tid, velocity=v, appearances=10, lifetime_frames=10,
                            first_frame=0, last_frame=9, burgers_family="Other", mean_length=40)
                       for tid, v in [("M", "2"), ("S", "0")]]
        self.assignments = []
        for f in range(10):
            for tid, x in [("M", 45 - 0.5*f), ("S", 67.7641648)]:
                self.assignments.append(dict(source_frame=f, track_id=tid, centroid_x=x, centroid_y=49.443))

    def evaluate(self):
        return evaluate(self.case, self.frames, self.tracks, self.assignments)

    def test_valid(self):
        summary, rows = self.evaluate()
        self.assertTrue(summary["passed"])
        self.assertEqual([r["identity"] for r in rows], ["mobile", "static"])

    def test_missing_companion(self):
        self.tracks.pop()
        self.assignments = [a for a in self.assignments if a["track_id"] == "M"]
        for f in self.frames:
            f["track_count"] = 1
        self.assertFalse(self.evaluate()[0]["passed"])

    def test_switched_ids(self):
        for a in self.assignments:
            if a["source_frame"] == 5:
                a["track_id"] = "S" if a["track_id"] == "M" else "M"
        self.assertFalse(self.evaluate()[0]["passed"])

    def test_duplicate_frame(self):
        self.frames[-1] = self.frames[0]
        self.assertFalse(self.evaluate()[0]["passed"])

    def test_close_fragment_without_speed(self):
        self.tracks.insert(0, dict(self.tracks[0], track_id="F", velocity="", appearances=1,
                                   lifetime_frames=1, first_frame=0, last_frame=0))
        self.assignments.append(dict(self.assignments[0], track_id="F"))
        self.frames[0]["track_count"] = 3
        summary, rows = self.evaluate()
        self.assertFalse(summary["passed"])
        self.assertIsNone(rows[0]["v_true"])
        self.assertIsNone(rows[0]["v_measured"])
        self.assertEqual(rows[1]["v_true"], 2)
        self.assertEqual(summary["full_identities"], 2)
        self.assertEqual(summary["max_abs_err"], 0)

    def test_missing_speeds(self):
        for t in self.tracks:
            t["velocity"] = ""
        summary, _ = self.evaluate()
        self.assertFalse(summary["passed"])
        self.assertIsNone(summary["max_abs_err"])
        self.assertEqual(summary["measured_tracks"], 0)


class ToleranceTest(unittest.TestCase):
    def test_seed_floor_scales_like_the_slope_error(self):
        base = matrix.translate("t")
        self.assertAlmostEqual(matrix.tolerance(base, 2.0), 3 * matrix.SEED_SPREAD)
        self.assertAlmostEqual(matrix.tolerance(base, 0.0), 3 * matrix.SEED_SPREAD)
        noisier = matrix.translate("t", noise=0.10)
        self.assertAlmostEqual(matrix.tolerance(noisier, 2.0), 6 * matrix.SEED_SPREAD)
        short = matrix.translate("t", frames=20)
        self.assertAlmostEqual(matrix.tolerance(short, 2.0),
                               3 * matrix.SEED_SPREAD * (60 * 3599 / (20 * 399)) ** 0.5)

    def test_noise_free_and_fast_cases_keep_the_old_floor(self):
        self.assertEqual(matrix.tolerance(matrix.translate("t", noise=0.0), 0.0), matrix.ABS_TOL)
        self.assertAlmostEqual(matrix.tolerance(matrix.translate("t", dx=5.0, noise=0.0), 50.0), 0.5)
        self.assertEqual(matrix.tolerance(matrix.glide("t"), 2.0), 0.02)


class ResumeTest(unittest.TestCase):
    def test_failed_case_retried_and_tables_rebuilt(self):
        case = glide("test")
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            plugins = root / "build-release/lib/ovito/plugins"
            plugins.mkdir(parents=True)
            for name in ("Core.so", "CrystalAnalysis.so", "Particles.so"):
                (plugins / name).touch()
            atomsk = root / "miniconda3/bin/atomsk"
            atomsk.parent.mkdir(parents=True)
            atomsk.touch()
            args = ["matrix", "--only", "test"]
            def run(case, threads, keep, directory):
                directory.mkdir(exist_ok=True)
                failed = not (directory / "result.json").exists()
                return dict(case="test", passed=not failed, error="DXA" if failed else ""), []

            with patch.multiple(matrix, BASE=root, ROOT=root, GEN=atomsk, SOURCE=atomsk, SUPER=atomsk,
                                OVITO=atomsk, WORK=root / "work", CASES=[case]), patch.object(Path, "home", return_value=root), \
                 patch.object(sys, "argv", args), patch.object(matrix, "run_case", side_effect=run) as runner:
                self.assertEqual(matrix.main(), 1)
                output = next((root / "results/known_matrix").iterdir())
                self.assertEqual(read_csv(output / "summary.csv")[0]["error"], "DXA")
                self.assertEqual(matrix.main(), 0)
                (output / "tracks.csv").unlink()
                self.assertEqual(matrix.main(), 0)
                self.assertTrue((output / "tracks.csv").exists())
                self.assertEqual(runner.call_count, 2)
                args.extend(["--threads", "1"])
                self.assertEqual(matrix.main(), 1)
                self.assertEqual(runner.call_count, 3)


class VelocityExportTest(unittest.TestCase):
    def test_frame_statistics(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for speeds, n, count, expected in [([0], 2, 0, None), ([0], 8, 1, 0), ([0, 2], 8, 2, 1)]:
                with self.subTest(speeds=speeds, frames=n):
                    dump = root / "lines.ca"
                    with dump.open("w") as stream:
                        for f in range(n):
                            segments = []
                            for i, speed in enumerate(speeds):
                                x = 15 + 25*i + speed*f
                                segments.append(([0.5, 0.5, 0], np.array([[x, 20, 0], [x, 20, 100]])))
                            write_frame(stream, f, segments, SimpleNamespace(box=100, a0=4.08), np.eye(3))
                    output = root / "frames.csv"
                    subprocess.run([OVITO, "--nogui", "--nthreads", "1", "--dislocation-track",
                                    "--dislocation-track-input", dump, "--dislocation-track-no-dxa",
                                    "--dislocation-track-output", output, "--dislocation-track-time-per-frame", "1"],
                                   env={**os.environ, "QT_QPA_PLATFORM": "offscreen"},
                                   capture_output=True, check=True)
                    frames = read_csv(output)
                    self.assertEqual(len(frames), n)
                    for row in frames:
                        self.assertEqual(int(row["measured_velocity_count"]), count)
                        for field in ("mean_velocity", "median_velocity", "max_velocity"):
                            if expected is None:
                                self.assertEqual(row[field], "")
                            else:
                                self.assertAlmostEqual(float(row[field]), max(speeds) if field == "max_velocity" else expected)


class LineCentroidTest(unittest.TestCase):
    """A periodic polyline whose transverse centroid is (20, 20) however DXA opens or samples it."""
    PERIOD = 40.0
    FRAMES = 20

    def polyline(self, f, dx):
        a, b = np.array([18.0 + dx*f, 20, 0]), np.array([22.0 + dx*f, 20, 20])
        shift = np.array([0, 0, self.PERIOD])
        start, mid = (a, b) if f % 2 == 0 else (b, a + shift)
        pts = [start, mid, start + shift]
        if f % 4 >= 2:
            # Asymmetric collinear subdivision of one of the two spans.
            k = 1 if f % 4 == 2 else 2
            p, q = pts[k-1], pts[k]
            pts[k:k] = [p + t*(q - p) for t in (0.1, 0.2, 0.3)]
        if f % 3 == 0:
            pts.insert(1, pts[1])  # repeated vertex: a zero-length span
        return np.array(pts)

    def run_case(self, root, dx):
        dump = root / "loop.ca"
        with dump.open("w") as stream:
            for f in range(self.FRAMES):
                point = np.array([[5.0, 5, 5]] * 3)  # zero-length line: falls back to the point
                write_frame(stream, f, [([0.5, 0.5, 0], self.polyline(f, dx)), ([0.5, -0.5, 0], point)],
                            SimpleNamespace(box=self.PERIOD, a0=4.08), np.eye(3))
        output = root / "frames.csv"
        subprocess.run([OVITO, "--nogui", "--nthreads", "1", "--dislocation-track",
                        "--dislocation-track-input", dump, "--dislocation-track-no-dxa",
                        "--dislocation-track-output", output, "--dislocation-track-time-per-frame", "0.1"],
                       env={**os.environ, "QT_QPA_PLATFORM": "offscreen"}, capture_output=True, check=True)
        return read_csv(root / "frames_assignments.csv"), read_csv(root / "frames_tracks.csv")

    def test_still_and_translated(self):
        for dx, speed in [(0.0, 0.0), (0.2, 2.0)]:
            with self.subTest(dx=dx), tempfile.TemporaryDirectory() as temp:
                assignments, tracks = self.run_case(Path(temp), dx)
                point = [a for a in assignments if float(a["length"]) == 0]
                self.assertEqual(len(point), self.FRAMES)
                for a in point:
                    self.assertEqual([float(a[f"centroid_{c}"]) for c in "xyz"], [5, 5, 5])
                ids = {a["track_id"] for a in point}
                assignments = [a for a in assignments if float(a["length"]) > 0]
                tracks = [t for t in tracks if t["track_id"] not in ids]
                self.assertEqual(len(tracks), 1)
                self.assertEqual(len(assignments), self.FRAMES)
                for a in assignments:
                    f = int(a["source_frame"])
                    self.assertAlmostEqual(float(a["centroid_x"]), 20 + dx*f, delta=1e-4, msg=f"frame {f}")
                    self.assertAlmostEqual(float(a["centroid_y"]), 20, delta=1e-4, msg=f"frame {f}")
                self.assertAlmostEqual(float(tracks[0]["velocity"]), speed, delta=0.005)
                t = [0.1*int(a["source_frame"]) for a in assignments]
                slope = np.polyfit(t, [float(a["centroid_x"]) for a in assignments], 1)[0]
                self.assertAlmostEqual(slope, speed, delta=0.005)


if __name__ == "__main__":
    unittest.main()
