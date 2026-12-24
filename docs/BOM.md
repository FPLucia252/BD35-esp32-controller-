# S/V A Ten - ESP32 DevKit Carrier Board (carrier-v1) - BOM and JLCPCB cost estimate

Plug-in 30-pin ESP32 DevKit carrier: 1x DPDT gold-contact fail-safe relay + NPN 5 kHz PWM speed stage + 4-pin J8 for the remote 3-6 V angel-ring button/LED.
12 V marine power stays off-board in the isolated MEAN WELL DDR-15G-5 (datasheet: 4 kVdc reinforced I/O isolation, 9-36 V input, 5 V output).
LCSC/JLCPCB data checked live on 24 Dec 2026 through the JLCPCB parts search, all 14 LCSC parts re-checked about 2:55 PM ET. Prices are the qty-1 unit price in USD.

## Board BOM (26 placed parts per board)

| Ref | Qty | Part | LCSC | Type / package | JLCPCB library | Stock | Unit $ | 5 boards $ |
|---|---:|---|---|---|---|---:|---:|---:|
| K1 | 1 | Omron G6K-2F-Y DC5, DPDT signal relay, gold-clad contacts (min. load test DC 10 mV / 10 uA), coil 237 ohm, 21.1 mA | C326376 | SMD | Extended | 2,321 | 2.0791 | 10.40 |
| Q1, Q2, Q3 | 3 | MMBT3904 NPN (Q3 = low-side PWM driver for the J8 LED ring) | C20526 | SOT-23 | Basic | 3,154,863 | 0.0103 | 0.15 |
| D1 | 1 | 1N4148W flyback diode | C81598 | SOD-123 | Basic | 2,733,497 | 0.0122 | 0.06 |
| D2 | 1 | Green LED, "ESP32 in control" | C2297 | 0805 | Basic | 3,127,905 | 0.0163 | 0.08 |
| D3 | 1 | MDD SMAJ6.0A 6 V unidirectional TVS | C364284 | SMA (DO-214AC) | Extended | 162,054 | 0.0419 | 0.21 |
| R1, R6 | 2 | UNI-ROYAL 0603WAF4700T5E 470 ohm 1% (Q1 / Q3 base resistors) | C23179 | 0603 | Basic | 4,470,475 | 0.0018 | 0.02 |
| R2, R5, R9 | 3 | UNI-ROYAL 0603WAF1001T5E 1 kohm 1% (R9 = BTN series protection to GPIO27) | C21190 | 0603 | Basic | 29,803,997 | 0.0015 | 0.02 |
| R3, R4, R7, R8 | 4 | 10 kohm 1% (R7 = Q3 base pulldown, R8 = BTN pull-up to 3V3) | C25804 | 0603 | Basic | 45,356,387 | 0.0017 | 0.03 |
| C1 | 1 | 100 uF 16 V electrolytic | C2887276 | SMD D6.3x5.4 | Extended | 592,167 | 0.0302 | 0.15 |
| C2, C3 | 2 | 100 nF 50 V X7R (C3 = BTN debounce to GND) | C14663 | 0603 | Basic | 32,436,324 | 0.0044 | 0.04 |
| J1, J2, J3 | 3 | WJ500V-5.08-2P 2-pin 5.08 mm screw terminal | C8465 | Through-hole | Extended | 256,319 | 0.1274 | 1.91 |
| J4, J5 | 2 | ZX-PM2.54-1-15PY 1x15 female header, 2.54 mm, 8.5 mm high | C7499333 | Through-hole | Extended | 21,305 | 0.2128 | 2.13 |
| J8 | 1 | JST B4B-XH-A(LF)(SN) 4-pin XH header, 2.5 mm, vertical top entry (remote button/LED) | C144395 | Through-hole | Extended | 339,570 | 0.0497 | 0.25 |
| F1 | 1 | TECHFUSE nSMD010 PTC resettable fuse, 100 mA hold / 250 mA trip, 60 V, in series between +5V and J8.1 (protects the button cable and Q3 if J8.1 is shorted to J8.2) | C70065 | 1206 | Extended | 1,174,193 | 0.0295 | 0.15 |
| **Total** | **26** | | **14 distinct LCSC parts** | | **7 Basic / 7 Extended** | | | **15.61** |

Off-board, bought separately: 1x 30-pin ESP32 DevKit V1 (DOIT or clone, about $5-7), 1x MEAN WELL DDR-15G-5, 1x JST XHP-4 housing + 4x XH crimp contacts for the J8 cable, and the 16 mm 3-6 V momentary stainless angel-ring switch (blue ring for the fridge, white ring for the freezer).

Part count by library: Basic = Q1-Q3, D1, D2, R1-R9, C2, C3 (16 parts, 7 lines). Extended = K1, D3, C1, F1, J1-J3, J4-J5, J8 (10 parts, 7 lines).

Cheaper header option: C25503121 (2541FV-15P-B, 1x15 female 2.54 mm), Extended, stock 3,841, $0.0896. Saves about $1.23 per 5 boards. Check its height and fit before swapping.
Relay alternatives in stock: TQ2-5V C46047 (through-hole), RY5W-K C471587 (through-hole). The SMD Omron G6K-2F-Y was chosen so JLCPCB can place it.

## JLCPCB cost estimate for 5 boards (Economic PCBA, 2-layer, single side)

Fee basis: JLCPCB price page (updated 22 Oct 2026): Economic setup $8.18, stencil $1.53, SMT $0.0016 per joint, manual/through-hole assembly $0.0164 per joint, hand-soldering labor $3.58 per order, Extended feeder loading $3.07 per part type. PCB fabrication for a small 2-layer board is estimated at $2. Shipping to the US/Bahamas by express is estimated at $22-30 (earlier v3.3 estimate: $26-29 DDP). These are estimates, not a JLCPCB quote.

Joints per board: SMT 49 (K1 8, Q1-Q3 9, D1 2, D2 2, D3 2, F1 2, R1-R9 18, C1 2, C2-C3 4). Through-hole 40 (J1-J3 6, J4-J5 30, J8 4).

| Item | Fully populated (JLCPCB solders everything) | SMT only (Captain Bob solders J1-J5, J8) |
|---|---:|---:|
| PCB fabrication, 5 pcs (estimate) | 2.00 | 2.00 |
| Economic setup + stencil | 9.71 | 9.71 |
| Extended feeder loading, 7 types x $3.07 (4 SMT + 3 through-hole) | 21.49 | 21.49 |
| Components, 5 boards | 15.61 | 15.61 |
| SMT placement, 245 joints x $0.0016 | 0.39 | 0.39 |
| Through-hole hand soldering, $3.58 + 200 joints x $0.0164 | 6.86 | 0.00 |
| Shipping (estimate) | 22-30 | 22-30 |
| **Estimated total** | **about $78-86** | **about $71-79** |

Soldering the through-hole parts by hand saves only about $7, because the 7 Extended feeder fees are charged either way. Recommendation: let JLCPCB assemble 100% of the board. Captain Bob then only plugs in the ESP32 DevKit, lands the 6 field wires in the screw terminals, and plugs the button cable into J8.

Caveats:
- If JLCPCB counts the through-hole Extended parts as not needing a feeder when they are not assembled, the SMT-only order could be about $6 cheaper. Confirm in the JLCPCB quote.
- If JLCPCB requires Standard PCBA for any reason, setup is higher (v3.3 Standard setup was $25.75). Nothing on this board is Standard-only.
- Through-hole footprint check: J1-J3 use the Kangnex WJ500V-5.08-2P footprint, 5.08 mm pitch with 1.50 mm drills, matching the Kangnex PCB layout. Some ESP32 DevKit clones have 0.9 in (22.86 mm) header row spacing instead of 1.0 in (25.4 mm), so measure the actual DevKit before laying out J4/J5.
