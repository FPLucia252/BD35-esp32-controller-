
import uuid, re, json
U = lambda: str(uuid.uuid4())
ROOT = U()
LIB = "/workspace/esp32-compressor-pcb/carrier-v1/libs/"
OUT = "/workspace/esp32-compressor-pcb/carrier-v1/carrier-v1.kicad_sch"

def ext(txt, name):
    i = txt.find('(symbol "%s"' % name)
    assert i >= 0, name
    d = 0
    for j in range(i, len(txt)):
        if txt[j] == '(': d += 1
        elif txt[j] == ')':
            d -= 1
            if d == 0: return txt[i:j+1]

libs = {n: open(LIB+n+".kicad_sym").read() for n in ["Device","Connector_Generic","power","Carrier"]}
used = {}
def libsym(lib, name):
    key = f"{lib}:{name}"
    if key not in used:
        s = ext(libs[lib], name)
        s = s.replace(f'(symbol "{name}"', f'(symbol "{key}"', 1)
        used[key] = s
    return key

def pins_of(lib, name):
    s = ext(libs[lib], name)
    res = {}
    for m in re.finditer(r'\(pin\s+\w+\s+\w+\s*\(at ([-\d.]+) ([-\d.]+) (\d+)\)\s*\(length [-\d.]+\).*?\(number "([^"]+)"', s, re.S):
        res[m.group(4)] = (float(m.group(1)), float(m.group(2)))
    return res

def F(v):
    v = round(float(v), 4)
    return str(int(v)) if v == int(v) else str(v)

out = []
PINS = {}

def rot(px, py, angle, mirror):
    x, y = px, -py
    if mirror == 'x': y = -y
    if mirror == 'y': x = -x
    a = angle % 360
    if a == 90: x, y = y, -x
    elif a == 180: x, y = -x, -y
    elif a == 270: x, y = -y, x
    return x, y

def eff(sz=1.27, bold=False, hide=False, just=None):
    s = f"(effects (font (size {sz} {sz}){' (bold yes)' if bold else ''})"
    if just: s += f" (justify {just})"
    if hide: s += " (hide yes)"
    return s + ")"

def sym(lib, name, ref, value, x, y, angle=0, fang=0, mirror=None, fp="", lcsc="", ref_at=None, val_at=None, hide_val=False, hide_ref=False, in_bom=True, ref_just=None, val_just=None, sz=1.27):
    key = libsym(lib, name)
    ps = pins_of(lib, name)
    pinlist = []
    for p,(px,py) in ps.items():
        dx, dy = rot(px, py, angle, mirror)
        PINS[(ref, p)] = (round(x+dx, 4), round(y+dy, 4))
        pinlist.append(f'(pin "{p}" (uuid "{U()}"))')
    ra = ref_at or (x, y-5.08)
    va = val_at or (x, y+5.08)
    extra = f'\n    (property "LCSC" "{lcsc}" (at {x} {y} 0) {eff(hide=True)})' if lcsc else ""
    out.append(f'''  (symbol (lib_id "{key}") (at {x} {y} {angle}){' (mirror '+mirror+')' if mirror else ''} (unit 1)
    (exclude_from_sim no) (in_bom {'yes' if in_bom else 'no'}) (on_board yes) (dnp no)
    (uuid "{U()}")
    (property "Reference" "{ref}" (at {F(ra[0])} {F(ra[1])} {fang}) {eff(sz, hide=hide_ref, just=ref_just)})
    (property "Value" "{value}" (at {va[0]} {va[1]} {fang}) {eff(sz, hide=hide_val, just=val_just)})
    (property "Footprint" "{fp}" (at {x} {y} 0) {eff(hide=True)})
    (property "Datasheet" "~" (at {x} {y} 0) {eff(hide=True)})
    (property "Description" "" (at {x} {y} 0) {eff(hide=True)}){extra}
    {' '.join(pinlist)}
    (instances (project "carrier-v1" (path "/{ROOT}" (reference "{ref}") (unit 1))))
  )''')

NP = [0]
def pwr(name, x, y, angle=0, hide_val=False):
    NP[0] += 1
    ref = (f"#FLG{NP[0]:02d}" if name == "PWR_FLAG" else f"#PWR{NP[0]:02d}")
    if name == "GND":
        va = (x + 3.3, y + 1.9) if angle == 90 else (x, y + 3.81 if angle == 0 else y - 3.81)
        rj = "left" if angle == 90 else None
    elif name == "+5V":
        va = (x, y - 3.81 if angle == 0 else y + 3.81)
        rj = None
    else:
        va = (x, y); rj = None
    sym("power", name, ref, name, x, y, angle, in_bom=False, hide_val=hide_val or name=="PWR_FLAG", hide_ref=True, val_at=va, val_just=rj, ref_at=(x, y))

def P(ref, pin): return PINS[(ref, str(pin))]

def wire(*pts):
    pts = [tuple(p) for p in pts]
    for a,b in zip(pts, pts[1:]):
        if a == b: continue
        out.append(f'  (wire (pts (xy {a[0]} {a[1]}) (xy {b[0]} {b[1]})) (stroke (width 0) (type default)) (uuid "{U()}"))')

def junc(p):
    out.append(f'  (junction (at {p[0]} {p[1]}) (diameter 0) (color 0 0 0 0) (uuid "{U()}"))')

def nc(p):
    out.append(f'  (no_connect (at {p[0]} {p[1]}) (uuid "{U()}"))')

def label(name, p, angle=0, just="left", sz=1.27):
    out.append(f'  (label "{name}" (at {p[0]} {p[1]} {angle}) {eff(sz, just=just)} (uuid "{U()}"))')

def text(s, x, y, sz=1.27, bold=False, just="left", color=None):
    s = s.replace('"','\\"').replace("\n","\\n")
    out.append(f'  (text "{s}" (exclude_from_sim no) (at {x} {y} 0) {eff(sz, bold=bold, just=just)} (uuid "{U()}"))')

def rect(x1,y1,x2,y2):
    out.append(f'  (rectangle (start {x1} {y1}) (end {x2} {y2}) (stroke (width 0.2) (type dash)) (fill (type none)) (uuid "{U()}"))')

def ends(ref):
    a = P(ref,1); b = P(ref,2)
    return a, b

# ======================= A. 5 V POWER INPUT =======================
TOP = 45.72
BOT = 60.96
sym("Connector_Generic","Conn_01x02","J1","WJ500V-5.08-2P", 30.48, 52.07, mirror="y",
    fp="ATen_Carrier:TerminalBlock_WJ500V-5.08-2P_1x02_P5.08mm_Horizontal", lcsc="C8465",
    ref_at=(31.75, 46.99), val_at=(31.75, 69.85))
j1a = P("J1",1); j1b = P("J1",2)
text("+5V IN", j1a[0]+1.27, j1a[1]-1.0, 1.1)
text("GND", j1b[0]+1.27, j1b[1]-1.0, 1.1)
text("5 V from MEAN WELL DDR-15G-5\n(+Vout to pin 1, -Vout to pin 2).\nIsolated DC-DC, 9-36 V input.", 15.24, 74.93, 1.27)

# rails
XEND = 121.92
wire(j1a, (j1a[0]+3.81, j1a[1]), (j1a[0]+3.81, TOP), (116.84, TOP))
wire(j1b, (j1b[0]+2.54, j1b[1]), (j1b[0]+2.54, BOT), (XEND-5.08, BOT))

def shunt(lib, name, ref, val, x, fp, lcsc, extra_label=None):
    sym(lib, name, ref, val, x, (TOP+BOT)/2, fp=fp, lcsc=lcsc,
        ref_at=(x+2.03, (TOP+BOT)/2-1.4), val_at=(x+2.03, (TOP+BOT)/2+1.4), ref_just="left", val_just="left")
    a, b = ends(ref)
    top_pin = a if a[1] < b[1] else b
    bot_pin = b if a[1] < b[1] else a
    wire((x, TOP), top_pin)
    wire(bot_pin, (x, BOT))
    junc((x, TOP)); junc((x, BOT))

shunt("Device","C_Polarized","C1","100uF 16V", 58.42, "Capacitor_SMD:CP_Elec_6.3x5.4", "C2887276")
shunt("Device","C","C2","100nF 50V", 78.74, "Capacitor_SMD:C_0603_1608Metric", "C14663")
# TVS: cathode to +5V. angle 270 puts K on top.
sym("Device","D_Zener","D3","SMAJ6.0A", 93.98, (TOP+BOT)/2, angle=270, fp="Diode_SMD:D_SMA", lcsc="C364284",
    fang=90, ref_at=(96.01, (TOP+BOT)/2-1.4), val_at=(96.01, (TOP+BOT)/2+1.4), ref_just="left", val_just="left")
a, b = ends("D3")
tp = a if a[1] < b[1] else b; bp = b if a[1] < b[1] else a
wire((93.98, TOP), tp); wire(bp, (93.98, BOT))
junc((93.98, TOP)); junc((93.98, BOT))

pwr("+5V", 116.84, TOP)
pwr("PWR_FLAG", 104.14, TOP)
junc((104.14, TOP)); junc((116.84, TOP))
pwr("GND", 116.84, BOT)
pwr("PWR_FLAG", 104.14, BOT)
junc((104.14, BOT)); junc((116.84, BOT))

rect(13.97, 38.1, 129.54, 83.82)
text("A.  5 V POWER INPUT  (from isolated MEAN WELL DDR-15G-5)", 15.24, 35.56, 1.8, bold=True)

# ======================= B. ESP32 HEADERS =======================
J4X = 60.96
J5X = 105.41
JY = 121.92
sym("Carrier","ESP32_DevKit_30P_Left","J4","1x15 female, 2.54 mm", J4X, JY,
    fp="ATen_Carrier:PinSocket_1x15_P2.54mm_Vertical_Drill1.05mm", lcsc="C7499333",
    ref_at=(J4X+5.08, JY-21.59), val_at=(J4X+5.08, JY+22.86))
sym("Carrier","ESP32_DevKit_30P_Right","J5","1x15 female, 2.54 mm", J5X, JY,
    fp="ATen_Carrier:PinSocket_1x15_P2.54mm_Vertical_Drill1.05mm", lcsc="C7499333",
    ref_at=(J5X+5.08, JY-21.59), val_at=(J5X+5.08, JY+22.86))
text("J4 = LEFT header", J4X+5.08, JY-23.4, 1.4, bold=True)
text("J5 = RIGHT header", J5X+5.08, JY-23.4, 1.4, bold=True)

used_pins = {("J4","8"),("J4","9"),("J4","14"),("J4","15"),("J5","14")}
for j in ("J4","J5"):
    for i in range(1,16):
        if (j,str(i)) not in used_pins:
            nc(P(j,i))

p = P("J4",8); wire(p, (p[0]-8.89, p[1])); label("RELAY_EN", (p[0]-8.89, p[1]), 180, "right")
p = P("J4",9); wire(p, (p[0]-8.89, p[1])); label("COMP_PWM", (p[0]-8.89, p[1]), 180, "right")

for j in ("J4", "J5"):
    p = P(j,14)
    wire(p, (p[0]-5.08, p[1]))
    pwr("GND", p[0]-5.08, p[1], 90)
p = P("J4",15)
wire(p, (p[0]-12.7, p[1]))
label("+5V", (p[0]-12.7, p[1]), 180, "right")

text("ESP32 DevKit V1, 30-pin (DOIT and clones).\nView: component side, USB at bottom, antenna at top.\nPin 1 of each header = antenna end.\nHeader rows are 25.4 mm (1.0 in) apart, centre to centre.\n\nJ4 pin 15 = VIN, fed from +5V.\nJ4 pin 14 and J5 pin 14 = GND.\nJ5 pin 15 = 3V3 output, left open (NC).\n\nJ4 pin 8 (GPIO25) = RELAY_EN -> K1 driver.\nJ4 pin 9 (GPIO26) = COMP_PWM -> 5 kHz speed PWM.\nNeither GPIO25 nor GPIO26 is a strapping pin.\nAll other header pins are unused (NC).",
     16.51, 161.0, 1.4)

rect(13.97, 91.44, 129.54, 190.5)
text("B.  PLUG-IN 30-PIN ESP32 DEVKIT (J4, J5)", 15.24, 88.9, 1.8, bold=True)

# ======================= C. RELAY DRIVER =======================
Q1X = 184.15
Q1Y = 113.03
sym("Device","Q_NPN","Q1","MMBT3904", Q1X, Q1Y, fp="Package_TO_SOT_SMD:SOT-23", lcsc="C20526",
    ref_at=(Q1X+3.2, Q1Y+3.3), val_at=(Q1X+3.2, Q1Y+5.6), ref_just="left", val_just="left")
q1b = P("Q1","B"); q1c = P("Q1","C"); q1e = P("Q1","E")
R1X = q1b[0] - 8.89
sym("Device","R","R1","470R", R1X, q1b[1], angle=90, fang=270, fp="Resistor_SMD:R_0603_1608Metric", lcsc="C23179",
    ref_at=(R1X, q1b[1]-2.8), val_at=(R1X, q1b[1]+2.9))
a, b = ends("R1"); r1l = a if a[0] < b[0] else b; r1r = b if a[0] < b[0] else a
wire(r1r, q1b)
wire((r1l[0]-7.62, r1l[1]), r1l)
label("RELAY_EN", (r1l[0]-7.62, r1l[1]), 180, "right")
PDX = round(q1b[0] - 2.54, 4)
sym("Device","R","R3","10k", PDX, q1b[1]+6.35, fp="Resistor_SMD:R_0603_1608Metric", lcsc="C25804",
    ref_at=(PDX-2.03, q1b[1]+5.08), val_at=(PDX-2.03, q1b[1]+7.62), ref_just="right", val_just="right")
a, b = ends("R3"); tp = a if a[1] < b[1] else b; bp = b if a[1] < b[1] else a
wire(tp, (PDX, q1b[1]))
junc((PDX, q1b[1]))
wire(bp, (PDX, bp[1]+2.54)); pwr("GND", PDX, bp[1]+2.54)
wire(q1e, (q1e[0], q1e[1]+2.54)); pwr("GND", q1e[0], q1e[1]+2.54)

# ======================= E. RELAY + COIL PARTS =======================
K1X = 292.1
K1Y = 116.84
sym("Carrier","G6K-2F-Y","K1","G6K-2F-Y DC5", K1X, K1Y, fp="Relay_SMD:Relay_DPDT_Omron_G6K-2F-Y", lcsc="C326376",
    ref_at=(K1X-8.89, K1Y-26.67), val_at=(K1X-2.54, K1Y-26.67), ref_just="left", val_just="left")
k = {n: P("K1", n) for n in ["1","2","3","4","5","6","7","8"]}

KRAIL5 = 82.55     # +5V rail above relay coil
KCOILN = 140.97    # coil- node line below relay coil
CX = k["1"][0]
wire(k["1"], (CX, KRAIL5))
pwr("+5V", CX, KRAIL5)
wire(k["8"], (CX, KCOILN))
wire((CX, KCOILN), (CX, KCOILN+6.35))
label("COIL_LOW", (CX, KCOILN+6.35), 180, "right")

# driver collector up to NODE, across to coil-
NODEY = 99.06
wire(q1c, (q1c[0], NODEY))
wire((q1c[0], NODEY), (231.14, NODEY))
label("COIL_LOW", (231.14, NODEY), 90, "left")

RAIL5 = 60.96
COILN = 99.06
FBX = 205.74
LEDX = 218.44
wire((186.69, NODEY), (231.14, NODEY))
junc((q1c[0], NODEY)); junc((FBX, NODEY)); junc((LEDX, NODEY))
pwr("+5V", FBX, RAIL5)
wire((FBX, RAIL5), (LEDX, RAIL5))
junc((FBX, RAIL5))

# D1 flyback: cathode (pin 1) to +5V at top -> angle 270
midy = (RAIL5 + COILN)/2
sym("Device","D","D1","1N4148W", FBX, midy, angle=270, fang=90, fp="Diode_SMD:D_SOD-123", lcsc="C81598",
    ref_at=(FBX-2.03, midy-1.4), val_at=(FBX-2.03, midy+1.4), ref_just="right", val_just="right")
a, b = ends("D1"); tp = a if a[1] < b[1] else b; bp = b if a[1] < b[1] else a
wire((FBX, RAIL5), tp); wire(bp, (FBX, COILN))

# R5 + D2 LED, anode of LED up
sym("Device","R","R5","1k", LEDX, RAIL5 + 12.7, fp="Resistor_SMD:R_0603_1608Metric", lcsc="C21190",
    ref_at=(LEDX+2.03, RAIL5+11.43), val_at=(LEDX+2.03, RAIL5+13.97), ref_just="left", val_just="left")
a, b = ends("R5"); tp = a if a[1] < b[1] else b; bp = b if a[1] < b[1] else a
wire((LEDX, RAIL5), tp)
sym("Device","LED","D2","GREEN", LEDX, COILN - 12.7, angle=90, fang=270, fp="LED_SMD:LED_0805_2012Metric", lcsc="C2297",
    ref_at=(LEDX+2.03, COILN-13.3), val_at=(LEDX-1.6, COILN-14.2), val_just="right", ref_just="left")
a, b = ends("D2")
a2, b2 = ends("D2")
led_top = a2 if a2[1] < b2[1] else b2
led_bot = b2 if a2[1] < b2[1] else a2
wire(bp, led_top)
wire(led_bot, (LEDX, COILN))

# ======================= D. PWM STAGE =======================
Q2X = 184.15
Q2Y = 165.1
sym("Device","Q_NPN","Q2","MMBT3904", Q2X, Q2Y, fp="Package_TO_SOT_SMD:SOT-23", lcsc="C20526",
    ref_at=(Q2X+3.2, Q2Y+3.3), val_at=(Q2X+3.2, Q2Y+5.6), ref_just="left", val_just="left")
q2b = P("Q2","B"); q2c = P("Q2","C"); q2e = P("Q2","E")
R2X = q2b[0] - 8.89
sym("Device","R","R2","1k", R2X, q2b[1], angle=90, fang=270, fp="Resistor_SMD:R_0603_1608Metric", lcsc="C21190",
    ref_at=(R2X, q2b[1]-2.8), val_at=(R2X, q2b[1]+2.9))
a, b = ends("R2"); r2l = a if a[0] < b[0] else b; r2r = b if a[0] < b[0] else a
wire(r2r, q2b)
wire((r2l[0]-7.62, r2l[1]), r2l)
label("COMP_PWM", (r2l[0]-7.62, r2l[1]), 180, "right")
PD2X = round(q2b[0] - 2.54, 4)
sym("Device","R","R4","10k", PD2X, q2b[1]+6.35, fp="Resistor_SMD:R_0603_1608Metric", lcsc="C25804",
    ref_at=(PD2X-2.03, q2b[1]+5.08), val_at=(PD2X-2.03, q2b[1]+7.62), ref_just="right", val_just="right")
a, b = ends("R4"); tp = a if a[1] < b[1] else b; bp = b if a[1] < b[1] else a
wire(tp, (PD2X, q2b[1])); junc((PD2X, q2b[1]))
wire(bp, (PD2X, bp[1]+2.54)); pwr("GND", PD2X, bp[1]+2.54)
wire(q2e, (q2e[0], q2e[1]+2.54)); pwr("GND", q2e[0], q2e[1]+2.54)
wire(q2c, (q2c[0], q2c[1]-5.08))
label("PWM_SINK", (q2c[0], q2c[1]-5.08), 90, "left")

rect(137.16, 50.8, 232.41, 139.7)
text("C.  RELAY DRIVER + STATUS LED", 138.43, 48.26, 1.8, bold=True)
rect(137.16, 148.59, 232.41, 190.5)
text("D.  5 kHz PWM SPEED STAGE (GPIO26)", 138.43, 146.05, 1.8, bold=True)

# ======================= relay contacts + terminals =======================
# COM1 (pin 3) top -> right -> SECOP_T
c3 = k["3"]
wire(c3, (c3[0], c3[1]-5.08), (347.98, c3[1]-5.08))
label("SECOP_T", (347.98, c3[1]-5.08), 0, "left")
# NC1 pin 2 -> left -> THERM_T
c2 = k["2"]
wire(c2, (243.84, c2[1]))
label("THERM_T", (243.84, c2[1]), 180, "right")
# NO1 pin 4 -> right -> PWM_SINK
c4 = k["4"]
wire(c4, (330.2, c4[1]))
label("PWM_SINK", (330.2, c4[1]), 0, "left")
# NC2 pin 7 -> left -> THERM_C
c7 = k["7"]
wire(c7, (243.84, c7[1]))
label("THERM_C", (243.84, 124.46), 180, "right")
# NO2 pin 5 -> right -> GND
c5 = k["5"]
wire(c5, (c5[0]+7.62, c5[1]), (c5[0]+7.62, c5[1]+2.54))
pwr("GND", c5[0]+7.62, c5[1]+2.54)
# COM2 pin 6 bottom -> down -> right -> SECOP_C
c6 = k["6"]
wire(c6, (c6[0], c6[1]+5.08), (347.98, c6[1]+5.08))
label("SECOP_C", (347.98, c6[1]+5.08), 0, "left")

# terminals
JX = 386.08
sym("Connector_Generic","Conn_01x02","J2","WJ500V-5.08-2P", JX, 93.98,
    fp="ATen_Carrier:TerminalBlock_WJ500V-5.08-2P_1x02_P5.08mm_Horizontal", lcsc="C8465",
    ref_at=(JX-1.27, 87.63), val_at=(JX-1.27, 101.6))
sym("Connector_Generic","Conn_01x02","J3","WJ500V-5.08-2P", JX, 139.7,
    fp="ATen_Carrier:TerminalBlock_WJ500V-5.08-2P_1x02_P5.08mm_Horizontal", lcsc="C8465",
    ref_at=(JX-1.27, 133.35), val_at=(JX-1.27, 147.32))
for j, n1, n2 in (("J2","SECOP_T","SECOP_C"), ("J3","THERM_T","THERM_C")):
    for pn, nm in (("1", n1), ("2", n2)):
        p = P(j, pn)
        wire(p, (p[0]-8.89, p[1]))
        label(nm, (p[0]-8.89, p[1]), 180, "right")
text("To Secop 101N0212\nthermostat terminals\nT (pin 1) and C (pin 2)", JX-11.43, 106.68, 1.27)
text("To factory thermostat\nT (pin 1) and C (pin 2)", JX-11.43, 152.4, 1.27)

rect(233.68, 76.2, 406.4, 171.45)
text("E.  DPDT FAIL-SAFE CHANGEOVER RELAY K1 + FIELD TERMINALS J2, J3", 234.95, 73.66, 1.8, bold=True)

# notes
text("HOW THE FAIL-SAFE WORKS (K1 drawn de-energised)", 15.24, 199.4, 1.6, bold=True)
text("K1 OFF  (5 V absent, ESP32 unpowered, crashed, held in reset or still booting, or GPIO25 low):\n     COM1-NC1 closed:  SECOP_T (J2.1) -> THERM_T (J3.1)\n     COM2-NC2 closed:  SECOP_C (J2.2) -> THERM_C (J3.2)\n     The factory thermostat controls the compressor exactly as before. Controller side is disconnected.",
     15.24, 205.74, 1.4)
text("K1 ON  (GPIO25 high, Q1 on, D2 green lit = ESP32 in control):\n     COM1-NO1 closed:  SECOP_T (J2.1) -> Q2 collector (PWM_SINK)\n     COM2-NO2 closed:  SECOP_C (J2.2) -> carrier GND\n     GPIO26 drives Q2 with 5 kHz PWM to set compressor speed.\n     D2 is dark whenever the factory thermostat is in control.",
     160.02, 205.74, 1.4)
text("R3 and R4 (10k) hold Q1 and Q2 off while the ESP32 is in reset or its GPIOs float, so K1 stays released (fail-safe) and Q2 stays off.\nCarrier GND connects to SECOP_C (boat 12 V−) whenever K1 is energized; galvanic isolation from the MEAN WELL DDR-15G-5 holds while K1 is released. Disconnect J1 AND J2 before plugging a laptop into USB-C (or use a USB isolator).
Setup: trim the DDR-15G-5 output to 5.1-5.2 V (measure at J1) so K1 still pulls in when the relay coil is hot in a warm compartment.\nK1 pinout (Omron G6K-2F-Y, top view): 1 = coil +, 8 = coil -, 3 = COM1, 2 = NC1, 4 = NO1, 6 = COM2, 7 = NC2, 5 = NO2. Coil 5 V, 237 ohm, 21.1 mA.",
     15.24, 226.06, 1.4)

# K1 contact pin numbers + names, placed clear of the body edges
for _pn, _nm, _dx, _dy in (("2","NC1",-7.62,1.8),("7","NC2",-7.62,1.8),("4","NO1",7.62,1.8),("5","NO2",7.62,1.8)):
    _p = P("K1", _pn)
    text(_pn, _p[0]+_dx*0.35, _p[1]-1.3, 1.0)

# C1 fields: shift right so the value clears the capacitor plates
out = [o.replace('(property "Reference" "C1" (at 60.45 51.94 0)', '(property "Reference" "C1" (at 61.8 51.94 0)').replace('(property "Value" "100uF 16V" (at 60.45 54.74 0)', '(property "Value" "100uF 16V" (at 61.8 54.74 0)') for o in out]

# K1 coil pin numbers
_p1 = P("K1", "1"); _p8 = P("K1", "8")
text("1", _p1[0]+1.6, _p1[1]+3.0, 1.0)
text("8", _p8[0]+1.6, _p8[1]-3.0, 1.0)
_p3 = P("K1", "3"); _p6 = P("K1", "6")
text("3", _p3[0]-1.8, _p3[1]-2.0, 1.0)
text("6", _p6[0]+1.8, _p6[1]+2.6, 1.0)

body = "\n".join(out)
libblock = "\n".join(used.values())
sch = f'''(kicad_sch
  (version 20250114)
  (generator "eeschema")
  (generator_version "9.0")
  (uuid "{ROOT}")
  (paper "A3")
  (title_block
    (title "S/V A Ten - ESP32 DevKit Carrier Board, carrier-v1")
    (date "2026-12-24")
    (rev "1")
    (company "S/V A Ten - Fountaine Pajot Lucia 40")
    (comment 1 "Plug-in 30-pin ESP32 DevKit, 1x DPDT fail-safe relay + NPN 5 kHz PWM")
  )
  (lib_symbols
{libblock}
  )
{body}
  (sheet_instances (path "/" (page "1")))
  (embedded_fonts no)
)
'''
open(OUT,"w").write(sch)
json.dump({f"{a}.{b}": v for (a,b),v in PINS.items()}, open("/workspace/esp32-compressor-pcb/carrier-v1/pins.json","w"), indent=0)
print("written", len(out))

exec(open("/workspace/esp32-compressor-pcb/carrier-v1/post.py").read())

