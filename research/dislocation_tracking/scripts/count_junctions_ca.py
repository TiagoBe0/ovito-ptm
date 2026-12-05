import sys, collections, numpy as np
L = open(sys.argv[1]).read().split('\n'); i = 0
while not L[i].startswith('DISLOCATIONS '): i += 1
n = int(L[i].split()[1]); i += 1
segs = []
for _ in range(n):
    sid = int(L[i]); b = np.array(L[i+1].split(), float); np_ = int(L[i+3])
    pts = np.array([l.split() for l in L[i+4:i+4+np_]], float)
    segs.append((b, pts)); i += 4 + np_
assert L[i] == 'DISLOCATION_JUNCTIONS'; i += 1
nxt = {}
for s in range(n):
    for k in range(2):  # k=0 forward node, k=1 backward node
        isf, o = map(int, L[i].split()); i += 1
        nxt[(s, k)] = (o, 0 if isf else 1)
def fam(b):
    a = np.sort(np.abs(b))[::-1]
    if np.allclose(a, [.5, .5, .5]): return '1/2<111>'
    if np.allclose(a, [1, 0, 0]): return '<100>'
    if np.allclose(a, [1, 1, 0]): return '<110>'
    return 'other' + str(b)
seen = set(); rings = []
for node in nxt:
    if node in seen: continue
    r = []; x = node
    while x not in seen:
        seen.add(x); r.append(x); x = nxt[x]
    rings.append(r)
size = collections.Counter(len(r) for r in rings)
print("segments:", n, "| nodes (rings) by arm count:", dict(sorted(size.items())))
loops = sum(1 for s in range(n) if nxt[(s, 0)] == (s, 1) and nxt[(s, 1)] == (s, 0))
print("closed loops (segment connected to itself):", loops)
comp = collections.Counter(); bad = 0; out = []
for r in rings:
    if len(r) < 3: continue
    bs = [segs[s][0] * (1 if k == 0 else -1) for s, k in r]   # Burgers vector pointing out of the node
    if np.linalg.norm(sum(bs)) > 1e-6: bad += 1
    comp[' + '.join(sorted(fam(b) for b in bs))] += 1
    s, k = r[0]; pos = segs[s][1][-1 if k == 0 else 0]
    out.append((len(r), pos, [(s, fam(segs[s][0])) for s, _ in r]))
print("junction nodes (>=3 arms):", sum(comp.values()), "| Frank rule violated:", bad)
for c, v in comp.most_common(): print(f"  {v:4d}  {c}")
with open('junctions.csv', 'w') as f:
    f.write('arms,x,y,z,segments\n')
    for a, p, ss in out: f.write(f"{a},{p[0]:.3f},{p[1]:.3f},{p[2]:.3f},{' '.join(f'{s}:{t}' for s, t in ss)}\n")
