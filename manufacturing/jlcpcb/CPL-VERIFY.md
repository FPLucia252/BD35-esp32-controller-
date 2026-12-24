# carrier-v1 CPL verification (updated 2026-12-24, after adding J8 button/LED interface)

Rows: 25 (H1-H6 are mounting/zip-tie holes and are not placed).

Mid X / Mid Y = centre of each footprint's pad bounding box (Y negated, KiCad position-file convention).
Rotations are JLCPCB/EasyEDA library orientation, CCW.

## J1-J3 (Kangnex WJ500V-5.08-2P, LCSC C8465) after the 180 deg flip

- KiCad rotation is now +90 deg (was -90 deg). CPL rotation is now **90.0** (was 270.0).
- EasyEDA C8465 footprint at 0 deg: horizontal, pin 1 = left pad, wire-entry arrows point DOWN, and the pin row is 4.5 mm from the bottom (wire-entry) edge (Kangnex datasheet: pin row 4.5 mm from the wire face, 5.5 mm from the back).
- Rotating that library footprint 90 deg CCW turns "down" into "right", so CPL 90 puts the wire entry facing the RIGHT board edge. verify_cpl.py checks this geometrically: board wire-entry direction (1, 0) = EasyEDA wire entry at CPL 90 (1, 0) for J1, J2 and J3.
- Centres unchanged: J1 (169.0000, -64.5400), J2 (169.0000, -80.5400), J3 (169.0000, -96.5400). Footprint origins moved to the bottom pad: J1 (169.0, 67.08), J2 (169.0, 83.08), J3 (169.0, 99.08).
- Pin order kept: pin 1 = TOP pad (+5V IN / SECOP T / THERM T), pin 2 = BOTTOM pad (GND / SECOP C / THERM C). The flip swaps which pad is on top, so the pad numbers in the footprint were swapped (library and board together) to keep pin 1 on top; schematic unchanged, parity intact.
- Consequence: at CPL 90 the EasyEDA pin-1 pad lands on the BOTTOM terminal, while board pin 1 is the TOP terminal. Both holes are identical 1.5 mm drills with 2.8 mm pads, the housing carries no polarity, and JLCPCB placement uses the body orientation, so this does not change the assembled result. Confirm wire entries face right in the JLCPCB 3D placement preview before paying.
- Housing: body now spans x 163.5 to 173.5 mm (wire-entry face at 173.5, board edge 175.0, 1.5 mm gap); courtyard ends at 174.65.

## J8 (JST B4B-XH-A(LF)(SN), LCSC C144395) and the new button/LED parts

- JST XH datasheet, top entry, 3 circuits or more: hole dia 0.9 mm +0.1/-0 (0.9 to 1.0 mm), pitch 2.5 mm, body depth 5.75 mm. KiCad footprint drill 0.95 mm, pad 1.7 x 1.95 mm. EasyEDA C144395 pads: hole dia 1.0 mm (radius 1.9685 x 10 mil), pad dia 1.70 mm, pitch 9.843 x 10 mil = 2.5 mm.
- EasyEDA C144395 footprint at 0 deg (official library): horizontal, pin 1 on the RIGHT, latch-side outline toward the bottom. EasyEDA origin is the pad centre (pin 1 x +14.76, pin 4 x -14.76 units from origin).
- KiCad footprint at 0 deg: pin 1 on the LEFT, latch features on top. Board J8 is KiCad 0 deg, pin 1 (square pad, +5V) on the left. CPL rotation 180 turns EasyEDA pin 1 from right to left and its bottom latch outline to the top, matching the board. verify_cpl.py: pin1 board dir (-1, 0), expected (-1, 0), OK.
- J8 CPL centre = pad bounding-box centre (156.2500, -109.9000). Pin 1 anchor is (152.5, 109.9).
- Q3 (MMBT3904 C20526) uses the same SOT-23 +180 offset as Q1/Q2: CPL 180.
- R6-R9, C3 are non-polarised 0603 parts.

## All rows

| Ref | Footprint | KiCad anchor (x,-y) | CPL Mid X | CPL Mid Y | Pad-bbox centre | Centred | KiCad rot | CPL rot | Orientation | Detail |
|---|---|---|---|---|---|---|---|---|---|---|
| C1 | CP_Elec_6.3x5.4 | (149.000,-58.000) | 149.000 | -58.000 | (149.000,-58.000) | YES | 180.0 | 180.0 | OK | pin1 board dir (1, 0), expected (1, 0) |
| C2 | C_0603_1608Metric | (156.000,-57.500) | 156.000 | -57.500 | (156.000,-57.500) | YES | 180.0 | 180.0 | n/a (non-polarised) |  |
| C3 | C_0603_1608Metric | (155.600,-96.200) | 155.600 | -96.200 | (155.600,-96.200) | YES | 0.0 | 0.0 | n/a (non-polarised) |  |
| D1 | D_SOD-123 | (153.000,-71.000) | 153.000 | -71.000 | (153.000,-71.000) | YES | 180.0 | 180.0 | OK | pin1 board dir (1, 0), expected (1, 0) |
| D2 | LED_0805_2012Metric | (160.000,-71.500) | 160.000 | -71.500 | (160.000,-71.500) | YES | 180.0 | 180.0 | OK | pin1 board dir (1, 0), expected (1, 0) |
| D3 | D_SMA | (157.000,-64.500) | 157.000 | -64.500 | (157.000,-64.500) | YES | 180.0 | 180.0 | OK | pin1 board dir (1, 0), expected (1, 0) |
| J1 | TerminalBlock_WJ500V-5.08-2P_1x02_P5.08mm_Horizontal | (169.000,-67.080) | 169.000 | -64.540 | (169.000,-64.540) | YES | 90.0 | 90.0 | pin1 reversed vs EasyEDA (identical holes; judged by wire entry below) | pin1 board dir (0, -1), expected (0, 1) |
| J2 | TerminalBlock_WJ500V-5.08-2P_1x02_P5.08mm_Horizontal | (169.000,-83.080) | 169.000 | -80.540 | (169.000,-80.540) | YES | 90.0 | 90.0 | pin1 reversed vs EasyEDA (identical holes; judged by wire entry below) | pin1 board dir (0, -1), expected (0, 1) |
| J3 | TerminalBlock_WJ500V-5.08-2P_1x02_P5.08mm_Horizontal | (169.000,-99.080) | 169.000 | -96.540 | (169.000,-96.540) | YES | 90.0 | 90.0 | pin1 reversed vs EasyEDA (identical holes; judged by wire entry below) | pin1 board dir (0, -1), expected (0, 1) |
| J4 | PinSocket_1x15_P2.54mm_Vertical_Drill1.05mm | (113.000,-62.000) | 113.000 | -79.780 | (113.000,-79.780) | YES | 0.0 | 270.0 | OK | pin1 board dir (0, -1), expected (0, -1) |
| J5 | PinSocket_1x15_P2.54mm_Vertical_Drill1.05mm | (138.400,-62.000) | 138.400 | -79.780 | (138.400,-79.780) | YES | 0.0 | 270.0 | OK | pin1 board dir (0, -1), expected (0, -1) |
| J8 | JST_XH_B4B-XH-A_1x04_P2.50mm_Vertical | (152.500,-109.900) | 156.250 | -109.900 | (156.250,-109.900) | YES | 0.0 | 180.0 | OK | pin1 board dir (-1, 0), expected (-1, 0) |
| K1 | Relay_DPDT_Omron_G6K-2F-Y | (152.500,-80.000) | 152.500 | -80.000 | (152.500,-80.000) | YES | 0.0 | 270.0 | OK | pin1 board dir (-1, -1), expected (-1, -1) |
| Q1 | SOT-23 | (147.000,-70.500) | 147.000 | -70.500 | (147.000,-70.500) | YES | 0.0 | 180.0 | OK | pin1 board dir (-1, -1), expected (-1, -1) |
| Q2 | SOT-23 | (147.000,-88.500) | 147.000 | -88.500 | (147.000,-88.500) | YES | 0.0 | 180.0 | OK | pin1 board dir (-1, -1), expected (-1, -1) |
| Q3 | SOT-23 | (146.300,-99.300) | 146.300 | -99.300 | (146.300,-99.300) | YES | 0.0 | 180.0 | OK | pin1 board dir (-1, -1), expected (-1, -1) |
| R1 | R_0603_1608Metric | (143.500,-71.500) | 143.500 | -71.500 | (143.500,-71.500) | YES | 180.0 | 180.0 | n/a (non-polarised) |  |
| R2 | R_0603_1608Metric | (143.500,-86.000) | 143.500 | -86.000 | (143.500,-86.000) | YES | 180.0 | 180.0 | n/a (non-polarised) |  |
| R3 | R_0603_1608Metric | (143.500,-68.000) | 143.500 | -68.000 | (143.500,-68.000) | YES | 0.0 | 0.0 | n/a (non-polarised) |  |
| R4 | R_0603_1608Metric | (143.500,-90.000) | 143.500 | -90.000 | (143.500,-90.000) | YES | 0.0 | 0.0 | n/a (non-polarised) |  |
| R5 | R_0603_1608Metric | (155.000,-73.600) | 155.000 | -73.600 | (155.000,-73.600) | YES | 0.0 | 0.0 | n/a (non-polarised) |  |
| R6 | R_0603_1608Metric | (143.200,-98.000) | 143.200 | -98.000 | (143.200,-98.000) | YES | 90.0 | 90.0 | n/a (non-polarised) |  |
| R7 | R_0603_1608Metric | (143.200,-101.600) | 143.200 | -101.600 | (143.200,-101.600) | YES | 90.0 | 90.0 | n/a (non-polarised) |  |
| R8 | R_0603_1608Metric | (149.800,-98.800) | 149.800 | -98.800 | (149.800,-98.800) | YES | 0.0 | 0.0 | n/a (non-polarised) |  |
| R9 | R_0603_1608Metric | (152.800,-98.800) | 152.800 | -98.800 | (152.800,-98.800) | YES | 0.0 | 0.0 | n/a (non-polarised) |  |
J1 wire-entry board dir (1, 0) | EasyEDA wire entry at CPL rot 90.0 -> (1, 0) | MATCH
J2 wire-entry board dir (1, 0) | EasyEDA wire entry at CPL rot 90.0 -> (1, 0) | MATCH
J3 wire-entry board dir (1, 0) | EasyEDA wire entry at CPL rot 90.0 -> (1, 0) | MATCH
rows 25 ALL OK
J1 wire-entry board dir (1, 0) | EasyEDA wire entry at CPL rot 90.0 -> (1, 0) | MATCH
J2 wire-entry board dir (1, 0) | EasyEDA wire entry at CPL rot 90.0 -> (1, 0) | MATCH
J3 wire-entry board dir (1, 0) | EasyEDA wire entry at CPL rot 90.0 -> (1, 0) | MATCH
rows 18 ALL OK

EasyEDA 0-deg references used: C2887276 + pad left; SOD-123/SMA/LED cathode left; SOT-23 C20526 pin 1 bottom-right; G6K C326376 pin 1 bottom-left; C7499333 header horizontal pin 1 left; C8465 pin 1 left, wire entry bottom.

## R1 value change (2026-12-24, about 9:40 AM ET)

R1 changed from 1 kohm (C21190) to 470 ohm (C23179, UNI-ROYAL 0603WAF4700T5E, 0603, Basic). Same 0603 footprint and position (143.500, -71.500), rotation 180.0 unchanged. CPL coordinates and rotations are unaffected; the BOM comment for R1 is now 470R. verify_cpl.py re-run after the change: rows 18 ALL OK; J1-J3 wire entry MATCH right.
