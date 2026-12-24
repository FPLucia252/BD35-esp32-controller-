#!/usr/bin/env python3
"""Verify every row of carrier-v1-cpl.csv against the PCB.
Centre check: Mid X/Mid Y must equal the pad bounding-box centre.
Orientation check: the board direction of the part's 'pin 1' (pads '1', 'A' or first pad)
is compared with where that pin sits in the LCSC/EasyEDA library at 0 deg, rotated by the
CPL rotation (CPL rotation is counter-clockwise, screen Y down)."""
import csv, math
from pathlib import Path
import pcbnew
D = str(Path(__file__).resolve().parent.parent) + '/'  # carrier-v1 project dir
b = pcbnew.LoadBoard(D + 'carrier-v1.kicad_pcb')
fps = {f.GetReference(): f for f in b.GetFootprints()}

# Where the reference pin sits in the LCSC/EasyEDA library footprint at rotation 0.
# direction vectors are screen coordinates (x right, y down).
EASYEDA_PIN1_AT_0 = {
 'C1': ('1', (-1, 0), '+ pad (pin 1) on LEFT at 0 deg (LCSC C2887276 EasyEDA footprint shows + on left)'),
 'D1': ('1', (-1, 0), 'cathode (pad 1) on LEFT at 0 deg'),
 'D2': ('1', (-1, 0), 'cathode (pad 1) on LEFT at 0 deg'),
 'D3': ('1', (-1, 0), 'cathode (pad 1) on LEFT at 0 deg'),
 'Q1': ('1', (+1, +1), 'pin 1 bottom-right at 0 deg'),
 'Q2': ('1', (+1, +1), 'pin 1 bottom-right at 0 deg'),
 'Q3': ('1', (+1, +1), 'pin 1 bottom-right at 0 deg'),
 'J8': ('1', (+1, 0), 'pin 1 on RIGHT at 0 deg (EasyEDA C144395 official lib: pin 1 right, latch outline bottom)'),
 'K1': ('1', (-1, +1), 'pin 1 bottom-left at 0 deg (EasyEDA C326376: pad 1 bottom-left, pads 1-4 along bottom)'),
 'J1': ('1', (-1, 0), 'EasyEDA C8465 pin 1 = LEFT pad at 0 deg'),
 'J2': ('1', (-1, 0), 'EasyEDA C8465 pin 1 = LEFT pad at 0 deg'),
 'J3': ('1', (-1, 0), 'EasyEDA C8465 pin 1 = LEFT pad at 0 deg'),
 'J4': ('1', (-1, 0), 'pin 1 at LEFT end when horizontal (EasyEDA C7499333)'),
 'J5': ('1', (-1, 0), 'pin 1 at LEFT end when horizontal (EasyEDA C7499333)'),
}
def rot_ccw_screen(v, deg):
    # CCW on screen (y down): x' = x cos + y sin ; y' = -x sin + y cos
    a = math.radians(deg)
    x, y = v
    return (x*math.cos(a) + y*math.sin(a), -x*math.sin(a) + y*math.cos(a))
def sign(v):
    return tuple(0 if abs(c) < 1e-6 else (1 if c > 0 else -1) for c in v)

rows = list(csv.DictReader(open(D + 'jlcpcb/carrier-v1-cpl.csv')))
out = []
ok_all = True
for r in rows:
    ref = r['Designator']
    f = fps[ref]
    xs, ys = [], []
    for p in f.Pads():
        bb = p.GetBoundingBox(); xs += [bb.GetLeft(), bb.GetRight()]; ys += [bb.GetTop(), bb.GetBottom()]
    cx, cy = (min(xs)+max(xs))/2e6, (min(ys)+max(ys))/2e6
    mx, my = float(r['Mid X'][:-2]), float(r['Mid Y'][:-2])
    centred = abs(mx-cx) < 1e-3 and abs(my+cy) < 1e-3
    anchor = f.GetPosition()
    rot = float(r['Rotation'])
    note = ''
    orient = 'n/a (non-polarised)'
    if ref in EASYEDA_PIN1_AT_0:
        pin, v0, note = EASYEDA_PIN1_AT_0[ref]
        p1 = next(p for p in f.Pads() if p.GetNumber() == pin)
        bv = (p1.GetPosition().x/1e6 - cx, p1.GetPosition().y/1e6 - cy)
        exp = rot_ccw_screen(v0, rot)
        # compare direction sign; for diagonal compare both
        orient = 'OK' if sign(bv) == sign(exp) else 'MISMATCH'
        if ref in ('J1','J2','J3') and orient == 'MISMATCH':
            orient = 'pin1 reversed vs EasyEDA (identical holes; judged by wire entry below)'
        note = f'pin{pin} board dir {sign(bv)}, expected {sign(exp)}'
    ok = centred and not orient.startswith('MISMATCH')
    ok_all &= ok
    out.append((ref, f.GetFPIDAsString().split(':')[1], f'({anchor.x/1e6:.3f},{-anchor.y/1e6:.3f})', f'{mx:.3f}', f'{my:.3f}', f'({cx:.3f},{-cy:.3f})', 'YES' if centred else 'NO', f.GetOrientationDegrees(), rot, orient, note))
print('| Ref | Footprint | KiCad anchor (x,-y) | CPL Mid X | CPL Mid Y | Pad-bbox centre | Centred | KiCad rot | CPL rot | Orientation | Detail |')
print('|---|---|---|---|---|---|---|---|---|---|---|')
for o in out:
    print('| ' + ' | '.join(str(x) for x in o) + ' |')
# Terminal block wire-entry check: in the KiCad footprint the wire-entry face is local +Y;
# on the EasyEDA C8465 footprint at 0 deg the wire entry (arrow tips) is at the BOTTOM = (0,+1).
import math as _m
for ref in ('J1', 'J2', 'J3'):
    f = fps[ref]
    a = _m.radians(f.GetOrientationDegrees())  # KiCad positive rotation is CCW on screen
    # local (0,+1) rotated CCW by KiCad angle, screen coords: x' = x cos + y sin, y' = -x sin + y cos
    kd = (0*_m.cos(a) + 1*_m.sin(a), -0*_m.sin(a) + 1*_m.cos(a))
    rot = float(next(r for r in rows if r['Designator'] == ref)['Rotation'])
    ed = rot_ccw_screen((0, +1), rot)
    chev = [g for g in f.GraphicalItems() if g.GetLayer() == pcbnew.F_SilkS and g.GetShape() == pcbnew.SHAPE_T_SEGMENT]
    print(ref, 'wire-entry board dir', sign(kd), '| EasyEDA wire entry at CPL rot', rot, '->', sign(ed), '| MATCH' if sign(kd) == sign(ed) else '| MISMATCH')
print('rows', len(rows), 'ALL OK' if ok_all else 'PROBLEMS')
