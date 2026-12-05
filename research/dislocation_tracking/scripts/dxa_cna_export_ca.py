import warnings, sys; warnings.filterwarnings('ignore')
from ovito.io import import_file, export_file
from ovito.modifiers import CommonNeighborAnalysisModifier, DislocationAnalysisModifier
inp, out = sys.argv[1], sys.argv[2]
p = import_file(inp)
cna = CommonNeighborAnalysisModifier()
p.modifiers.append(cna)
d = p.compute()
import numpy as np
st = np.bincount(d.particles['Structure Type'], minlength=8)
print("CNA counts (Other,FCC,HCP,BCC,ICO):", st[:5].tolist(), "N=", d.particles.count)
p.modifiers.clear()
lat = {1: DislocationAnalysisModifier.Lattice.FCC, 3: DislocationAnalysisModifier.Lattice.BCC, 2: DislocationAnalysisModifier.Lattice.HCP}[int(np.argmax(st[1:4])) + 1]
print("Lattice:", lat)
p.modifiers.append(DislocationAnalysisModifier(input_crystal_structure=lat))
d = p.compute()
print({k: v for k, v in d.attributes.items() if 'Dislocation' in k})
export_file(p, out, "ca")
