#!/bin/bash
set -euo pipefail

ATOMSK=${ATOMSK:-$HOME/miniconda3/bin/atomsk}
OUTDIR=${1:-.}
A0=4.07011
B=$(python3 -c "print(${A0}/2**0.5)")
NU=0.42

cd "$OUTDIR"
rm -f au_unit.xsf au_poly_unit.xsf poly.lmp au_super.lmp au_edge.lmp poly_param.txt
cat > poly_param.txt <<PARAM
box 80 80 80
node 0.25*box 0.25*box 0.25*box 0° 0° 0°
node 0.75*box 0.25*box 0.25*box 35° 10° 0°
node 0.25*box 0.75*box 0.25*box 0° 45° 20°
node 0.75*box 0.75*box 0.25*box 60° 30° 15°
node 0.25*box 0.25*box 0.75*box 20° 70° 40°
node 0.75*box 0.25*box 0.75*box 80° 15° 55°
node 0.25*box 0.75*box 0.75*box 10° 25° 75°
node 0.75*box 0.75*box 0.75*box 50° 60° 30°
PARAM
$ATOMSK --create fcc $A0 Au au_poly_unit.xsf
$ATOMSK --polycrystal au_poly_unit.xsf poly_param.txt poly.lmp -wrap -remove-doubles 2.0
$ATOMSK --create fcc $A0 Au orient [1-10] [111] [11-2] au_unit.xsf
$ATOMSK au_unit.xsf -duplicate 24 14 8 au_super.lmp
$ATOMSK au_super.lmp -disloc 0.501*BOX 0.501*BOX edge_rm Z Y $B $NU au_edge.lmp
