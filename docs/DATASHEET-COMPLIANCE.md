# carrier-v1 - Manufacturer Datasheet & Compliance Check

Checked 24 Dec 2026, about 9:00 AM ET (Nassau time). Sources: the manufacturer datasheet PDF linked from each LCSC product page (downloaded into `datasheets/`), the Omron English G6K datasheet, the MEAN WELL DDR-15 spec sheet (2026-03-31) and DDR installation manual, and the ELEGOO EL-SM-012 manual. LCSC stock and Basic/Extended status were read live from the JLCPCB parts search at the same time.

Board footprint data is taken from `carrier-v1.kicad_pcb` after the audit fixes.

## Summary table

| Ref | Manufacturer / MPN | LCSC | Stock | Library | Land pattern / drill: manufacturer vs board | Verdict |
|---|---|---|---|---|---|---|
| K1 | Omron G6K-2F-Y DC5 | C326376 | 2,321 | Extended | Omron mounting pads 1.8 x 0.8 mm, row spacing 7.0 mm, 3.2 / 2.2 / 2.2 mm pitch; board pads 1.8 x 0.8, same pitch | Match |
| Q1, Q2 | Jiangsu Changjing MMBT3904 | C20526 | 3,156,189 | Basic | SOT-23 standard land; board KiCad SOT-23 | OK |
| D1 | "ST(Semtech)" 1N4148W (LCSC brand field) | C81598 | 2,731,652 | Basic | SOD-123 standard land; board KiCad D_SOD-123 | OK |
| D2 | Hubei KENTO KT-0805G green | C2297 | 3,119,634 | Basic | KENTO pads 1.41 x 1.00 mm, gap 0.93; board pads 0.975 x 1.40, gap 0.90 | Close, OK |
| D3 | MDD (Microdiode) SMAJ6.0A | C364284 | 162,054 | Extended | MDD suggested pad: 1.52 x 1.68 mm, 3.93 mm centre spacing; board KiCad D_SMA 2.5 x 1.8 mm, 4.0 mm spacing | OK (KiCad IPC land is a bit larger, standard for SMA) |
| R1 | UNI-ROYAL 0603WAF4700T5E 470 ohm 1% | C23179 | 4,476,940 | Basic | Uniroyal 0603 recommended pads 0.8 x 0.9 mm; board 0.8 x 0.95 | Match |
| R2, R5 | Uniroyal 0603WAF1001T5E 1 kohm 1% | C21190 | 29,814,602 | Basic | Uniroyal 0603 recommended pads 0.8 x 0.9 mm; board 0.8 x 0.95 | Match |
| R3, R4 | Uniroyal 0603WAF1002T5E 10 kohm 1% | C25804 | 45,323,551 | Basic | Same as above | Match |
| C1 | KNSCHA RVT100UF16V67RV0016 100 uF 16 V | C2887276 | 592,253 | Extended | KNSCHA dia 6.3 land: X 1.6, Y 3.5, gap a 2.1; board pads 3.5 x 1.6, gap 2.1 | Exact match |
| C2 | YAGEO CC0603KRX7R9BB104 100 nF 50 V X7R | C14663 | 31,802,121 | Basic | 0603 standard land | OK, X7R confirmed |
| J1-J3 | Ningbo Kangnex WJ500V-5.08-2P | C8465 | 256,713 | Extended | Kangnex PCB layout: 5.08 mm pitch, hole dia 1.50 mm; board 5.08 mm pitch, 1.50 mm drill, 2.8 mm pads | Exact match |
| J4, J5 | Megastar ZX-PM2.54-1-15PY | C7499333 | 21,305 | Extended | Megastar recommended PCB hole dia 1.02 mm, 2.54 mm pitch, pin 0.64 x 0.40; board now **1.05 mm drill**, 1.7 mm pads | Follows recommendation (see note) |
| off-board | MEAN WELL DDR-15G-5 | - | - | - | DIN rail module | See below |
| off-board | ELEGOO EL-SM-012 30-pin ESP32 DevKit | - | - | - | 25.64 mm row spacing per ELEGOO manual | See nuance |

## Per-part electrical checks

**K1 Omron G6K-2F-Y DC5.** Coil 5 V, 237 ohm +/-10%, 21.1 mA, about 100 mW. Must-operate 80% max of rated (4.0 V) at 23 C coil temperature; must-release 10% min; max coil voltage 150%. Contacts DPDT, Ag with Au-alloy cladding, rated 1 A / 30 VDC, failure rate P level reference 10 uA at 10 mVDC, so the low-current Secop thermostat loop is within the gold-contact range. Ambient -40 to +70 C. Board: coil + on pin 1 (+5V), coil - on pin 8 (COIL_LOW via Q1), which follows Omron's "check coil polarity" note for the polarised -Y coil. Omron terminal diagram (top view): 3 = COM1, 2 = NC1, 4 = NO1, 6 = COM2, 7 = NC2, 5 = NO2. Board matches: de-energised 3-2 and 6-7 connect SECOP to THERM (fail-safe); energised 3-4 and 6-5 connect SECOP_T to Q2 and SECOP_C to GND. D1 1N4148W flyback across the coil (cathode to +5V). Omron cleaning note: no silicone coating or silicone detergent; wash solvent below 40 C.

**Q1, Q2 MMBT3904.** VCEO 40 V, IC 200 mA, PC 200 mW, hFE 100-300 at 10 mA, pinout 1=B, 2=E, 3=C (matches board). Q1 carries the relay coil, 21-23 mA, with base drive through R1 = 470 ohm (was 1 kohm) from 3.3 V GPIO25. Worst-case Q1 collector current about 26.4 mA (coil at 5.2 V, coil -10 %, plus D2 LED). Base current about 5.4 mA at GPIO 3.3 V and about 4.0 mA at the ESP32 minimum VOH 2.64 V (R1 -1 %, R3 pulldown -1 %), so forced beta IC/IB is about 4.9 typical and about 6.6 worst case, below the IC/IB = 10 at which the datasheet guarantees VCE(sat) <= 0.3 V (with 1 kohm it was about 10.6 / 14.4). GPIO source current about 5.5 mA, well within the ESP32 pin capability. Q2 switches the Secop T-C control loop at 5 kHz, a low-current signal loop.

**D1 1N4148W.** VR 75 V, IF 150 mA, VF about 0.7-1 V. Used as relay coil flyback; pin 1 cathode to +5V, correct.

**D2 KENTO KT-0805G.** IF 30 mA max, VF 2.6-3.1 V at 5 mA, VR 5 V. Board runs it from +5V through R5 1 kohm, about 2 mA, well inside ratings. Cathode (green corner mark side in KENTO drawing) goes to COIL_LOW, correct.

**D3 MDD SMAJ6.0A (new).** MDD datasheet (same family sheet as the old SMAJ5.0A): VRWM 6.0 V, VBR 6.67-7.37 V at 10 mA, VC 10.3 V, IR max 800 uA at VRWM, 400 W. **Nuance:** the brief expected IR <= 5 uA at 6 V. No SMAJ6.0A datasheet I checked says that: MDD and Littelfuse (C223993) list 800 uA max at VRWM 6.0 V, ST (C132934) lists 20 uA max. The real benefit is that at the 5 V rail (MEAN WELL 5 V +/-2%, so up to about 5.1 V plus 50 mV ripple) the SMAJ6.0A sits below its 6.0 V standoff, while the old SMAJ5.0A was at or above its 5.0 V standoff where up to 800 uA leakage is allowed. Clamping at 10.3 V is safe for the DevKit VIN regulator input. Cathode (band) to +5V, correct. MDD C364284 chosen: same maker as the previous D3, largest stock (162,054), Extended, $0.0419.

**R1-R5 Uniroyal 0603.** R1 is 470 ohm C23179 (0603WAF4700T5E, 100 mW, 75 V, +/-1 %, Basic); R2-R5 as before. All 100 mW, 75 V max, -55 to +155 C. Worst case here is R5 LED resistor, about 2 mW. Fine.

**C1 KNSCHA 100 uF 16 V.** -55 to +105 C, 2000 h at 105 C, leakage <= 0.01CV or 3 uA. 5 V rail is 31% of rated voltage, good derating. Polarity: pad 1 (+) on the right side of the board on +5V, marked "+" on silkscreen. KNSCHA note: no traces under the end seal is advised for electrolyte leakage; not critical at this voltage.

**C2 YAGEO 100 nF 50 V X7R.** Confirmed X7R (+/-15% over -55 to +125 C), 50 V rating, 5 V applied. Fine as the HF bypass next to C1.

**J1-J3 Kangnex WJ500V-5.08-2P.** Rated 300 V UL / 400 V IEC, 10 A UL / 24 A IEC, 22-12 AWG, -40 to +105 C, torque 0.4 N.m, strip 6-7 mm. Board carries only 5 V supply and Secop thermostat-level signals.

**J4, J5 Megastar ZX-PM2.54-1-15PY.** 3 A, -40 to +105 C, 8.5 mm high, gold flash. Recommended PCB hole 1.02 mm. **Changed from 1.00 mm to 1.05 mm drill**: clears the 1.02 mm recommendation with JLCPCB drill tolerance, annular ring (1.70 - 1.05) / 2 = 0.325 mm, above the 0.1 mm minimum. The footprint is now the local library copy `ATen_Carrier:PinSocket_1x15_P2.54mm_Vertical_Drill1.05mm`.

**MEAN WELL DDR-15G-5 (off-board).** 9-36 VDC input, 5 V / 3 A output (2.7 A at 9-12 V input), tolerance +/-2%, ripple/noise 50 mVp-p (measured with 0.1 uF + 47 uF), max external load capacitance 3300 uF (board has 100 uF + 0.1 uF), I/O isolation 4 kVDC reinforced, input reverse polarity protected by internal MOSFET, no minimum load. Installation manual suggested input fuse: **T3.15A/L250V** on the 12 V input side; recommended wire 18 AWG for up to 7 A; terminal torque 5 kgf-cm; mount vertically on DIN rail, input terminals down. Note: isolation holds only while K1 is released; when K1 is energised, carrier GND connects to SECOP_C (boat 12 V-), as the corrected schematic note now says.

**ELEGOO EL-SM-012 (off-board).** **Nuance:** ELEGOO's manual gives 51.74 x 29 mm and **25.64 mm (1.01 in) between pin rows**, while J4/J5 are 25.40 mm apart. The 0.24 mm difference can make the DevKit bind. Measure a real board with calipers before ordering; if it is 25.64 mm, shift J5 by +0.24 mm. Not changed here because it was not one of the requested fixes.

## CPL orientation basis

Rotations in `jlcpcb/carrier-v1-cpl.csv` follow the earlier audit: C1 = 180 (LCSC/+ pad on right on the board), J4/J5 = 270 (vertical, pin 1 at top), diodes/LED/TVS = 180 (cathode on right on the board), SOT-23 = 180, K1 = 270, terminals = 90 (J1-J3 flipped so the wire entries face the right board edge; see jlcpcb/CPL-VERIFY.md). I could not open JLCPCB's 3D placement preview from the box (no browser), so the final orientation check still has to be done in the JLCPCB preview after upload. Mid X / Mid Y for every row is the pad bounding-box centre, verified by `jlcpcb/verify_cpl.py`.
