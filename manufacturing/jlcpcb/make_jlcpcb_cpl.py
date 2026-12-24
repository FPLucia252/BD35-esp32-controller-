#!/usr/bin/env python3
"""Generate JLCPCB BOM + CPL for carrier-v1 from carrier-v1.kicad_pcb.

CPL rules (JLCPCB / LCSC-EasyEDA library orientation, rotation CCW as KiCad reports it):
  * Mid X / Mid Y = centre of the footprint's pad bounding box (NOT the footprint
    anchor / pin 1). Y is negated to match KiCad position-file convention.
  * Rotation = KiCad rotation + package offset, mod 360.
      - Most packages: KiCad 0 deg == EasyEDA 0 deg -> offset 0.
      - SOT-23 (MMBT3904): EasyEDA/LCSC C20526 0 deg has pin 1 bottom-RIGHT (pin 2 top-right,
        pin 3 left); KiCad SOT-23 pin 1 is top-left at 0 deg -> +180.
      - Kangnex WJ500V-5.08-2P (C8465): EasyEDA 0 deg is horizontal, wire-entry arrows point
        DOWN (wire entry at the bottom, 4.5 mm from the pin row), pin 1 = left pad.
        Board parts are rotated KiCad +90 deg so the wire entry faces the RIGHT board edge;
        rotating the EasyEDA footprint 90 deg CCW turns 'down' into 'right' -> CPL 90.
      - Omron G6K-2F-Y: EasyEDA 0 deg differs by +270.
      - JST B4B-XH-A (C144395): EasyEDA 0 deg is horizontal with pin 1 on the RIGHT and the
        latch-side outline toward the bottom. KiCad 0 deg has pin 1 LEFT and latch features on top,
        i.e. rotated 180 -> +180.
      - 1x15 female header: EasyEDA 0 deg is horizontal; vertical with pin 1 at top -> 270.
    Polarised parts were checked individually (see CPL-VERIFY.md).
"""
import csv, re, sys
from pathlib import Path
import pcbnew

D = str(Path(__file__).resolve().parent.parent) + '/'  # carrier-v1 project dir
b = pcbnew.LoadBoard(D + 'carrier-v1.kicad_pcb')

LCSC = {
 'C1': ('100uF 16V', 'CP_Elec_6.3x5.4', 'C2887276'),
 'C2': ('100nF 50V', 'C_0603_1608Metric', 'C14663'),
 'D1': ('1N4148W', 'SOD-123', 'C81598'),
 'D2': ('Green LED', 'LED_0805_2012Metric', 'C2297'),
 'D3': ('SMAJ6.0A', 'SMA (DO-214AC)', 'C364284'),
 'J1': ('WJ500V-5.08-2P', 'TerminalBlock 5.08mm 2P', 'C8465'),
 'J2': ('WJ500V-5.08-2P', 'TerminalBlock 5.08mm 2P', 'C8465'),
 'J3': ('WJ500V-5.08-2P', 'TerminalBlock 5.08mm 2P', 'C8465'),
 'J4': ('ZX-PM2.54-1-15PY', 'PinSocket 1x15 P2.54mm', 'C7499333'),
 'J5': ('ZX-PM2.54-1-15PY', 'PinSocket 1x15 P2.54mm', 'C7499333'),
 'K1': ('G6K-2F-Y DC5', 'Omron G6K-2F-Y SMD', 'C326376'),
 'Q1': ('MMBT3904', 'SOT-23', 'C20526'),
 'Q2': ('MMBT3904', 'SOT-23', 'C20526'),
 'R1': ('470R', 'R_0603_1608Metric', 'C23179'),
 'R2': ('1k', 'R_0603_1608Metric', 'C21190'),
 'R5': ('1k', 'R_0603_1608Metric', 'C21190'),
 'R3': ('10k', 'R_0603_1608Metric', 'C25804'),
 'R4': ('10k', 'R_0603_1608Metric', 'C25804'),
 'C3': ('100nF 50V', 'C_0603_1608Metric', 'C14663'),
 'J8': ('B4B-XH-A', 'JST XH 4P 2.50mm vertical', 'C144395'),
 'Q3': ('MMBT3904', 'SOT-23', 'C20526'),
 'R6': ('470R', 'R_0603_1608Metric', 'C23179'),
 'R7': ('10k', 'R_0603_1608Metric', 'C25804'),
 'R8': ('10k', 'R_0603_1608Metric', 'C25804'),
 'R9': ('1k', 'R_0603_1608Metric', 'C21190'),
 'F1': ('PTC 100mA nSMD010', 'PTC 1206 (3216 metric)', 'C70065'),
}
OFFSET = {'JST_XH_B4B-XH-A': 180, 'SOT-23': 180, 'Relay_DPDT_Omron_G6K-2F-Y': 270, 'PinSocket_1x15_P2.54mm_Vertical': 270}

def key(ref):
    m = re.match(r'([A-Z]+)(\d+)', ref)
    return (m.group(1), int(m.group(2)))

def pad_center(fp):
    xs, ys = [], []
    for p in fp.Pads():
        bb = p.GetBoundingBox()
        xs += [bb.GetLeft(), bb.GetRight()]
        ys += [bb.GetTop(), bb.GetBottom()]
    return (min(xs) + max(xs)) / 2e6, (min(ys) + max(ys)) / 2e6

parts = [f for f in b.GetFootprints() if f.GetReference() in LCSC]
assert len(parts) == 26, len(parts)

groups = {}
for f in parts:
    groups.setdefault(LCSC[f.GetReference()], []).append(f.GetReference())
with open(D + 'jlcpcb/carrier-v1-bom.csv', 'w', newline='') as fh:
    w = csv.writer(fh)
    w.writerow(['Comment', 'Designator', 'Footprint', 'LCSC Part #'])
    for (c, fp, l), refs in groups.items():
        w.writerow([c, ','.join(sorted(refs, key=key)), fp, l])

with open(D + 'jlcpcb/carrier-v1-cpl.csv', 'w', newline='') as fh:
    w = csv.writer(fh)
    w.writerow(['Designator', 'Mid X', 'Mid Y', 'Layer', 'Rotation'])
    for f in sorted(parts, key=lambda f: key(f.GetReference())):
        cx, cy = pad_center(f)
        name = f.GetFPIDAsString().split(':')[1]
        off = next((v for k, v in OFFSET.items() if name.startswith(k)), 0)
        rot = (f.GetOrientationDegrees() + off) % 360
        w.writerow([f.GetReference(), '%.4fmm' % cx, '%.4fmm' % -cy, 'Top', '%.1f' % rot])
print(open(D + 'jlcpcb/carrier-v1-bom.csv').read())
print(open(D + 'jlcpcb/carrier-v1-cpl.csv').read())
