# Morse Code Electromagnetic Lock — Hardware & Wiring Guide

> **Revision:** Breadboard Prototype (v1.1 — Dual USB-C PD)
> **MCU:** Seeed Studio XIAO ESP32-C6 (3.3V logic)
> **Power:** Dual USB-C PD 12V inputs (Inside + Outside door, diode-ORed via 2× `1N5822`) with fixed-5V step-down buck converter

## Architecture Overview

Two **fixed-12V `CH224K` USB-C PD trigger ports** provide power from either side of the door — **Inside** (primary) or **Outside** (backup/alternate). Either port powers the **entire system** (both the ESP32-C6 and the 12V lock), so the Morse code is always required to unlock from outside.

Each port's `12V +` lead passes through its own **1 A–2 A inline fuse** (mounted inside the door) and its own **`1N5822` (3 A, 40 V) Schottky ORing diode** before joining a combined `~11.65V` bus. This prevents backfeeding if both ports are plugged in at the same time. **No inline power switch** is used — simply unplug USB-C when needed, so an inside switch can never accidentally disable outside emergency power.

### Physical Door-Side Split

- **Outside the Door:** Outside `CH224K` fixed-12V USB-C PD trigger port, **Gebildet 12mm momentary red LED push button**, and **3.3V passive piezo buzzer** (for audible Morse sidetones outside).
- **Inside the Door (Protected Side):** Inside `CH224K` fixed-12V USB-C PD trigger port, **2× inline fuses**, **2× `1N5822` ORing diodes**, **`220–470 µF` 12V bulk cap**, **fixed-5V buck converter** (`100 µF` + optional `0.1 µF` caps + **`1N5819` Schottky blocking diode**), **XIAO ESP32-C6** (breadboard) + **`100 Ω` buzzer resistor**, **`LR7843` / `AOD4184` opto-isolated MOSFET module**, **DFRobot 12V Inclined Electromagnetic Lock (`FIT0624`)**, and **`1N4007` flyback diode**.

> **Design Notes:**
> - The previously considered `SRD-05VDC-SL-C` 5V relay module is retired in favor of a 3.3V opto-MOSFET module (silent switching, negligible control current, and no relay-coil brownout risk).
> - The `DFR0785-B` PCB button was replaced by the panel-mount Gebildet 12mm button (independent switch + software-controlled red LED).
> - The inline SPST power switch was removed so outside emergency PD power can never be accidentally switched off from inside.

---

## Bill of Materials (BOM)

### Already Owned

| Component | Qty | Notes |
| :--- | :---: | :--- |
| **Seeed Studio XIAO ESP32-C6** | 1 | 3.3V RISC-V MCU. Solder the included 14-pin headers if unsoldered for breadboard use. |
| **DFRobot Inclined Electromagnetic Lock 12V (`FIT0624`)** | 1 | 12V DC, 0.4 A. Power ON retracts bolt (unlock); spring returns when OFF (lock). |
| **Electrolytic & Ceramic Capacitors (assortment)** | 2–3 | Select `1× 220–470 µF` (rated **≥ 16V / 25V**) for the 12V rail, plus `1× 100 µF` (rated **≥ 10V**) and optional `1× 0.1 µF` ceramic for the 5V rail. |

### Need to Buy

| Component | Qty | Key Specs | Amazon Search Term | Notes |
| :--- | :---: | :--- | :--- | :--- |
| **`LR7843` / `AOD4184` 3.3V Opto-Isolated MOSFET Module** | 1 *(sold in packs)* | 3.3V–20V PWM input, low-side DC switch (≥ 30V, 15A) | `LR7843 MOSFET module 3.3V optocoupler` | Screw terminals on load side, 2-pin `PWM`/`GND` header on control side. Skip `FR120N` if choosing a variant. |
| **Fixed-12V USB-C PD Trigger / Decoy Board (`CH224K`)** | **2** | Fixed 12V PDO output | `USB-C PD 12V trigger board CH224K fixed` | 1 inside + 1 outside. Avoid exposed push-button selectable triggers that could accidentally jump to 20V. |
| **USB-C PD Wall Charger & Cable** *(if not owned)* | 1 | Must explicitly list `12V⎓1.5A` (or higher) on label | `USB-C PD charger 12V 20W 30W` | 12V is optional in USB PD 3.0+; verify `12V` is printed on the brick. Optional: keep a 12V-capable PD power bank for outside backup. |
| **Fixed-5V DC-DC Step-Down Buck Converter** | 1 | Input 6–24V, **Fixed 5V** output, ≥ 1A (`Mini560 5V` or fixed `MP1584EN`) | `Mini560 5V fixed buck converter` or `MP1584EN fixed 5V` | Fixed output avoids trim-pot misadjustment. |
| **Diode Assortment Kit (14-value, must include `1N5822`)** | 1 kit | **14-value kit** containing `1N5822` (3 A Schottky), `1N4007`, and `1N5819` | `BOJACK 240pcs diode assortment kit 1N5822` or `Chanzon 200pcs diode assortment kit` | Supplies `2× 1N5822` (PD ORing), `1× 1N4007` (lock flyback), and `1× 1N5819` (XIAO 5V blocking). Smaller 10-value kits often stop at `1N5819`. |
| **Inline Fuse Holder + 1 A–2 A Fast-Blow Fuses** | **2 holders + fuses** | 5×20 mm glass or mini blade holder, 1 A or 2 A fuses | `inline fuse holder 1A 2A 12V` | One per PD port on `12V +`, mounted inside the door before each `1N5822` diode. |
| **Breadboard + DuPont Jumper Wire Kit** | 1 | 400-pt or 830-pt breadboard + M-M and M-F jumpers | `830 breadboard jumper wire kit` | For the 3.3V / 5V control circuit (inside). |
| **22 AWG Hookup Wire (Red & Black)** | 1 | Stranded or solid 22 AWG | `22 AWG silicone hookup wire red black` | For off-breadboard 12V wiring and the door pass-through bundle between Outside and Inside. |
| **100 Ω Resistor (1/4 W)** | 1 | 100 Ω ±5% | `100 ohm resistor 1/4W` | Series GPIO protection on `D2` (inside, before the buzzer wire crosses the door). |
| **3.3V Passive Piezo Buzzer** | 1 | 3.3V–5V passive piezo buzzer/transducer (PWM-driven) | `3.3V passive piezo buzzer` | Mounted **outside**; plays custom Morse sidetones (e.g., 700 Hz) and unlock/error chimes via PWM on `D2`. |
| **Gebildet 12mm Momentary Push Button (Red LED, 3V–9V)** | 1 *(sold in 4-pack)* | 12mm IP65 momentary switch, 3V–9V built-in red LED, 4 wires (2× Green switch, Red LED+, Black LED-) | `Gebildet 12MM Momentary Push Button 3V-9V Red LED` | Mounted **outside**; independent switch on `D0` + `GND` (`INPUT_PULLUP`) and red LED on `D3` + `GND`. |

---

## Wiring Diagrams

### Vector Schematic

![DitDah Latch Wiring Diagram](./docs/wiring_diagram.svg)

*(Regenerate anytime after layout tweaks with `python tools/generate_wiring_svg.py`.)*

### Mermaid Block Diagram

```mermaid
flowchart LR
  subgraph OUTSIDE["Outside the Door"]
    OPSU["Outside USB-C PD Source (12V 1.5A+)"] --> OPD["Outside CH224K (Fixed 12V)"]
    OBTN["Gebildet 12mm Switch (2x Green)"]
    OLED["Button Red LED (3V-9V)"]
    OBUZ["3.3V Passive Piezo Buzzer"]
  end

  subgraph INSIDE["Inside the Door (Protected Side)"]
    IPSU["Inside USB-C PD Source (12V 1.5A+)"] --> IPD["Inside CH224K (Fixed 12V)"]
    FUSE1["Fuse #1 (1A-2A, Outside PD)"] --> D5822A["1N5822 #1 (Stripe to Bus)"]
    FUSE2["Fuse #2 (1A-2A, Inside PD)"] --> D5822B["1N5822 #2 (Stripe to Bus)"]
    D5822A --> BUS12["Combined 12V+ Bus (~11.65V)"]
    D5822B --> BUS12
    BUS12 --> CAP12["12V Bulk Cap (220-470 uF, >=16V)"]
    CAP12 --> MVIN["LR7843 Load VIN/+"]
    MVIN -- "Lock +" --> LOCK["DFRobot 12V Lock (FIT0624)"]
    LOCK -- "Lock -" --> MOUT["LR7843 Load OUT/LOAD"]
    MVIN -- "Cathode (stripe)" --> D1N4["1N4007 Flyback Diode"]
    D1N4 -- "Anode" --> MOUT
    MGND["LR7843 Load GND/-"] -- "12V -" --> GND12["Common 12V- Rail"]

    CAP12 -- "12V +" --> BUCK["Fixed 5V Buck Converter"]
    BUCK -- "5V +" --> CAP5["5V Cap (100 uF >=10V + 0.1 uF)"]
    CAP5 --> D5819["1N5819 Schottky (Stripe to XIAO)"]
    D5819 -- "~4.7V" --> XIAO["XIAO ESP32-C6 (5V)"]
    BUCK -- "5V -" --> GNDL["Common Breadboard GND"]
    GND12 --- GNDL

    XIAO -- "D1 (GPIO1) PWM/IN" --> MCTRL["LR7843 Control (Optocoupler)"]
    MCTRL -- "Control GND" --> GNDL
    XIAO -- "D2 (GPIO2)" --> R100["100 Ohm Resistor"]
  end

  OPD -- "Outside 12V+ (22 AWG)" --> FUSE1
  OPD -- "Outside 12V- (22 AWG)" --> GND12
  IPD -- "Inside 12V+" --> FUSE2
  IPD -- "Inside 12V-" --> GND12

  OBTN -- "Green #1 -> D0 (INPUT_PULLUP)" --> XIAO
  OBTN -- "Green #2 (Logic GND)" --> GNDL
  XIAO -- "D3 (GPIO21) -> Red (LED+)" --> OLED
  OLED -- "Black (LED-, Logic GND)" --> GNDL
  R100 -- "Buzzer +" --> OBUZ
  OBUZ -- "Buzzer - (Logic GND)" --> GNDL
```

### ASCII Schematic

```text
  ============================== OUTSIDE THE DOOR ==============================

  [Outside USB-C PD] ---> [Outside CH224K #1]
                             (+) Out 12V+ ----------------------------------------+
                             (-) Out 12V- -------------------------------------+  |
                                                                               |  |
  [Gebildet 12mm Button]     Green #1 (SW)  --------------------------------+  |  |
                             Green #2 (SW)  --+                             |  |  |
                             Red (LED +)    --|--------------------------+  |  |  |
                             Black (LED -)  --+ (Outside Logic GND)      |  |  |  |
                                              +-----------------------+  |  |  |  |
  [3.3V Passive Buzzer]      (+) ----------------------------------+  |  |  |  |  |
                             (-) -------------+                    |  |  |  |  |  |
                                              |                    |  |  |  |  |  |
  =========================== DOOR PASS-THROUGH (6 wires) =========|==|==|==|==|==|====
                                              |                    |  |  |  |  |  |
  ========================== INSIDE THE DOOR (Protected) ==========|==|==|==|==|==|====
                                                                   |  |  |  |  |  |
  [Outside CH224K #1 12V+] <---------------------------------------)--(--(--(--(--+
     ---[Fuse #1: 1A-2A]---[ >| 1N5822 #1 (3A) ]---+               |  |  |  |  |
                            (stripe to bus)        |               |  |  |  |  |
                                                   |               |  |  |  |  |
  [Inside USB-C PD] ---> [Inside CH224K #2]        |               |  |  |  |  |
     (+) In 12V+ ---[Fuse #2: 1A-2A]---[ >| 1N5822 #2 (3A) ]---+   |  |  |  |  |
                                        (stripe to bus)        |   |  |  |  |  |
                                                               |   |  |  |  |  |
  Combined 12V+ Bus (~11.65V) <--------------------------------+---+  |  |  |  |
     |        |                                                       |  |  |  |
    (+)       +---> [LR7843 VIN/+] --- [Lock +] ---> [12V Lock] ---+  |  |  |  |
  220-470uF   |                    +-- [ |< 1N4007 Flyback ]-------+  |  |  |  |
   (>=16V)    |                    |   (stripe on Lock +)          |  |  |  |  |
    (-)       |                                               [OUT/LOAD] |  |  |
     |        +---> [Fixed 5V Buck IN+]                            |  |  |  |  |
     |                                    +------------------------+  |  |  |  |
  Common 12V- Rail <---+--- [Out 12V-] ---)---------------------------)--)--)--+
     |                 +--- [In 12V-]     |  [LR7843 Opto-MOSFET]     |  |  |
     |                 +--- [LR7843 GND/-]|  (Low-Side Switch)        |  |  |
     |                 +--- [Buck IN-]    |   [PWM/IN]  [GND(Ctrl)]   |  |  |
     |                                    |      ^           |        |  |  |
  ---|------------- 5V & 3.3V Breadboard -|------|-----------|--------|--|--|--
     |                                    |      |           |        |  |  |
  [Fixed 5V Buck]                         |      |           |        |  |  |
     (OUT+) --+-[ >| 1N5819 ]--> [5V]     +------+--+        |        |  |  |
              |  (stripe to 5V)  | XIAO ESP32-C6 |  |        |        |  |  |
             (+)                 |               |  |        |        |  |  |
           100uF (>=10V)         | D0 (GPIO0) <--+--)--------+--------)--+  |  | (Green #1)
           (+ opt 0.1uF)         | D3 (GPIO21) --+--)--------+--------)-----+  | (Red LED+)
             (-)                 | D1 (GPIO1)  --+--+ (to LR7843 PWM) |        |
     (OUT-) --+------------------+ D2 (GPIO2)  --+-[100 Ohm]----------+--------) (Buzzer +)
              |                  | GND         --+-----------+--------+        |
              +------------------+---------------+           |        |        |
                                 (Common Breadboard GND <----+--------+--------+)
```

> **Ground Separation Note:** Keep the Outside `CH224K` `12V -` wire (22 AWG) separate from the Outside 3.3V Logic `GND` wire until they meet inside the enclosure so lock-current pulses do not cause ground bounce on `D0`, `D2`, or `D3`.

### Pin-to-Pin Connection Tables

#### Table A — XIAO ESP32-C6 Pinout & Breadboard Connections (Inside)

| XIAO Pin | ESP32-C6 GPIO | Connect To | Location | Signal / Voltage | Notes |
| :--- | :---: | :--- | :---: | :--- | :--- |
| **`D0`** | `GPIO0` | Gebildet Button **`Green #1`** (`Green #2` → Logic `GND`) | Outside (via pass-through) | Digital IN (`INPUT_PULLUP`), 3.3V | Active-LOW: `LOW` when pressed, `HIGH` when released. |
| **`D1`** | `GPIO1` | `LR7843` **`PWM` / `IN`** | Inside | Digital OUT, 3.3V | `HIGH` unlocks lock, `LOW` locks it. |
| **`D2`** | `GPIO2` | `100 Ω` resistor (inside) → **Buzzer `+`** (outside) | Inside → Outside | PWM OUT, 3.3V | Drives 3.3V passive piezo buzzer via PWM/`tone()` for Morse tones & chimes. |
| **`D3`** | `GPIO21` | Gebildet Button **`Red` (LED `+`)** | Outside (via pass-through) | Digital OUT, 3.3V | Controls built-in red LED (`HIGH` = ON); `Black` (LED `-`) goes to Logic `GND`. |
| **`5V`** | — | `1N5819` **Cathode (silver stripe)** | Inside | ~4.7V Power IN | Anode of `1N5819` goes to Fixed-5V Buck `OUT+`. |
| **`GND`** | — | Common Breadboard `GND` rail | Inside | Ground | Ties together Outside Logic `GND` (Button `Green #2`, `Black` LED `-`, Buzzer `-`), `LR7843` control `GND`, `100 µF` cap `-`, Buck `OUT-`, and `Common 12V-`. |

> **Strapping Pin Check:** `D0` (`GPIO0`), `D1` (`GPIO1`), `D2` (`GPIO2`), and `D3` (`GPIO21`) are all safe general-purpose edge pins on the XIAO ESP32-C6. They avoid boot/strapping pins such as `GPIO8`, `GPIO9` (`BOOT`), and `GPIO15` (`LED_BUILTIN`).

#### Table B — Dual 12V Power Path, ORing Diodes & `LR7843` Screw Terminals (Inside)

| Component / Terminal | Connect To | Notes |
| :--- | :--- | :--- |
| **Outside `CH224K #1` `12V +`** | **Fuse #1 (1 A–2 A)** → **`1N5822 #1` Anode (no stripe)** | Crosses door as 22 AWG; fuse & diode mount **inside**. |
| **Inside `CH224K #2` `12V +`** | **Fuse #2 (1 A–2 A)** → **`1N5822 #2` Anode (no stripe)** | Mounted **inside**. |
| **`1N5822 #1` & `#2` Cathodes (stripes)** | Tied together to form **Combined `12V+` Bus (~11.65V)** | Prevents backfeed between PD ports if both are plugged in. |
| **Both `CH224K` `12V -` leads** | **Common `12V-` Rail** | Keep Outside `12V -` wire separate through the door. |
| **Combined `12V+` Bus (~11.65V)** | `220–470 µF` Cap `+`, Buck `IN+`, and `LR7843` **`VIN / +`** | Route with 22 AWG hookup wire (off-breadboard). |
| **`LR7843` `VIN / +`** | Combined `12V+` Bus **AND** Lock **`+`** **AND** `1N4007` **Cathode (stripe)** | Both supply `+` and lock `+` share this terminal. |
| **`LR7843` `OUT / LOAD`** | Lock **`-`** **AND** `1N4007` **Anode (no stripe)** | Low-side MOSFET drain switches lock `-` to ground. |
| **`LR7843` `- / GND`** | **Common `12V-` Rail** | Low-side MOSFET source return. |
| **`1N4007` Flyback Diode** | Parallel across **Lock `+`** and **Lock `-`** | **Stripe (cathode) MUST face Lock `+`.** |

#### Door Pass-Through Wire Bundle Summary

| Wire | Gauge / Type | Origin (Outside) | Destination (Inside) |
| :--- | :---: | :--- | :--- |
| 1. Outside `12V +` | 22 AWG Red | Outside `CH224K #1` `+` | **Fuse #1** input |
| 2. Outside `12V -` | 22 AWG Black | Outside `CH224K #1` `-` | **Common `12V-` Rail** |
| 3. Button Switch | Signal wire | Gebildet `Green #1` | XIAO **`D0`** (`GPIO0`) |
| 4. Button LED `+` | Signal wire | Gebildet `Red` | XIAO **`D3`** (`GPIO21`) |
| 5. Buzzer `+` | Signal wire | Passive Piezo Buzzer `+` | `100 Ω` resistor (on XIAO **`D2`**) |
| 6. Outside Logic `GND` | Signal wire | Shared: Button `Green #2`, Button `Black` (LED `-`), Buzzer `-` | Breadboard **`GND`** rail |

*(6 wires total if `Green #2`, `Black`, and `Buzzer -` share one dedicated outside logic `GND` wire, or 8 wires if run individually. Keep Wire #2 `Outside 12V -` separate from Wire #6 `Outside Logic GND` through the door.)*

> **Optocoupler Isolation Note:** On the `LR7843` module, the control side (`PWM` / `GND`) is optically isolated from the load side (`VIN` / `OUT` / `-`). Keep the control `GND` connected to the breadboard `GND`, and keep the load `-` connected to the `Common 12V-` rail.

---

## Critical Safety & Design Notes

1. **Dual-PD `1N5822` ORing & backfeed safety.**
   - Both **`1N5822` silver stripes (cathodes)** MUST point toward the **Combined `12V+` Bus**. If either diode is reversed, that port will not deliver power (and could block or short if miswired).
   - Expect a ~0.35V Schottky forward drop (~`11.65V` on the combined bus). Both the `FIT0624` lock and the fixed-5V buck converter run comfortably at `11.65V`.
   - Mount **both inline fuses inside the door** (protected side) so the outside port cannot be bypassed or shorted upstream of the ORing stage.
   - Keep Outside `12V -` separate from Outside 3.3V Logic `GND` across the door pass-through to avoid lock-current ground bounce on the button and buzzer lines.
2. **Gebildet 12mm button switch & LED wiring.**
   Wire the two **Green** switch leads strictly between `D0` and Logic `GND` using `INPUT_PULLUP` in code (never connect them to `5V` or `12V`, since ESP32-C6 GPIOs are strictly **3.3V max**). The 3V–9V rated red LED already includes an internal current-limiting resistor and is safe to drive directly from `D3` at 3.3V.
3. **`1N4007` flyback diode across the lock is mandatory with a MOSFET.**
   When the solenoid releases, it generates a large reverse-voltage inductive spike. Without the `1N4007` (**silver stripe on Lock `+`**), that first spike can permanently short or destroy the `LR7843` MOSFET.
4. **`1N5819` Schottky blocking diode protects USB-C flashing.**
   On the XIAO ESP32-C6, the `5V` pin is tied directly to USB `VBUS`. Placing a `1N5819` inline between the Buck `OUT+` (**anode**) and XIAO `5V` (**cathode / stripe**) prevents the two 5V supplies from backfeeding each other if you plug in USB-C while either 12V PD port is active. The ~0.3V forward drop leaves ~4.7V, which is plenty for the XIAO's onboard 3.3V regulator.
5. **Keep 12V off the breadboard rails.**
   Use 22 AWG hookup wire and screw terminals for the entire 12V power and lock circuit (including both PD trigger leads, fuses, `1N5822` diodes, and `LR7843` load terminals). Only 3.3V and 5V logic/control signals should live on the breadboard.
6. **Check capacitor voltage ratings and polarity.**
   - **12V rail:** `220–470 µF` electrolytic rated **≥ 16V** (25V preferred) — negative stripe to `Common 12V-`. This smooths the lock's startup pulse so neither USB-C PD charger trips or re-negotiates.
   - **5V rail:** `100 µF` electrolytic rated **≥ 10V** (negative stripe to `GND`) plus optional `0.1 µF` ceramic across `5V` and `GND` near the XIAO.

### Audio Feedback (3.3V Passive Piezo Buzzer)

The **3.3V passive piezo buzzer** (mounted outside the door) connects to `D2` (`GPIO2`) through a **`100 Ω` series resistor** (mounted inside the door) to protect the ESP32-C6 GPIO pin from capacitive inrush current spikes.

- Because this is a **passive** piezo buzzer, it does not oscillate on its own — driving `D2` with a static `HIGH` only produces a faint click.
- Drive `D2` with a **PWM signal** (for example, Arduino `tone(D2, 700)` or ESP32 LEDC PWM) to generate a clear ~700 Hz Morse sidetone while pressing the button, plus distinct unlock and error chimes.

---

## Safe Power-Up & Bring-Up Test Checklist

Complete these steps **in order** before connecting the lock or XIAO together:

- [ ] **1. Verify BOTH USB-C PD 12V triggers (unloaded).**
  Plug each `CH224K` trigger board (Inside and Outside) individually into your USB-C PD charger with nothing else attached. Measure across `+` and `-` with a multimeter and confirm **`~12.0V DC`** on both. If either reads `9V` or `5V`, your charger does not advertise a 12V PDO — switch to a PD charger labeled `12V⎓1.5A` or higher.
- [ ] **2. Verify dual fuses, `1N5822` ORing (zero backfeed), and 5V buck (XIAO & lock disconnected).**
  Wire `CH224K #1/#2 → Fuses #1/#2 → 1N5822 #1/#2 → Combined 12V+ Bus → 220–470 µF Cap → Fixed 5V Buck → 100 µF Cap → 1N5819`.
  - **Plug into Inside PD only:**
    - Combined `12V+` bus to `12V -`: **`~11.6–11.7V DC`**
    - Unplugged **Outside PD** input (before Outside `1N5822` anode) to `12V -`: **`~0V`** *(confirms zero backfeed)*
    - Buck `OUT+` to `GND`: **`~5.0V DC`**
    - After `1N5819` cathode (stripe) to `GND`: **`~4.6–4.7V DC`**
  - **Unplug Inside PD and plug into Outside PD only:**
    - Combined `12V+` bus to `12V -`: **`~11.6–11.7V DC`**
    - Unplugged **Inside PD** input (before Inside `1N5822` anode) to `12V -`: **`~0V`** *(confirms zero backfeed)*
    - Buck `OUT+` (`~5.0V DC`) and after `1N5819` (`~4.6–4.7V DC`).
  Unplug both PD cables once verified.
- [ ] **3. Test the XIAO, button, and buzzer on USB-C only.**
  With **both 12V PD cables unplugged**, connect the XIAO ESP32-C6 to your PC via USB-C. Verify:
  - Briefly touch the Gebildet **Red** and **Black** wires to `3V3` and `GND` to confirm the red LED lights brightly at 3.3V, then verify driving `D3` `HIGH` turns it on.
  - With `INPUT_PULLUP` enabled on `D0`, confirm pressing the button pulls `D0` **`LOW`** (and releasing returns it to `HIGH`).
  - Driving `D2` with a PWM tone (e.g., `tone(D2, 700, 200)`) sounds the passive piezo buzzer clearly (plain `digitalWrite(D2, HIGH)` only produces a click on a passive buzzer).
- [ ] **4. Verify `1N4007` polarity, lock actuation, and dual-PD failover.**
  Double-check that the **`1N4007` silver stripe is on `Lock +`** and `LR7843` screw terminals match Table B.
  - **Inside PD only:** Plug in Inside PD, pulse `D1` `HIGH` for 2–3 s and back `LOW`. Confirm the bolt retracts cleanly, springs back when `LOW`, the `LR7843` LED toggles, and neither the XIAO nor the PD charger resets.
  - **Dual plug-in & failover:** While Inside PD is live, plug in **Outside PD** (both live simultaneously). Unplug **Inside PD** — confirm the XIAO stays running seamlessly with no reset, and pulsing `D1` `HIGH` actuates the lock cleanly on **Outside PD alone**.
