"""Reference Voronoi areas and neighbor counts for random points in a periodic 2D box.

Independent of voro++: scipy.spatial.Voronoi (Qhull) on the 3x3 periodic tiling. Prints the C++
arrays embedded in VoronoiAnalysisSelfTestService.cpp. Run: python3 scipy_reference.py
"""
import numpy as np
from scipy.spatial import Voronoi, ConvexHull

LX, LY, N, SEED = 10.0, 8.0, 30, 20261209

rng = np.random.default_rng(SEED)
pts = np.round(rng.uniform([0, 0], [LX, LY], size=(N, 2)), 6)
tiles = np.array([(i * LX, j * LY) for i in (-1, 0, 1) for j in (-1, 0, 1)])
allpts = np.concatenate([pts + t for t in tiles])
center = int(np.where((tiles == 0).all(axis=1))[0][0]) * N
vor = Voronoi(allpts)

areas, neighbors, sides = [], [], []
for k in range(N):
    region = vor.regions[vor.point_region[center + k]]
    assert -1 not in region and region
    areas.append(ConvexHull(vor.vertices[region]).volume)
    ridges = [r for r, pair in enumerate(vor.ridge_points) if center + k in pair]
    neighbors.append(len(ridges))
    sides.append([np.linalg.norm(np.subtract(*vor.vertices[vor.ridge_vertices[r]])) for r in ridges])
assert abs(sum(areas) - LX * LY) < 1e-9

print(f"// LX = {LX}, LY = {LY}, N = {N}, seed = {SEED}; sum of areas = {sum(areas):.12f}")
print("const double RANDOM_XY[][2] = {" + ", ".join(f"{{{x:.6f}, {y:.6f}}}" for x, y in pts) + "};")
print("const double RANDOM_AREA[] = {" + ", ".join(f"{a:.12f}" for a in areas) + "};")
print("const int RANDOM_NEIGHBORS[] = {" + ", ".join(str(n) for n in neighbors) + "};")
# Neighbor counts with thresholds on the side lengths: relative 10% of the perimeter, absolute 0.5, edge length 0.5.
print("const int RANDOM_REL10[] = {" + ", ".join(str(sum(L > 0.1 * sum(c) for L in c)) for c in sides) + "};")
print("const int RANDOM_ABS05[] = {" + ", ".join(str(sum(L > 0.5 for L in c)) for c in sides) + "};")
print("const int RANDOM_EDGE05[] = {" + ", ".join(str(sum(L >= 0.5 for L in c)) for c in sides) + "};")
