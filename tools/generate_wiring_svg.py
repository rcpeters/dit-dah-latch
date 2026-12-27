#!/usr/bin/env python3
"""Generate docs/wiring_diagram.svg for DitDah Latch (matches HARDWARE.md v1.1)."""

from pathlib import Path
from xml.sax.saxutils import escape

ROOT = Path(__file__).resolve().parent.parent
OUT_PATH = ROOT / "docs" / "wiring_diagram.svg"


class SvgBuilder:
    def __init__(self, width: int, height: int) -> None:
        self.width = width
        self.height = height
        self.elems: list[str] = []

    def add(self, snippet: str) -> None:
        self.elems.append(snippet)

    def rect(
        self,
        x: float,
        y: float,
        w: float,
        h: float,
        fill: str = "#ffffff",
        stroke: str = "#334155",
        sw: float = 1.5,
        rx: float = 8,
        dash: str | None = None,
        extra: str = "",
    ) -> None:
        d = f' stroke-dasharray="{dash}"' if dash else ""
        self.add(
            f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" '
            f'fill="{fill}" stroke="{stroke}" stroke-width="{sw}"{d} {extra}/>'
        )

    def line(
        self,
        x1: float,
        y1: float,
        x2: float,
        y2: float,
        stroke: str = "#0f172a",
        sw: float = 2.0,
        dash: str | None = None,
        cap: str = "round",
    ) -> None:
        d = f' stroke-dasharray="{dash}"' if dash else ""
        self.add(
            f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" '
            f'stroke="{stroke}" stroke-width="{sw}" stroke-linecap="{cap}"{d}/>'
        )

    def wire(
        self,
        pts: list[tuple[float, float]],
        color: str = "#0f172a",
        sw: float = 2.4,
        dash: str | None = None,
        halo: str | None = None,
    ) -> None:
        pstr = " ".join(f"{x},{y}" for x, y in pts)
        if halo:
            self.add(
                f'<polyline points="{pstr}" fill="none" stroke="{halo}" '
                f'stroke-width="{sw + 4}" stroke-linejoin="round" stroke-linecap="round"/>'
            )
        d = f' stroke-dasharray="{dash}"' if dash else ""
        self.add(
            f'<polyline points="{pstr}" fill="none" stroke="{color}" '
            f'stroke-width="{sw}" stroke-linejoin="round" stroke-linecap="round"{d}/>'
        )

    def dot(self, x: float, y: float, color: str = "#0f172a", r: float = 4.2) -> None:
        self.add(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{color}"/>')

    def text(
        self,
        x: float,
        y: float,
        s: str,
        size: float = 12,
        fill: str = "#0f172a",
        weight: str = "normal",
        anchor: str = "start",
        family: str = "Segoe UI, Inter, Arial, sans-serif",
    ) -> None:
        self.add(
            f'<text x="{x}" y="{y}" font-family="{family}" font-size="{size}" '
            f'font-weight="{weight}" fill="{fill}" text-anchor="{anchor}">{escape(s)}</text>'
        )

    def badge(
        self,
        x: float,
        y: float,
        w: float,
        h: float,
        label: str,
        fill: str,
        fg: str = "#ffffff",
        size: float = 10.5,
    ) -> None:
        self.rect(x, y, w, h, fill=fill, stroke="none", rx=h / 2)
        self.text(x + w / 2, y + h / 2 + size * 0.36, label, size=size, fill=fg, weight="bold", anchor="middle")

    def card(
        self,
        x: float,
        y: float,
        w: float,
        h: float,
        title: str,
        subtitle: str,
        accent: str,
        fill: str = "#ffffff",
    ) -> None:
        # Subtle card shadow + header bar
        self.rect(x + 2, y + 3, w, h, fill="#e2e8f0", stroke="none", rx=10)
        self.rect(x, y, w, h, fill=fill, stroke=accent, sw=2.0, rx=10)
        self.add(
            f'<path d="M {x} {y+10} Q {x} {y} {x+10} {y} L {x+w-10} {y} '
            f'Q {x+w} {y} {x+w} {y+10} L {x+w} {y+34} L {x} {y+34} Z" fill="{accent}"/>'
        )
        self.text(x + w / 2, y + 22, title, size=12.5, fill="#ffffff", weight="bold", anchor="middle")
        if subtitle:
            self.text(x + w / 2, y + 48, subtitle, size=10, fill="#475569", anchor="middle")

    def pin_label(
        self,
        x: float,
        y: float,
        label: str,
        align: str = "left",
        color: str = "#0f172a",
    ) -> None:
        if align == "left":
            self.text(x + 8, y + 4, label, size=10.5, fill=color, weight="bold", anchor="start")
            self.dot(x, y, color, r=3.2)
        elif align == "right":
            self.text(x - 8, y + 4, label, size=10.5, fill=color, weight="bold", anchor="end")
            self.dot(x, y, color, r=3.2)
        elif align == "top":
            self.text(x, y + 14, label, size=10, fill=color, weight="bold", anchor="middle")
            self.dot(x, y, color, r=3.2)
        else:  # bottom
            self.text(x, y - 8, label, size=10, fill=color, weight="bold", anchor="middle")
            self.dot(x, y, color, r=3.2)

    def fuse_h(self, cx: float, cy: float, label: str, sub: str = "1A-2A") -> None:
        w, h = 48, 18
        self.rect(cx - w / 2, cy - h / 2, w, h, fill="#fef9c3", stroke="#ca8a04", sw=2.0, rx=4)
        self.add(
            f'<path d="M {cx-20} {cy} Q {cx-10} {cy-7} {cx} {cy} T {cx+20} {cy}" '
            f'fill="none" stroke="#854d0e" stroke-width="1.8"/>'
        )
        self.text(cx, cy - 15, label, size=10.5, fill="#854d0e", weight="bold", anchor="middle")
        self.text(cx, cy + 22, sub, size=9.5, fill="#713f12", anchor="middle")

    def diode_h(
        self,
        cx: float,
        cy: float,
        label: str,
        sub: str = "",
        stripe_right: bool = True,
        color: str = "#1e293b",
    ) -> None:
        # Clear wire behind symbol
        self.rect(cx - 16, cy - 12, 32, 24, fill="#f8fafc", stroke="none", rx=0)
        if stripe_right:
            self.add(
                f'<polygon points="{cx-13},{cy-10} {cx-13},{cy+10} {cx+8},{cy}" '
                f'fill="{color}" stroke="{color}" stroke-width="1.5"/>'
            )
            # Cathode bar (silver stripe highlighted)
            self.line(cx + 10, cy - 11, cx + 10, cy + 11, stroke=color, sw=3.8, cap="butt")
            self.line(cx + 10, cy - 8, cx + 10, cy + 8, stroke="#cbd5e1", sw=1.4, cap="butt")
        else:
            self.add(
                f'<polygon points="{cx+13},{cy-10} {cx+13},{cy+10} {cx-8},{cy}" '
                f'fill="{color}" stroke="{color}" stroke-width="1.5"/>'
            )
            self.line(cx - 10, cy - 11, cx - 10, cy + 11, stroke=color, sw=3.8, cap="butt")
            self.line(cx - 10, cy - 8, cx - 10, cy + 8, stroke="#cbd5e1", sw=1.4, cap="butt")
        self.text(cx, cy - 16, label, size=10.5, fill="#0f172a", weight="bold", anchor="middle")
        if sub:
            self.text(cx, cy + 23, sub, size=9, fill="#475569", anchor="middle")

    def diode_v(
        self,
        cx: float,
        cy: float,
        label: str,
        sub: str = "",
        stripe_top: bool = True,
        color: str = "#1e293b",
    ) -> None:
        self.rect(cx - 12, cy - 15, 24, 30, fill="#f8fafc", stroke="none", rx=0)
        if stripe_top:
            self.add(
                f'<polygon points="{cx-10},{cy+11} {cx+10},{cy+11} {cx},{cy-8}" '
                f'fill="{color}" stroke="{color}" stroke-width="1.5"/>'
            )
            self.line(cx - 11, cy - 10, cx + 11, cy - 10, stroke=color, sw=3.8, cap="butt")
            self.line(cx - 8, cy - 10, cx + 8, cy - 10, stroke="#cbd5e1", sw=1.4, cap="butt")
        else:
            self.add(
                f'<polygon points="{cx-10},{cy-11} {cx+10},{cy-11} {cx},{cy+8}" '
                f'fill="{color}" stroke="{color}" stroke-width="1.5"/>'
            )
            self.line(cx - 11, cy + 10, cx + 11, cy + 10, stroke=color, sw=3.8, cap="butt")
            self.line(cx - 8, cy + 10, cx + 8, cy + 10, stroke="#cbd5e1", sw=1.4, cap="butt")
        if label:
            self.text(cx - 16, cy - 2, label, size=10, fill="#0f172a", weight="bold", anchor="end")
        if sub:
            self.text(cx - 16, cy + 11, sub, size=8.5, fill="#dc2626", weight="bold", anchor="end")

    def resistor_h(self, cx: float, cy: float, label: str, sub: str = "") -> None:
        self.rect(cx - 24, cy - 9, 48, 18, fill="#fde68a", stroke="#b45309", sw=1.8, rx=3)
        self.text(cx, cy + 4, label, size=9.5, fill="#78350f", weight="bold", anchor="middle")
        if sub:
            self.text(cx, cy - 14, sub, size=9.5, fill="#78350f", anchor="middle")

    def cap_v(
        self,
        x: float,
        y_top: float,
        y_bot: float,
        label: str,
        sub: str = "",
        color: str = "#0284c7",
        bg: str = "#f8fafc",
        label_side: str = "left",
    ) -> None:
        cy = (y_top + y_bot) / 2
        self.line(x, y_top, x, cy - 6, stroke="#dc2626", sw=2.2)
        self.line(x, cy + 6, x, y_bot, stroke="#0f172a", sw=2.2)
        self.rect(x - 16, cy - 6, 32, 12, fill=bg, stroke="none", rx=0)
        # + flat plate
        self.line(x - 14, cy - 5, x + 14, cy - 5, stroke=color, sw=3.0)
        # - curved plate
        self.add(
            f'<path d="M {x-14} {cy+8} Q {x} {cy+1} {x+14} {cy+8}" '
            f'fill="none" stroke="{color}" stroke-width="3.0"/>'
        )
        self.text(x + 17, cy - 8, "+", size=11, fill="#dc2626", weight="bold", anchor="start")
        if label_side == "left":
            self.text(x - 18, cy - 2, label, size=9.5, fill="#0f172a", weight="bold", anchor="end")
            if sub:
                self.text(x - 18, cy + 11, sub, size=8.5, fill="#475569", anchor="end")
        else:
            self.text(x + 19, cy + 6, label, size=9.5, fill="#0f172a", weight="bold", anchor="start")
            if sub:
                self.text(x + 19, cy + 18, sub, size=8.5, fill="#475569", anchor="start")

    def render(self) -> str:
        return (
            f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.width} {self.height}" '
            f'width="{self.width}" height="{self.height}" role="img" '
            f'aria-label="DitDah Latch dual USB-C PD wiring diagram">\n'
            f'<rect width="{self.width}" height="{self.height}" fill="#ffffff"/>\n'
            + "\n".join(self.elems)
            + "\n</svg>\n"
        )


def build_diagram() -> str:
    svg = SvgBuilder(1560, 940)

    # Colors
    C_12P = "#dc2626"      # Red: 12V+
    C_12M = "#0f172a"      # Near-black: 12V-
    C_5V = "#d97706"       # Amber: 5V / ~4.7V
    C_SW = "#16a34a"       # Green: Button switch -> D0
    C_LED = "#e11d48"      # Rose-red: D3 -> Button Red LED+
    C_BUZ = "#ea580c"      # Orange: D2 -> 100 Ohm -> Buzzer+
    C_MOS = "#7c3aed"      # Violet: D1 -> LR7843 PWM/IN
    C_LGND = "#334155"     # Slate: Logic GND

    # ── Header ────────────────────────────────────────────────────────────────
    svg.rect(0, 0, 1560, 74, fill="#0f172a", stroke="none", rx=0)
    svg.text(28, 34, "DitDah Latch — Complete Wiring Diagram", size=22, fill="#ffffff", weight="bold")
    svg.text(
        28,
        56,
        "Seeed Studio XIAO ESP32-C6  •  Dual USB-C PD 12V (ORed)  •  LR7843 Opto-MOSFET  •  DFRobot 12V Lock (FIT0624)  •  HARDWARE.md v1.1",
        size=12,
        fill="#cbd5e1",
    )
    svg.badge(1325, 22, 208, 30, "REV 1.1  •  DUAL USB-C PD", fill="#2563eb", size=11)

    # ── Color Legend ──────────────────────────────────────────────────────────
    svg.rect(24, 84, 1512, 32, fill="#f1f5f9", stroke="#cbd5e1", sw=1, rx=6)
    legend = [
        (42, C_12P, "12V+ / ~11.65V Bus (22 AWG)"),
        (268, C_12M, "12V- Return (22 AWG)"),
        (444, C_5V, "5V / ~4.7V Logic Power"),
        (630, C_SW, "Button SW → D0 (GPIO0)"),
        (824, C_LED, "D3 (GPIO21) → Red LED+"),
        (1018, C_BUZ, "D2 (GPIO2) → Buzzer+"),
        (1204, C_MOS, "D1 (GPIO1) → MOSFET"),
        (1384, C_LGND, "Logic GND"),
    ]
    for lx, col, txt in legend:
        svg.line(lx, 100, lx + 24, 100, stroke=col, sw=3.5)
        svg.text(lx + 30, 104, txt, size=10.5, fill="#1e293b", weight="bold")

    # ── Zone Backgrounds ──────────────────────────────────────────────────────
    svg.rect(24, 128, 316, 732, fill="#fffbf5", stroke="#d97706", sw=2.0, rx=12, dash="8,5")
    svg.badge(44, 138, 178, 24, "OUTSIDE THE DOOR", fill="#d97706", size=10.5)

    svg.rect(424, 128, 1112, 732, fill="#f8fafc", stroke="#2563eb", sw=2.0, rx=12)
    svg.badge(444, 138, 250, 24, "INSIDE THE DOOR (PROTECTED SIDE)", fill="#2563eb", size=10.5)

    # Door Pass-Through Divider
    svg.line(382, 128, 382, 860, stroke="#475569", sw=3.0, dash="10,7")
    svg.rect(348, 326, 68, 86, fill="#475569", stroke="none", rx=6)
    svg.text(382, 349, "DOOR", size=10, fill="#ffffff", weight="bold", anchor="middle")
    svg.text(382, 364, "PASS-", size=10, fill="#ffffff", weight="bold", anchor="middle")
    svg.text(382, 379, "THROUGH", size=9.5, fill="#ffffff", weight="bold", anchor="middle")
    svg.text(382, 396, "(6 WIRES)", size=9, fill="#fde68a", weight="bold", anchor="middle")

    # Breadboard sub-zone (inside)
    svg.rect(448, 448, 1068, 390, fill="#eef2ff", stroke="#6366f1", sw=1.8, rx=10, dash="7,4")
    svg.badge(468, 457, 256, 22, "5V & 3.3V BREADBOARD CONTROL", fill="#4f46e5", size=9.8)

    # ── OUTSIDE CARDS ─────────────────────────────────────────────────────────
    # Outside CH224K #1
    svg.card(48, 178, 252, 102, "Outside USB-C PD + CH224K #1", "Fixed 12V PDO • Backup / Alternate", "#b45309")
    svg.text(174, 246, "Plug 12V PD power bank if needed", size=9.5, fill="#64748b", anchor="middle")
    svg.pin_label(300, 206, "12V +", "right", C_12P)
    svg.pin_label(300, 256, "12V -", "right", C_12M)

    # Gebildet 12mm Button
    svg.card(48, 434, 252, 190, "Gebildet 12mm Button", "Momentary • Red LED (3V–9V)", "#be123c")
    svg.text(174, 496, "Independent SW & built-in resistor LED", size=9.2, fill="#64748b", anchor="middle")
    svg.pin_label(300, 520, "Green #1 (SW)", "right", C_SW)
    svg.pin_label(300, 554, "Red (LED +)", "right", C_LED)
    svg.pin_label(300, 586, "Green #2 (SW)", "right", C_LGND)
    svg.pin_label(300, 610, "Black (LED -)", "right", C_LGND)

    # 3.3V Passive Piezo Buzzer
    svg.card(48, 672, 252, 104, "3.3V Passive Piezo Buzzer", "PWM-driven (700 / 350 / 880 Hz)", "#c2410c")
    svg.pin_label(300, 712, "Buzzer +", "right", C_BUZ)
    svg.pin_label(300, 750, "Buzzer -", "right", C_LGND)

    # ── INSIDE 12V POWER CARDS ────────────────────────────────────────────────
    # Inside CH224K #2
    svg.card(452, 280, 206, 102, "Inside CH224K #2", "Fixed 12V PDO • Primary", "#b45309")
    svg.text(555, 348, "12V >= 1.5A PD charger", size=9.5, fill="#64748b", anchor="middle")
    svg.pin_label(658, 314, "12V +", "right", C_12P)
    svg.pin_label(658, 358, "12V -", "right", C_12M)

    # LR7843 / AOD4184 Opto-MOSFET Module
    svg.card(1058, 240, 206, 148, "LR7843 Opto-MOSFET", "Low-Side Switch (3.3V Opto)", "#6d28d9")
    svg.text(1161, 304, "Skip FR120N variant", size=9.2, fill="#64748b", anchor="middle")
    svg.pin_label(1110, 240, "", "top", C_12P)
    svg.text(1110, 286, "VIN / +", size=9.5, fill=C_12P, weight="bold", anchor="middle")
    svg.pin_label(1264, 278, "Lock +", "right", C_12P)
    svg.pin_label(1264, 342, "OUT/LOAD", "right", "#3b82f6")
    svg.pin_label(1208, 388, "GND/-", "bottom", C_12M)
    svg.pin_label(1108, 388, "PWM/IN", "bottom", C_MOS)
    svg.pin_label(1158, 388, "Ctrl GND", "bottom", C_LGND)

    # DFRobot 12V Lock (FIT0624)
    svg.card(1348, 246, 168, 128, "DFRobot 12V Lock", "FIT0624 • 0.4A Solenoid", "#0f766e")
    svg.text(1432, 316, "Power ON = Unlock", size=9.5, fill="#475569", anchor="middle")
    svg.text(1432, 331, "Spring OFF = Lock", size=9.5, fill="#475569", anchor="middle")
    svg.pin_label(1348, 278, "Lock +", "left", C_12P)
    svg.pin_label(1348, 342, "Lock -", "left", "#3b82f6")

    # ── INSIDE BREADBOARD CARDS ───────────────────────────────────────────────
    # Seeed Studio XIAO ESP32-C6
    svg.card(548, 492, 224, 252, "Seeed XIAO ESP32-C6", "3.3V Logic • Safe Edge GPIOs", "#1d4ed8")
    svg.pin_label(548, 520, "D0 (GPIO0)", "left", C_SW)
    svg.pin_label(548, 554, "D3 (GPIO21)", "left", C_LED)
    svg.pin_label(548, 712, "D2 (GPIO2)", "left", C_BUZ)
    svg.pin_label(772, 536, "5V", "right", C_5V)
    svg.pin_label(772, 672, "D1 (GPIO1)", "right", C_MOS)
    svg.pin_label(660, 744, "GND", "bottom", C_LGND)
    svg.text(660, 616, "USB-C flashing safe", size=9.5, fill="#475569", anchor="middle")
    svg.text(660, 630, "with 1N5819 blocking diode", size=9.2, fill="#64748b", anchor="middle")

    # Fixed-5V Buck Converter
    svg.card(920, 492, 210, 118, "Fixed-5V Buck", "Mini560 / MP1584EN (>=1A)", "#b45309")
    svg.text(1025, 566, "IN: 6–24V  →  OUT: 5.0V fixed", size=9.2, fill="#64748b", anchor="middle")
    svg.pin_label(970, 492, "IN +", "top", C_12P)
    svg.pin_label(1070, 492, "IN -", "top", C_12M)
    svg.pin_label(920, 536, "OUT +", "left", C_5V)
    svg.pin_label(1025, 610, "OUT -", "bottom", C_LGND)

    # ── 12V POWER WIRING & SYMBOLS ────────────────────────────────────────────
    # Outside 12V+ -> Fuse #1 -> 1N5822 #1 -> Combined 12V+ Bus (x=970)
    svg.wire([(300, 206), (970, 206)], C_12P, 2.8)
    svg.fuse_h(530, 206, "Fuse #1", "1A–2A")
    svg.diode_h(742, 206, "1N5822 #1 (3A)", "Stripe → bus", stripe_right=True, color="#0f172a")
    svg.text(382, 196, "12V+ (22 AWG)", size=9, fill=C_12P, weight="bold", anchor="middle")

    # Inside CH224K #2 12V+ -> Fuse #2 -> 1N5822 #2 -> Combined 12V+ Bus (x=970)
    svg.wire([(658, 314), (970, 314)], C_12P, 2.8)
    svg.fuse_h(740, 314, "Fuse #2", "1A–2A")
    svg.diode_h(866, 314, "1N5822 #2 (3A)", "Stripe → bus", stripe_right=True, color="#0f172a")

    # Combined 12V+ vertical spine (x=970) and top bus to LR7843
    svg.wire([(970, 206), (970, 492)], C_12P, 3.0)
    svg.wire([(970, 206), (1110, 206), (1110, 240)], C_12P, 3.0)
    svg.dot(970, 206, C_12P)
    svg.dot(970, 314, C_12P)
    svg.badge(888, 173, 166, 22, "Combined 12V+ (~11.65V)", fill="#dc2626", size=9.8)

    # Outside 12V- (separate return across door) -> Common 12V- Rail (y=412)
    svg.wire([(300, 256), (438, 256), (438, 412), (1465, 412)], C_12M, 2.8)
    svg.text(382, 246, "12V- (sep.)", size=9, fill=C_12M, weight="bold", anchor="middle")
    svg.badge(456, 401, 130, 22, "Common 12V- Rail", fill="#0f172a", size=9.5)

    # Inside CH224K #2 12V- -> Common 12V-
    svg.wire([(658, 358), (696, 358), (696, 412)], C_12M, 2.8)
    svg.dot(696, 412, C_12M)

    # 12V Bulk Cap between Combined 12V+ (y=206) and Common 12V- (y=412)
    svg.cap_v(1018, 206, 412, "220–470 µF", ">= 16V", color="#0284c7", bg="#f8fafc", label_side="left")
    svg.dot(1018, 206, C_12P)
    svg.dot(1018, 412, C_12M)

    # Buck IN- up to Common 12V-
    svg.wire([(1070, 492), (1070, 412)], C_12M, 2.6)
    svg.dot(1070, 412, C_12M)

    # LR7843 GND/- down to Common 12V-
    svg.wire([(1208, 388), (1208, 412)], C_12M, 2.6)
    svg.dot(1208, 412, C_12M)

    # Single-point GND tie on far right (Common 12V- -> Breadboard GND)
    svg.wire([(1465, 412), (1465, 808)], C_LGND, 2.6)
    svg.text(1456, 616, "Single-point", size=9, fill=C_LGND, weight="bold", anchor="end")
    svg.text(1456, 629, "GND tie", size=9, fill=C_LGND, weight="bold", anchor="end")

    # Lock wires & mandatory 1N4007 flyback diode
    svg.wire([(1264, 278), (1348, 278)], C_12P, 2.8)
    svg.wire([(1264, 342), (1348, 342)], "#3b82f6", 2.8)
    svg.wire([(1308, 278), (1308, 342)], "#1e293b", 2.2)
    svg.dot(1308, 278, C_12P)
    svg.dot(1308, 342, "#3b82f6")
    svg.diode_v(1308, 310, "1N4007", "Stripe → Lock+", stripe_top=True, color="#0f172a")

    # ── 5V BUCK -> 100uF -> 1N5819 -> XIAO 5V ────────────────────────────────
    svg.wire([(920, 536), (772, 536)], C_5V, 2.8)
    svg.diode_h(818, 536, "1N5819", "Stripe → 5V", stripe_right=False, color="#0f172a")
    svg.text(786, 558, "~4.7V", size=9, fill=C_5V, weight="bold", anchor="middle")
    svg.cap_v(878, 536, 808, "100 µF", ">= 10V + 0.1µF", color="#0284c7", bg="#eef2ff", label_side="left")
    svg.dot(878, 536, C_5V)
    svg.dot(878, 808, C_LGND)

    # ── COMMON BREADBOARD GND RAIL ────────────────────────────────────────────
    svg.wire([(316, 808), (1465, 808)], C_LGND, 2.8)
    svg.dot(1465, 808, C_LGND)
    svg.badge(910, 797, 174, 22, "Common Breadboard GND", fill="#334155", size=9.5)

    # XIAO GND, Buck OUT-, LR7843 Ctrl GND
    svg.wire([(660, 744), (660, 808)], C_LGND, 2.6)
    svg.dot(660, 808, C_LGND)
    svg.wire([(1025, 610), (1025, 808)], C_LGND, 2.6)
    svg.dot(1025, 808, C_LGND)
    svg.wire([(1158, 388), (1158, 808)], C_LGND, 2.2, halo="#f8fafc")
    svg.dot(1158, 808, C_LGND)

    # ── CONTROL SIGNALS ACROSS DOOR ───────────────────────────────────────────
    # D0 (Green #1)
    svg.wire([(300, 520), (548, 520)], C_SW, 2.4)
    svg.text(382, 510, "SW → D0", size=9, fill=C_SW, weight="bold", anchor="middle")

    # D3 (Red LED +)
    svg.wire([(300, 554), (548, 554)], C_LED, 2.4)
    svg.text(382, 544, "LED+ ← D3", size=9, fill=C_LED, weight="bold", anchor="middle")

    # D2 -> 100 Ohm (inside) -> Buzzer + (outside)
    svg.wire([(548, 712), (300, 712)], C_BUZ, 2.4)
    svg.resistor_h(494, 712, "100 Ω", "inside")
    svg.text(382, 702, "Buzzer+ ← D2", size=9, fill=C_BUZ, weight="bold", anchor="middle")

    # D1 -> LR7843 PWM/IN
    svg.wire([(772, 672), (1108, 672), (1108, 388)], C_MOS, 2.4, halo="#eef2ff")
    svg.text(945, 663, "D1 (GPIO1) → LR7843 PWM/IN", size=9.5, fill=C_MOS, weight="bold", anchor="middle")

    # Outside Logic GND (Green #2 + Black LED- + Buzzer- shared on wire #6)
    svg.wire([(300, 586), (316, 586), (316, 808)], C_LGND, 2.4)
    svg.wire([(300, 610), (316, 610)], C_LGND, 2.4)
    svg.wire([(300, 750), (316, 750)], C_LGND, 2.4)
    svg.dot(316, 610, C_LGND)
    svg.dot(316, 750, C_LGND)
    svg.text(382, 798, "Logic GND", size=9, fill=C_LGND, weight="bold", anchor="middle")

    # ── Footer Safety Callouts ────────────────────────────────────────────────
    svg.rect(24, 874, 1512, 46, fill="#fef2f2", stroke="#ef4444", sw=1.5, rx=8)
    notes = [
        (46, "1N4007 flyback diode MANDATORY: silver stripe on Lock+."),
        (418, "Both 1N5822 stripes face Combined 12V+ bus (zero backfeed)."),
        (802, "1N5819 stripe faces XIAO 5V (safe USB-C + PD flashing)."),
        (1176, "Keep Outside 12V- separate from Logic GND across door."),
    ]
    for nx, txt in notes:
        svg.text(nx, 901, "⚠  " + txt, size=10.5, fill="#991b1b", weight="bold")

    return svg.render()


def main() -> int:
    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    OUT_PATH.write_text(build_diagram(), encoding="utf-8")
    print(f"Generated {OUT_PATH} ({OUT_PATH.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
