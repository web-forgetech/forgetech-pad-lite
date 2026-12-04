"""Generates docs/wiring.svg (button + battery pinout). Run: python docs/src/wiring.py"""
import os
OUT = os.path.join(os.path.dirname(__file__), "..", "wiring.svg")
W, H = 680, 610
L_ALL = [(76,"GND"),(100,"3V3"),(124,"3V3"),(148,"GPIO2"),(172,"GPIO3"),(196,"GND"),(220,"RST"),(244,"GND"),
         (268,"GPIO0"),(292,"GPIO1"),(316,"GPIO10"),(340,"GND"),(364,"5V0"),(388,"5V0"),(412,"GND")]
R_ALL = [(76,"GND"),(100,"GPIO21"),(124,"GPIO20"),(148,"GND"),(172,"GPIO9"),(196,"GPIO8 LED"),(220,"GND"),(244,"GPIO7"),
         (268,"GPIO6"),(292,"GPIO5"),(316,"GPIO4"),(340,"GND"),(364,"GPIO18"),(388,"GPIO19"),(412,"GND")]
L_USED = {172:"#1D9E75", 268:"#1D9E75", 292:"#1D9E75", 316:"#7F77DD", 412:"#5F5E5A", 100:"#BA7517"}
R_USED = {172:"#1D9E75", 244:"#D85A30", 268:"#7F77DD", 292:"#7F77DD", 316:"#BA7517", 364:"#7F77DD", 412:"#5F5E5A"}

s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" role="img">',
     '<title>ForgeTech Pad Lite button and battery pinout (ESP32-C3)</title>',
     '<style>text{font-family:-apple-system,"Segoe UI",Helvetica,Arial,sans-serif}'
     '.ts{font-size:12px;fill:#5F5E5A}.th{font-size:14px;font-weight:600;fill:#2C2C2A}'
     '.teal rect{fill:#E1F5EE;stroke:#0F6E56}.teal .th{fill:#085041}.teal .ts{fill:#0F6E56}'
     '.purple rect{fill:#EEEDFE;stroke:#534AB7}.purple .th{fill:#3C3489}.purple .ts{fill:#534AB7}'
     '.coral rect{fill:#FAECE7;stroke:#993C1D}.coral .th{fill:#712B13}.coral .ts{fill:#993C1D}'
     '.amber rect{fill:#FAEEDA;stroke:#854F0B}.amber .th{fill:#633806}.amber .ts{fill:#854F0B}</style>',
     f'<rect width="{W}" height="{H}" fill="#FFFFFF"/>',
     '<text class="th" x="340" y="22" text-anchor="middle">ForgeTech Pad Lite: button and battery pinout</text>',
     '<g transform="translate(0,20)">',
     '<rect x="250" y="30" width="180" height="402" rx="10" fill="#F1EFE8" stroke="#444441" stroke-width="1"/>',
     '<text class="th" x="340" y="52" text-anchor="middle">ESP32-C3 board</text>']
for y, lab in L_ALL:
    if y in L_USED:
        s.append(f'<circle cx="258" cy="{y}" r="4" fill="{L_USED[y]}"/><text class="th" x="268" y="{y+4}">{lab}</text>')
    else:
        s.append(f'<circle cx="258" cy="{y}" r="3" fill="#888780"/><text class="ts" x="268" y="{y+4}">{lab}</text>')
for y, lab in R_ALL:
    if y in R_USED:
        s.append(f'<circle cx="422" cy="{y}" r="4" fill="{R_USED[y]}"/><text class="th" x="412" y="{y+4}" text-anchor="end">{lab}</text>')
    else:
        s.append(f'<circle cx="422" cy="{y}" r="3" fill="#888780"/><text class="ts" x="412" y="{y+4}" text-anchor="end">{lab}</text>')

def wire(d, color, dash=False):
    extra = ' stroke-dasharray="5 3"' if dash else ""
    w = "1.5" if dash else "2"
    s.append(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{w}" stroke-linejoin="round"{extra}/>')

def box(cls, x, cy, t, sub=None, h=48):
    y = cy - h / 2
    s.append(f'<g class="{cls}" stroke-width="0.8"><rect x="{x}" y="{y}" width="90" height="{h}" rx="8"/>')
    if sub:
        s.append(f'<text class="th" x="{x+45}" y="{cy-4}" text-anchor="middle">{t}</text><text class="ts" x="{x+45}" y="{cy+14}" text-anchor="middle">{sub}</text></g>')
    else:
        s.append(f'<text class="th" x="{x+45}" y="{cy+5}" text-anchor="middle">{t}</text></g>')

TEAL, PURP, CORAL, AMBER, GND = "#1D9E75", "#7F77DD", "#D85A30", "#BA7517", "#5F5E5A"
# left side
wire("M254 172 H190 V150 H130", TEAL); wire("M254 268 H190 V220 H130", TEAL); wire("M254 292 H130", TEAL)
wire("M254 316 H190 V360 H130", PURP); wire("M254 100 H130", AMBER)
wire("M40 150 H24 M40 220 H24 M40 292 H24 M40 360 H24 M24 150 V452 H240 V412 H254", GND, True)
box("amber", 40, 100, "Battery +", h=36)
box("teal", 40, 150, "Left", "Stick left"); box("teal", 40, 220, "Up", "Stick up")
box("teal", 40, 292, "Down", "Stick down"); box("purple", 40, 360, "X", "Xbox X")
# right side
wire("M426 244 H470 V180 H550", CORAL); wire("M426 268 H490 V250 H550", PURP); wire("M426 292 H520 V320 H550", PURP)
wire("M426 316 H500 V390 H550", AMBER); wire("M426 364 H480 V460 H550", PURP); wire("M426 172 H460 V110 H550", TEAL)
wire("M640 180 H656 M640 250 H656 M640 320 H656 M640 390 H656 M640 460 H656 M640 110 H656 M656 110 V520 H440 V412 H426", GND, True)
box("coral", 550, 180, "Turbo", "Auto-fire A"); box("purple", 550, 250, "B", "Xbox B"); box("purple", 550, 320, "A", "Xbox A")
box("amber", 550, 390, "Battery", "68k/68k sense"); box("purple", 550, 460, "Y", "Xbox Y"); box("teal", 550, 110, "Right", "Stick right")
# legend
for x, col, lab, dash in [(20, TEAL, "Left stick", False), (140, PURP, "Xbox A B X Y", False), (280, CORAL, "Turbo toggle", False),
                          (410, AMBER, "Battery", False), (520, GND, "GND (common)", True)]:
    d = ' stroke-dasharray="5 3"' if dash else ""
    s.append(f'<line x1="{x}" y1="560" x2="{x+24}" y2="560" stroke="{col}" stroke-width="2"{d}/><text class="ts" x="{x+30}" y="564">{lab}</text>')
s.append('</g></svg>')
open(OUT, "w").write("".join(s))
print("wiring ok")
