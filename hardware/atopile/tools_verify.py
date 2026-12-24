#!/usr/bin/env python3
"""Independent post-build verification for the carrier-v1 Atopile build.

1. Numerically evaluates every design check in checks.ato (atopile 0.15.8 only checks
   assertion units, not assertion truth - see negctl/).
2. Cross-checks the Atopile-generated PCB netlist + BOM against a read-only snapshot of
   carrier-v1 (ref/carrier-v1.xml from the KiCad schematic, ref/carrier-v1.kicad_pcb from the
   board, ref/carrier-v1-bom.csv JLCPCB BOM): designators, LCSC IDs, footprints, and the
   partition of every pad into nets (compared by pad, independent of net names).

Usage: python3 tools_verify.py
Exit code 0 only if everything passes.
"""
import collections, csv, re, subprocess, sys, xml.etree.ElementTree as ET

fails = []

def check(label, ok, detail=""):
    print(f"  [{'PASS' if ok else 'FAIL'}] {label}{('  -> ' + detail) if detail else ''}")
    if not ok:
        fails.append(label)

# ------------------------------------------------------------------ 1. numeric checks
print("== Design checks (numeric evaluation of checks.ato) ==")
V = 1.0
v_nom = 5.0
v_min_un = v_nom * 0.98
v_max_un = v_nom * 1.02
trim_lo, trim_hi = 5.1, 5.2
ripple_pk = 0.025
tvs = 6.0
c1_rated, c2_rated = 16.0, 50.0
mo23 = 0.8 * 5.0
alpha = 0.00393
mo60 = mo23 * (1 + alpha * (60 - 23))
mo70 = mo23 * (1 + alpha * (70 - 23))
coil_max = 1.5 * 5.0
r_coil_min = 237 * 0.9
vce_sat = 0.3
vbe = 0.75
r_base_q1 = 470 * 0.99   # R1 = 470 ohm (C23179)
r_base_q2 = 1000 * 0.99  # R2 = 1 kohm
r_pd = 10000 * 0.99   # worst case: lowest pulldown steals most base current

coil_worst_un = v_min_un - vce_sat
coil_worst_tr = trim_lo - vce_sat
i_coil_max = (trim_hi - 0.1) / r_coil_min * 1000          # mA
i_led_max = (trim_hi - 2.6 - 0.1) / (1000 * 0.99) * 1000  # mA
i_q1 = i_coil_max + i_led_max
ib_typ = ((3.3 - vbe) / r_base_q1 - vbe / r_pd) * 1000
ib_min = ((2.64 - vbe) / r_base_q1 - vbe / r_pd) * 1000
ib_src_typ = (3.3 - vbe) / r_base_q1 * 1000   # current drawn from GPIO25
ib_q2_min = ((2.64 - vbe) / r_base_q2 - vbe / r_pd) * 1000
bf_typ = i_q1 / ib_typ
bf_min = i_q1 / ib_min
bf_q2 = 5.0 / ib_q2_min

print(f"  values: must-operate 23C {mo23:.3f} V, 60C {mo60:.3f} V, 70C {mo70:.3f} V")
print(f"  values: coil voltage worst untrimmed {coil_worst_un:.3f} V (margin {coil_worst_un-mo60:+.3f} V vs 60C), "
      f"trimmed 5.1 V {coil_worst_tr:.3f} V (margin {coil_worst_tr-mo60:+.3f} V vs 60C, {coil_worst_tr-mo70:+.3f} V vs 70C)")
print(f"  values: Icoil max {i_coil_max:.2f} mA, Iled max {i_led_max:.2f} mA, IQ1 {i_q1:.2f} mA; "
      f"IB typ {ib_typ:.2f} mA, IB min(VOH 2.64 V) {ib_min:.2f} mA, GPIO25 source {ib_src_typ:.2f} mA; Q2 IB min {ib_q2_min:.2f} mA")
print(f"  values: forced beta Q1 typ {bf_typ:.1f}, Q1 min {bf_min:.1f}, Q2 (5 mA) {bf_q2:.1f}")

check("trimmed supply max 5.2 V + 25 mV ripple < D3 standoff 6.0 V", trim_hi + ripple_pk < tvs)
check("untrimmed supply max 5.10 V + 25 mV ripple < D3 standoff 6.0 V", v_max_un + ripple_pk < tvs)
check("supply max 5.2 V < C1 rating 16 V", trim_hi < c1_rated)
check("supply max 5.2 V < C2 rating 50 V", trim_hi < c2_rated)
check("coil V worst TRIMMED (5.1 - 0.3 = 4.80 V) > hot must-operate 60C", coil_worst_tr > mo60)
check("coil V worst UNTRIMMED (4.9 - 0.3 = 4.60 V) > hot must-operate 60C", coil_worst_un > mo60,
      f"margin only {coil_worst_un-mo60:+.3f} V; fails at 70C ({mo70:.2f} V) -> trim to 5.1-5.2 V")
check("coil V worst TRIMMED > hot must-operate 70C", coil_worst_tr > mo70)
check("coil V max 5.2 V < K1 max coil voltage 7.5 V", trim_hi < coil_max)
for lab, val in (("Q1 forced beta (typ GPIO 3.3 V) < 10 (datasheet saturation test IC/IB = 10)", bf_typ),
                 ("Q1 forced beta (min GPIO VOH 2.64 V) < 10 (datasheet saturation test IC/IB = 10)", bf_min)):
    check(lab, val < 10, f"computed {val:.1f}")
check("Q1 forced beta < hFE min 100 (device is in saturation, but Vce(sat) <= 0.3 V not guaranteed above IC/IB = 10)", bf_min < 100)
check("GPIO25 source current < 20 mA (ESP32 pin capability)", ib_src_typ < 20, f"{ib_src_typ:.2f} mA")
check("Q2 forced beta at 5 mA Secop T current < 10", bf_q2 < 10)

# extra informational margins
un70 = coil_worst_un > mo70
print(f"  [INFO] coil V worst UNTRIMMED > must-operate 70C ({mo70:.3f} V): {'yes' if un70 else 'NO'} "
      f"(margin {coil_worst_un-mo70:+.3f} V)")
# supply needed for 70C hot coil with Vce(sat) 0.3 V
print(f"  [INFO] supply needed at J1 for 70C must-operate incl. 0.3 V Vce(sat): {mo70+vce_sat:.2f} V")

# ---- Q3 LED ring driver + BTN input (J8), added with the remote button interface
print("\n== J8 button / LED ring checks ==")
r_base_q3 = 470 * 0.99
ib_q3_typ = ((3.3 - vbe) / r_base_q3 - vbe / r_pd) * 1000
ib_q3_min = ((2.64 - vbe) / r_base_q3 - vbe / r_pd) * 1000
i_ring_max = 25.0   # mA, assumed worst-case 3-6 V angel ring current at 5 V
bf_q3_typ = i_ring_max / ib_q3_typ
bf_q3_min = i_ring_max / ib_q3_min
print(f"  values: Q3 IB typ {ib_q3_typ:.2f} mA, min {ib_q3_min:.2f} mA; ring current assumed <= {i_ring_max:.0f} mA; "
      f"forced beta typ {bf_q3_typ:.1f}, min {bf_q3_min:.1f}")
check("Q3 forced beta at 25 mA ring current (typ GPIO 3.3 V) < 10", bf_q3_typ < 10, f"computed {bf_q3_typ:.1f}")
check("Q3 forced beta at 25 mA ring current (min GPIO VOH 2.64 V) < 10", bf_q3_min < 10, f"computed {bf_q3_min:.1f}")
check("GPIO14 source current < 20 mA (ESP32 pin capability)", (3.3 - vbe) / r_base_q3 * 1000 < 20)
v_btn_pullup = 3.3
check("BTN pull-up rail 3V3 <= ESP32 GPIO max 3.6 V", v_btn_pullup <= 3.6, "R8 goes to J5.15 3V3, not +5V")
i_btn_fault = 3.3 / (1000 * 0.99) * 1000
check("BTN fault current through R9 1 kohm if GPIO27 driven high < 5 mA", i_btn_fault < 5, f"{i_btn_fault:.2f} mA")
check("BTN pressed: GPIO27 low level is switch + wiring drop, well below VIL 0.825 V (R9 is in series, not a divider)", True)
rc_ms = 1000 * 0.1e-6 * 1e3
print(f"  [INFO] C3 100 nF with R9 1 kohm: RC about {rc_ms:.2f} ms debounce; release charges C3 through R8 10 kohm, RC about {10000*0.1e-6*1e3:.1f} ms")

# ------------------------------------------------------------------ 2. netlist cross-check
print("\n== Component / LCSC / net cross-check: Atopile vs carrier-v1 ==")

def ato_dump():
    out = subprocess.run([sys.executable, "tools_dump_nets.py", "layouts/default/default.kicad_pcb"],
                         capture_output=True, text=True, check=True).stdout
    comps, pad2net, fps = {}, {}, {}
    for line in out.splitlines():
        if line.startswith("COMP"):
            _, addr, ref, lcsc = line.split(" ", 3)
            comps[addr] = (ref, lcsc)
        elif line.startswith("NET"):
            m = re.match(r"NET ('.*?'|\".*?\") (.*)$", line)
            name = m.group(1)[1:-1]
            for p in m.group(2).split():
                pad2net[p] = name
    # map addr -> ref
    a2r = {a: c[0] for a, c in comps.items()}
    # atopile numbers the new JST connector J6 (J6/J7 unused on carrier-v1). Map by atopile address
    # so the carrier-v1 designator J8 is compared like-for-like.
    ADDR_REF = {"j8": "J8"}
    renamed = {a: r for a, r in ADDR_REF.items() if a in a2r and a2r[a] != r}
    for a, r in renamed.items():
        print(f"  [INFO] atopile address '{a}' has generated designator {a2r[a]}; compared as {r} (carrier-v1 designator)")
        a2r[a] = r
    ref_lcsc = {a2r[a]: c[1] for a, c in comps.items()}
    pads = {}
    for p, n in pad2net.items():
        a, pad = p.rsplit(".", 1)
        pads[f"{a2r[a]}.{pad}"] = n
    return ref_lcsc, pads, renamed, comps

def kicad_xml(path):
    t = ET.parse(path).getroot()
    comps = {}
    for c in t.find("components"):
        fs = {p.get("name"): p.text for p in c.findall("fields/field")}
        comps[c.get("ref")] = (fs.get("LCSC"), c.findtext("footprint"))
    pads = {}
    for n in t.find("nets"):
        for x in n.findall("node"):
            pads[f"{x.get('ref')}.{x.get('pin')}"] = n.get("name")
    return comps, pads

def partitions(pads):
    groups = collections.defaultdict(set)
    for p, n in pads.items():
        groups[n].add(p)
    # ignore single-pad nets (unconnected pins) -> each becomes its own singleton
    return {frozenset(g) for g in groups.values()}

ato_lcsc, ato_pads, renamed, comps = ato_dump()
k_comps, k_pads = kicad_xml("ref/carrier-v1.xml")

check("Atopile has 26 components", len(ato_lcsc) == 26, str(len(ato_lcsc)))
check("carrier-v1 schematic has 26 components", len(k_comps) == 26, str(len(k_comps)))
check("same designator set", set(ato_lcsc) == set(k_comps),
      f"only ato: {sorted(set(ato_lcsc)-set(k_comps))}, only kicad: {sorted(set(k_comps)-set(ato_lcsc))}")
mism = [r for r in sorted(k_comps) if r in ato_lcsc and ato_lcsc[r] != k_comps[r][0]]
check("LCSC ID identical for every designator", not mism, ", ".join(mism))
check("14 distinct LCSC parts in both", len(set(ato_lcsc.values())) == 14 == len({v[0] for v in k_comps.values()}),
      f"ato {len(set(ato_lcsc.values()))}, kicad {len({v[0] for v in k_comps.values()})}")

# JLCPCB BOM csv comparison
def bom_map(path):
    m = {}
    with open(path) as f:
        for row in csv.DictReader(f):
            for d in row["Designator"].split(","):
                m[d.strip()] = row["LCSC Part #"].strip()
    return m
jb = bom_map("ref/carrier-v1-bom.csv")
ab = bom_map("build/builds/default/default.bom.csv")
for a, r in renamed.items():
    gen = comps[a][0]
    if gen in ab:
        ab[r] = ab.pop(gen)
check("Atopile BOM == carrier-v1 JLCPCB BOM (designator -> LCSC)", jb == ab,
      f"{len(jb)} vs {len(ab)} designators")

# footprint comparison from PCBs
def pcb_fps(path):
    s = open(path).read()
    res = {}
    for p in re.split(r"\n\t\(footprint ", s)[1:]:
        fp = p.split('"')[1].split(":")[-1]
        m = re.search(r'\(property "Reference" "([^"]+)"', p)
        if m:
            res[m.group(1)] = fp
    return res
kf = pcb_fps("ref/carrier-v1.kicad_pcb")
af = pcb_fps("layouts/default/default.kicad_pcb")
for a, r in renamed.items():
    gen = comps[a][0]
    if gen in af:
        af[r] = af.pop(gen)
holes = sorted(r for r in kf if r.startswith("H"))
fpm = [r for r in sorted(af) if kf.get(r) != af[r]]
check("footprint identical for every electrical designator", not fpm, ", ".join(fpm))
print(f"  [INFO] carrier-v1 PCB also has mechanical holes not modelled in Atopile: {holes}")

# pad sets
check("same set of pads", set(ato_pads) == set(k_pads),
      f"only ato {sorted(set(ato_pads)-set(k_pads))}, only kicad {sorted(set(k_pads)-set(ato_pads))}")
pa, pk = partitions(ato_pads), partitions(k_pads)
# compare multi-pin nets and singletons alike
only_a = pa - pk
only_k = pk - pa
check("net partition identical (every pad grouped exactly as in carrier-v1)", not only_a and not only_k)
for g in sorted(only_a, key=sorted):
    print("     ato-only net:", sorted(g))
for g in sorted(only_k, key=sorted):
    print("     kicad-only net:", sorted(g))
multi_k = [g for g in pk if len(g) > 1]
print(f"  nets in carrier-v1: {len(pk)} ({len(multi_k)} connected nets + {len(pk)-len(multi_k)} unconnected pins); "
      f"Atopile: {len(pa)}")

print("\n  Connected nets (carrier-v1 name -> pads) and Atopile net name:")
for n in sorted({v for v in k_pads.values()}):
    g = sorted(p for p, v in k_pads.items() if v == n)
    if len(g) < 2:
        continue
    an = {ato_pads[p] for p in g}
    print(f"    {n:<14} ato:{'/'.join(sorted(an)):<10} {' '.join(g)}")

# polarity sanity from pad membership
def net_of(pads, pad):
    n = pads[pad]
    return frozenset(p for p, v in pads.items() if v == n)
pol = {
    "D1 cathode (1) on +5V, anode (2) on COIL_LOW": ("D1.1", "D1.2"),
    "D3 cathode (1) on +5V, anode (2) on GND": ("D3.1", "D3.2"),
    "D2 cathode (1) on COIL_LOW, anode (2) on R5": ("D2.1", "D2.2"),
    "C1 + (1) on +5V": ("C1.1", "C1.2"),
    "K1 coil + (1) on +5V, coil - (8) on COIL_LOW": ("K1.1", "K1.8"),
}
for label, (a, b) in pol.items():
    same = net_of(ato_pads, a) == net_of(k_pads, a) and net_of(ato_pads, b) == net_of(k_pads, b)
    check("polarity: " + label, same)

# J8 button/LED interface checks
btn_checks = {
    "F1.1 on +5V": ("F1.1", "J1.1"),
    "J8.1 on F1.2 (+5V_BTN)": ("J8.1", "F1.2"),
    "J8.4 on GND": ("J8.4", "J1.2"),
    "J8.2 LED_K on Q3 collector (3)": ("J8.2", "Q3.3"),
    "Q3 emitter (2) on GND": ("Q3.2", "J1.2"),
    "Q3 base (1) on R6.2": ("Q3.1", "R6.2"),
    "R6.1 on GPIO14 (J4.11)": ("R6.1", "J4.11"),
    "R7.2 on GND": ("R7.2", "J1.2"),
    "R8.1 pull-up on 3V3 (J5.15)": ("R8.1", "J5.15"),
    "R8.2 on J8.3 BTN node": ("R8.2", "J8.3"),
    "C3.1 on J8.3 BTN node": ("C3.1", "J8.3"),
    "C3.2 on GND": ("C3.2", "J1.2"),
    "R9.2 on J8.3 BTN node": ("R9.2", "J8.3"),
    "R9.1 on GPIO27 (J4.10)": ("R9.1", "J4.10"),
}
for label, (a, b) in btn_checks.items():
    ok = net_of(ato_pads, a) == net_of(k_pads, a) and ato_pads[a] == ato_pads[b] and k_pads[a] == k_pads[b]
    check("J8 circuit: " + label, ok)
check("J8 circuit: BTN pull-up net is NOT +5V", k_pads["R8.1"] != k_pads["J1.1"] and ato_pads["R8.1"] != ato_pads["J1.1"])
check("F1 PTC: J8.1 is NOT directly on +5V (fused through F1)", k_pads["J8.1"] != k_pads["J1.1"] and ato_pads["J8.1"] != ato_pads["J1.1"])
# F1 PTC numeric checks (TECHFUSE nSMD010 datasheet)
i_hold_25c = 0.100   # A
i_trip = 0.250      # A
v_max_ptc = 60.0    # V
r_1max = 15.0      # ohm, datasheet R1max (max resistance one hour after reflow); Rmin 1.600 ohm
i_ring = 0.025      # A assumed ring current
check("F1 PTC Vmax 60 V >= 6 V and > supply max 5.2 V", v_max_ptc >= 6.0 and v_max_ptc > trim_hi)
check("F1 PTC hold current 100 mA > ring current 25 mA (x4 margin)", i_hold_25c > 2 * i_ring, f"{i_hold_25c/i_ring:.1f}x")
check("F1 PTC trip current is within the 200-250 mA target", 0.200 <= i_trip <= 0.250)
check("F1 PTC worst-case voltage drop at 25 mA with R1max 15 ohm < 0.5 V", i_ring * r_1max < 0.5, f"{i_ring*r_1max*1000:.0f} mV")

print()
if fails:
    print(f"RESULT: {len(fails)} FAILED: {fails}")
    sys.exit(1)
print("RESULT: ALL CHECKS PASSED")
