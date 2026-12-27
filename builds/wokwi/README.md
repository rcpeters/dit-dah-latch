# DitDah Latch — Wokwi ESP32-C6 Simulator

Test the full `morse_core` firmware interactively in your browser (**no hardware or local ESP-IDF install required**).

## Simulated Circuit (`diagram.json`)

Wokwi does not include built-in parts for an `LR7843` opto-MOSFET or a 12V solenoid lock, so the simulator uses a **relay module** (switching the green `LOCK` LED) plus a **servo latch arm** to mirror `GPIO1`.

| Wokwi Part | ESP32-C6 Pin | Matches `HARDWARE.md` |
| :--- | :---: | :--- |
| Red push button (`MORSE (GPIO0)`) | `GPIO0` → `GND` | Gebildet 12mm button (`Green #1`/`#2`, `INPUT_PULLUP`) |
| Relay module (`relay1`, `npn`) + green LED (`LOCK (NO)`) | `GPIO1` → `relay1:IN`, `5V` → `COM`, `NO` → LED | `LR7843` MOSFET switch + 12V lock energized indicator |
| Servo latch (`servo_lock`) | `GPIO4` (`PWM`), `5V`, `GND` | Visual stand-in for physical bolt retraction (`0°` locked / `180°` open) |
| Piezo buzzer (`bz1`) + `100 Ω` | `GPIO2` → `GND` | 3.3V passive piezo buzzer (audible in browser!) |
| Red LED (`BTN LED (GPIO21)`) + `220 Ω` | `GPIO21` → `GND` | Gebildet 12mm built-in red LED |

> **Emulator Speed Note:** The exported Wokwi sketch defaults to **`100` PBKDF2 iterations** (instead of `10,000` on real hardware via `tools/hash_secret.py`) so valid sequences evaluate instantly instead of stalling Wokwi's browser RISC-V CPU emulator.

## Option A — Run in Your Browser (Fastest, 3 Steps)

1. Go to [wokwi.com/projects/new/esp32-c6](https://wokwi.com/projects/new/esp32-c6).
2. In the **`sketch.ino`** tab, select all and paste **`wokwi_single_file.ino`** (regenerate anytime via `python tools/export_wokwi_sketch.py --password OWL`).
3. Click the **`diagram.json`** tab at the top of the editor, select all, and paste **`diagram.json`** (a new ESP32-C6 project starts with only the bare board until you replace `diagram.json`; if parts sit near the edge, click the **Fit to Screen** / zoom-out icon in the right pane), then click **Play**.

## Option B — Run in VS Code with Wokwi + PlatformIO

1. Generate `builds/wokwi/include/default_secret.h`:
   ```bash
   python tools/hash_secret.py --password OWL --out builds/wokwi/include/default_secret.h
   ```
2. Build with PlatformIO inside `builds/wokwi/` (`pio run`).
3. Launch the Wokwi extension using `wokwi.toml` and `diagram.json`.

## Things to Try in the Simulator

- **Demo Password:** `OWL` (`---` · `.--` · `.-..`) — green **LOCK** LED turns ON for `4 s` with an ascending chime!
- **Wrong Code:** Tap any random dots/dashes → red LED + buzzer flash and beep **`"NO"` (`-. ---`)** at `350 Hz`.
- **Change Password:** Tap `OWL` *(pause)* `SET` (`... . -`) *(pause)* `FOX` (`..-. --- -..-`) *(pause)* `SET` *(pause)* `FOX` → flashes and beeps **`"OK"` (`--- -.-`)**.
- **Brute-Force Lockout:** Enter 5 bad codes in a row → enters `30 s` lockout (pressing the button plays `"NO"`).
- **Simulated Home Assistant / Matter Serial Commands** (type in the Wokwi Serial Monitor):
  - `unlock` — simulates remote HA/Matter Unlock (also clears lockout)
  - `lock` — immediately relocks
  - `status` — prints lock state, lockout state, fail count, last WPM, unlock duration
  - `reset` — clears simulated NVS and restores the build-time default password
