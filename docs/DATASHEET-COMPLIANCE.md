# carrier-v1 - Manufacturer Datasheet & Compliance Check

Checked 24 Dec 2026, about 9:00 AM ET (Nassau time). Sources: the manufacturer datasheet PDF linked from each LCSC product page (copies kept with the design working files, and the specs are quoted inline below), the Omron English G6K datasheet, the MEAN WELL DDR-15 spec sheet (2026-03-31) and DDR installation manual, and the ELEGOO EL-SM-012 manual. LCSC stock and Basic/Extended status were read live from the JLCPCB parts search at the same time.

Board footprint data is taken from `carrier-v1.kicad_pcb` after the audit fixes.

## Summary table

| Ref | Manufacturer / MPN | LCSC | Stock | Library | Land pattern / drill: manufacturer vs board | Verdict |
|---|---|---|---|---|---|---|
| K1 | Omron G6K-2F-Y DC5 | C326376 | 2,321 | Extended | Omron mounting pads 1.8 x 0.8 mm, row spacing 7.0 mm, 3.2 / 2.2 / 2.2 mm pitch; board pads 1.8 x 0.8, same pitch | Match |
| Q1, Q2, Q3 | Jiangsu Changjing MMBT3904 | C20526 | 3,154,910 | Basic | SOT-23 standard land; board KiCad SOT-23 | OK |
| D1 | "ST(Semtech)" 1N4148W (LCSC brand field) | C81598 | 2,731,652 | Basic | SOD-123 standard land; board KiCad D_SOD-123 | OK |
| D2 | Hubei KENTO KT-0805G green | C2297 | 3,119,634 | Basic | KENTO pads 1.41 x 1.00 mm, gap 0.93; board pads 0.975 x 1.40, gap 0.90 | Close, OK |
| D3 | MDD (Microdiode) SMAJ6.0A | C364284 | 162,054 | Extended | MDD suggested pad: 1.52 x 1.68 mm, 3.93 mm centre spacing; board KiCad D_SMA 2.5 x 1.8 mm, 4.0 mm spacing | OK (KiCad IPC land is a bit larger, standard for SMA) |
| R1, R6 | UNI-ROYAL 0603WAF4700T5E 470 ohm 1% | C23179 | 4,470,361 | Basic | Uniroyal 0603 recommended pads 0.8 x 0.9 mm; board 0.8 x 0.95 | Match |
| R2, R5, R9 | Uniroyal 0603WAF1001T5E 1 kohm 1% | C21190 | 29,804,273 | Basic | Uniroyal 0603 recommended pads 0.8 x 0.9 mm; board 0.8 x 0.95 | Match |
| R3, R4, R7, R8 | Uniroyal 0603WAF1002T5E 10 kohm 1% | C25804 | 45,359,564 | Basic | Same as above | Match |
| C1 | KNSCHA RVT100UF16V67RV0016 100 uF 16 V | C2887276 | 592,253 | Extended | KNSCHA dia 6.3 land: X 1.6, Y 3.5, gap a 2.1; board pads 3.5 x 1.6, gap 2.1 | Exact match |
| C2, C3 | YAGEO CC0603KRX7R9BB104 100 nF 50 V X7R | C14663 | 32,439,974 | Basic | 0603 standard land | OK, X7R confirmed |
| J1-J3 | Ningbo Kangnex WJ500V-5.08-2P | C8465 | 256,713 | Extended | Kangnex PCB layout: 5.08 mm pitch, hole dia 1.50 mm; board 5.08 mm pitch, 1.50 mm drill, 2.8 mm pads | Exact match |
| J4, J5 | Megastar ZX-PM2.54-1-15PY | C7499333 | 21,305 | Extended | Megastar recommended PCB hole dia 1.02 mm, 2.54 mm pitch, pin 0.64 x 0.40; board now **1.05 mm drill**, 1.7 mm pads | Follows recommendation (see note) |
| J8 | JST B4B-XH-A(LF)(SN) | C144395 | 339,570 | Extended | JST XH top entry, 3+ circuits: hole dia 0.9 +0.1/-0 mm, pitch 2.5 mm; board KiCad JST_XH_B4B-XH-A drill 0.95 mm, pad 1.7 x 1.95, pitch 2.5; EasyEDA hole 1.0 mm, pad 1.7 | Match |
| F1 | TECHFUSE (Alpha-Top / Sea & Land) nSMD010 | C70065 | 1,174,193 | Extended | Datasheet recommended pad layout: pads 1.0 x 1.9 mm, gap 2.0 mm (centres 3.0 mm apart); board footprint `ATen_Carrier:PTC_1206_nSMD_Land1.0x1.9mm` pads 1.0 x 1.9, centres +/-1.5 mm | Exact match |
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

Rotations in `jlcpcb/carrier-v1-cpl.csv` follow the earlier audit: C1 = 180 (LCSC/+ pad on right on the board), J4/J5 = 270 (vertical, pin 1 at top), diodes/LED/TVS = 180 (cathode on right on the board), SOT-23 = 180 (Q1-Q3), K1 = 270, J8 = 180 (EasyEDA C144395 pin 1 right at 0 deg), terminals = 90 (J1-J3 flipped so the wire entries face the right board edge; see jlcpcb/CPL-VERIFY.md). I could not open JLCPCB's 3D placement preview from the box (no browser), so the final orientation check still has to be done in the JLCPCB preview after upload. Mid X / Mid Y for every row is the pad bounding-box centre, verified by `jlcpcb/verify_cpl.py`.

## J8 remote button / LED ring interface (added 24 Dec 2026)

**J8 JST B4B-XH-A(LF)(SN), LCSC C144395.** Genuine JST, vertical top-entry 4-pin, 2.5 mm pitch, 3 A, 250 V, -25 to +85 C, AWG 30-22. JLCPCB live stock 339,612, Extended, $0.0497. JST PCB layout: hole dia 0.9 mm +0.1/-0 for 3 or more circuits, so 0.95 mm on the KiCad footprint is inside the range. Mating parts (off-board): XHP-4 housing and SXH-001T-P0.6 crimp contacts.
Pinout: 1 = +5V_BTN (red, LED+ of the 3-6 V angel ring, which has its own series resistor), 2 = LED_K (black, LED-, Q3 collector), 3 = BTN (blue, NO contact), 4 = GND (green, COM).
Orientation: EasyEDA official footprint at 0 deg has pin 1 on the right and the latch outline at the bottom; KiCad has pin 1 left and latch features on top. Board J8 is KiCad 0 deg with pin 1 left, so CPL rotation 180. CPL centre (156.2500, -108.1000). J8 was moved 1.8 mm up from y = 109.9 to y = 108.1 so its courtyard bottom is at y = 112.025, 1.975 mm from the bottom board edge (y = 114.0).

**Q3 MMBT3904 low-side LED driver.** GPIO14 (J4 pin 11) through R6 470 ohm to the base, R7 10 kohm base to GND so the LED stays off while the ESP32 is in reset. Emitter to GND, collector to J8 pin 2. Base current about (3.3 - 0.7) / 470 = 5.5 mA, enough to saturate Q3 at the roughly 15-25 mA the 3-6 V ring draws at 5 V (forced beta about 4-5).

**Button input on GPIO27 (J4 pin 10).** ESP32 pins are not 5 V tolerant, so the BTN pull-up R8 10 kohm goes to 3V3 (J5 pin 15), not +5V. C3 100 nF from the switch node to GND debounces and filters the long cabinet wire, and R9 1 kohm in series to GPIO27 limits fault current. GPIO27 sees 0 to 3.3 V only.

**+5V bus and bottom edge.** The B.Cu +5V link between the left via (111.0, 97.56) and the right side now runs at y = 111.5 (0.5 mm wide), so its copper edge is 2.25 mm from the bottom board edge (y = 114.0). From x = 152.5 the +5V bus continues right to x = 167.2, then up to F1.

**F1 PTC resettable fuse, TECHFUSE nSMD010, LCSC C70065.** 1206, Vmax 60 V, Imax 100 A, Ihold 100 mA at 25 C, Itrip 250 mA at 25 C, Pd 0.4 W tripped, Rimin 1.6 ohm, R1max 15 ohm (one hour after reflow), -40 to +85 C, UL/TUV. JLCPCB live stock 1,174,193, Extended, $0.0295. F1 sits in series between internal +5V (pad 1) and J8.1 (pad 2, net +5V_BTN). The 3-6 V angel-ring LED draws roughly 15-25 mA at 5 V, well under the 100 mA hold current, and the drop across F1 at 25 mA is about 40 mV at the 1.6 ohm minimum resistance and at most 25 mA x 15 ohm = 0.375 V at the 15 ohm maximum resistance after reflow, so the ring stays close to full brightness. If J8.1 is shorted to J8.2 (LED-) or to GND, the short current is limited by the supply (DDR-15G-5, 3 A) until the PTC trips at 250 mA or more, which protects the off-board cable and Q3 (MMBT3904, 200 mA continuous rating; a PTC trip takes time, so this is protection against sustained shorts, not a fast fuse). Hold current derates with temperature: 85 mA at 40 C, 70 mA at 60 C, 55 mA at 85 C, still above the ring current. Land pattern follows the datasheet recommended pad layout (pads 1.0 x 1.9 mm, gap 2.0 mm). EasyEDA C70065 PCB footprint is horizontal with pads left and right and no polarity mark; F1 is non-polarised, board rotation 0, CPL rotation 0.0, CPL centre (164.3000, -103.9000). F1 is placed to the right of J8, between J3 and the bottom-right mounting hole.

**Design rules.** carrier-v1.kicad_pro now sets min_clearance 0.20 mm, min_track_width 0.20 mm, min_copper_edge_clearance 0.50 mm, min_silk_clearance 0.15 mm, min_via_diameter 0.60 mm, min_via_annular_width 0.15 mm. DRC with all severities: 0 violations, 0 unconnected.
