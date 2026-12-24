# carrier-v1 in Atopile - build and cross-check report

First built 24 Dec 2026, about 9:34 AM Nassau time, with atopile 0.15.8 (`/home/box/.local/bin/ato`, the existing install).
R1 was changed to 470 ohm in both the Atopile design and carrier-v1; `ref/` holds a fresh snapshot of carrier-v1.
The snapshot matches the live carrier-v1 schematic, PCB and JLCPCB BOM by sha256 at the end of the run.

## Build
    ato build --no-standardize-designators
Result: success, 0 errors, 1 harmless warning ("No pickers and no footprint for CarrierV1.checks", the checks module is not a physical part).
Log: build-log.txt

## Assertion caveat
atopile 0.15.8 checks assertion units but not assertion truth. negctl/ contains deliberately false assertions
(`assert 1V > 2V`, `assert 5.2V < 5.0V`, `x = 5V; assert x within 4V to 4.5V`) and all of them build successfully.
A unit mismatch (`1V > 2A`) does fail. So "ato build succeeded" does not prove the checks hold.
tools_verify.py evaluates every check numerically; output in verify-report.txt.

## Cross-check vs carrier-v1 (verify-report.txt)
- The first cross-check covered the board before the J8 button/LED interface and F1 were added; the current counts are in the F1 section at the end.
- Designators came out identical to carrier-v1 (C1, D1, J1 ... R5).
- LCSC ID identical for every designator, 12 distinct LCSC parts; Atopile BOM equals carrier-v1/jlcpcb/carrier-v1-bom.csv.
- Footprint identical for every electrical designator.
- Net partition identical: 38 nets (13 connected nets + 25 unconnected header pins), every pad grouped exactly as in the KiCad netlist.
- Polarity confirmed: D1, D2, D3 cathodes, C1 +, K1 coil polarity and contact mapping (3 COM1 SECOP_T, 2 NC1 THERM_T, 4 NO1 PWM_SINK, 6 COM2 SECOP_C, 7 NC2 THERM_C, 5 NO2 GND).
- Not modelled: mechanical holes H1-H6 (no electrical nets).
- Cosmetic: Atopile named the +5V and GND nets "1" and "2" (after a pin name). Connectivity is unaffected.

## Electrical findings
Updated 24 Dec 2026, about 9:40 AM Nassau time, after R1 was changed from 1 kohm (C21190) to 470 ohm (C23179).
1. Q1 base drive: resolved. With R1 = 470 ohm from 3.3 V GPIO25 and R3 10k pulldown, IB is about 5.40 mA at GPIO 3.3 V
   and about 3.99 mA at the ESP32 minimum VOH of 2.64 V (R1 -1 %, R3 -1 %). Q1 collector current is up to about 26.4 mA
   (coil at 5.2 V, coil -10 %, plus D2 LED). Forced beta IC/IB is about 4.9 typical and about 6.6 worst case, below the
   IC/IB = 10 at which the MMBT3904 datasheet guarantees VCE(sat) <= 0.3 V. GPIO25 source current is about 5.5 mA.
   (Before the change, with R1 1 kohm, forced beta was about 10.6 typical / 14.4 worst case.)
2. Hot-coil margin confirms the earlier review. Must-operate rises from 4.00 V at 23 C to about 4.58 V at 60 C and
   4.74 V at 70 C (copper +0.393 %/K). Worst case untrimmed: 4.90 V supply - 0.3 V VCE(sat) = 4.60 V, only +0.02 V over
   the 60 C figure and 0.14 V short at 70 C, before finding 1. Trimmed to 5.1 V: 4.80 V, +0.22 V at 60 C and +0.06 V at 70 C.
   So the 5.1-5.2 V trim is needed, and it should be checked at the highest compartment temperature.
3. Supply vs ratings passes: 5.2 V + 25 mV ripple < D3 standoff 6.0 V, < C1 16 V, < C2 50 V, < K1 coil max 7.5 V.
4. Q2 passes easily: forced beta about 2.7 at 5 mA Secop T current.

## J8 remote button / LED ring update (24 Dec 2026, about 1:50 PM Nassau time)

Added to match carrier-v1: J8 JST B4B-XH-A (C144395), Q3 MMBT3904 (C20526), R6 470 ohm (C23179), R7 and R8 10 kohm (C25804),
R9 1 kohm (C21190), C3 100 nF (C14663). J8 pins: 1 +5V (later fed through F1 as +5V_BTN), 2 LED_K (Q3 collector), 3 BTN switch node (R8 pull-up to 3V3 on J5.15,
C3 to GND, R9 to GPIO27 on J4.10), 4 GND. Q3 base from GPIO14 (J4.11) through R6, R7 base to GND.

- ato build --no-standardize-designators: success, 0 errors, 2 harmless warnings (the two checks modules are not physical parts).
- python3 tools_verify.py: RESULT: ALL CHECKS PASSED, 48 PASS, 0 FAIL.
- 25 components in both, 13 distinct LCSC parts, same designators, LCSC IDs, footprints and BOM.
- Net partition identical: 41 nets (19 connected nets + 22 unconnected header pins).
- J8 circuit checks pass, including R8 pull-up on 3V3 (J5.15) and not on +5V.
- Q3 forced beta at an assumed 25 mA ring current: about 4.6 typical, 6.3 at minimum GPIO VOH, both below 10.
- Designator note: atopile numbered the new connector J6 because J6/J7 are unused. tools_verify.py maps atopile address 'j8'
  to the carrier-v1 designator J8 before comparing. The generated Atopile layout/BOM still says J6.
- ref/ holds a fresh snapshot of the updated carrier-v1 schematic, PCB, ERC report and JLCPCB BOM.

## F1 PTC fuse update (24 Dec 2026, about 3:00 PM Nassau time)

Added F1, TECHFUSE nSMD010 1206 PTC resettable fuse (C70065, 100 mA hold, 250 mA trip, 60 V), in series between +5V and J8.1.
F1.1 is on +5V, F1.2 and J8.1 are on the new +5V_BTN net. Footprint PTC_1206_nSMD_Land1.0x1.9mm (datasheet land: pads 1.0 x 1.9 mm, gap 2.0 mm).

- ato build --no-standardize-designators: success, 0 errors, 2 harmless warnings (the two checks modules are not physical parts).
- python3 tools_verify.py: RESULT: ALL CHECKS PASSED, 54 PASS, 0 FAIL.
- 26 components in both, 14 distinct LCSC parts, same designators, LCSC IDs, footprints and BOM.
- Net partition identical: 42 nets (20 connected nets + 22 unconnected header pins).
- New checks: F1.1 on +5V, J8.1 on F1.2, J8.1 not directly on +5V, PTC Vmax, hold current margin over the ring current, trip current in the 200-250 mA range, worst-case drop at R1max 15 ohm.
- atopile-nets.txt regenerated from the fresh build (includes f1 C70065 and r1 C23179).
- ref/ holds a fresh snapshot of the updated carrier-v1 schematic, PCB, project file, BOM.md and JLCPCB BOM.
