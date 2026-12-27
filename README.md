# DitDah Latch

> **`-.. .. - -.. .- .... / .-.. .- - -.-. ....`**
>
> *19th-century telegraphy meets a 21st-century smart lock.*

**DitDah Latch** is an electromagnetic door lock powered by a **Seeed Studio XIAO ESP32-C6** that unlocks when you tap the secret **Morse code** on a glowing red button. No keypads, no sticky touchscreens — just pure dots, dashes, a crisp piezo sidetone, and a latch that clunks open like a secret clubhouse.

---

## What Makes It Fun

- **Adaptive WPM Decoder (5–30 WPM):** Tap like a caffeinated ham radio operator or a sleepy beginner carrying groceries. The hybrid EMA + per-sequence 2-cluster timing algorithm adapts to your rhythm automatically.
- **Sassy Rejection (`-. ---`):** Mess up the code and the red LED and piezo buzzer team up to flash and buzz **`"NO"`** right back at you at `350 Hz`. Try guessing 5 times in a row and it puts you in a **30-second timeout** while tattling to your smart home.
- **Tap-to-Change Passwords:** Rotate your secret word (3–12 alphanumeric chars, anything except `SET`) straight from the door button:
  ```text
  <Current Password>  SET  <New Password>  SET  <New Password>
  ```
  Get it right and it plays a cheerful **`"OK"`** (`--- -.-`) confirmation chime. Passwords are stored strictly as **salted `PBKDF2-HMAC-SHA256` hashes** in NVS — never plaintext on flash.
- **Dual USB-C PD 12V Power (Inside + Outside):** Primary power lives inside the door, and a matching backup USB-C PD port waits outside. Both are fused (`1 A–2 A`) and diode-ORed (`2× 1N5822`), so if inside power ever dies, just plug a 12V PD power bank into the door. *(Relax — it still won't unlock until you tap the Morse code.)*
- **Two Smart-Home Flavors:** One shared C++17 **`morse_core`** library powers your choice of:
  - **ESPHome (`esp-idf`)** for seamless Home Assistant control, telemetry, and events.
  - **Matter (`esp-matter` Door Lock `0x0101`)** over **Wi-Fi** or **Thread**.

---

## Hardware Snapshot

| Role | Part |
| :--- | :--- |
| **Brain** | Seeed Studio XIAO ESP32-C6 (RISC-V, Wi-Fi 6 + Thread + BLE) |
| **Muscle** | DFRobot 12V Inclined Electromagnetic Lock (`FIT0624`, 0.4 A) |
| **Switch** | `LR7843` / `AOD4184` 3.3V Opto-Isolated Low-Side MOSFET + `1N4007` Flyback Diode |
| **Input** | Gebildet 12mm IP65 Momentary Button (Independent Switch + 3V–9V Red LED) |
| **Voice** | 3.3V Passive Piezo Buzzer (driven via LEDC PWM + `100 Ω` resistor) |
| **Power** | `2× CH224K` Fixed-12V USB-C PD Triggers (Inside + Outside) → `2×` Fuses → `2× 1N5822` ORing Diodes → Fixed-5V Buck + `1N5819` Blocking Diode |

Full BOM, Amazon search terms, door pass-through wire bundle, Mermaid + ASCII schematics, and the multimeter bring-up checklist live in **[HARDWARE.md](./HARDWARE.md)**.

---

## Built-In Morse Cheat Sheet

| Word / Event | Morse | Red LED (`D3`) | Piezo Buzzer (`D2`) |
| :--- | :---: | :--- | :--- |
| **Live tap** | `.` / `-` | ON while pressed | `700 Hz` sidetone |
| **Unlock!** | — | Solid ON (`4 s` default) | Ascending chime (`523 → 659 → 784 Hz`) |
| **`NO`** *(wrong code / lockout)* | `-. ---` | Synchronized flash | `350 Hz` buzz |
| **`OK`** *(password updated)* | `--- -.-` | Synchronized flash | `880 Hz` beep + 2-note chime |
| **`SET`** *(change-password separator)* | `... . -` | — | Reserved keyword (cannot be a password) |

*(Forgot your password? There's no secret pin-hole button — connect over USB-C, erase NVS, and reflash to restore your build-time default.)*

---

## Documentation & Roadmap

- **[HARDWARE.md](./HARDWARE.md)** — BOM, dual USB-C PD architecture, wiring diagrams, safety notes, and bring-up checklist
- **[SOFTWARE.md](./SOFTWARE.md)** — Shared C++17 `morse_core` design, Hybrid Adaptive WPM math, password security, NVS schema, and ESPHome + Matter build guides

### Project Status

- [x] Hardware BOM, dual-PD protection & wiring diagrams ([HARDWARE.md](./HARDWARE.md))
- [x] Software architecture & protocol specification ([SOFTWARE.md](./SOFTWARE.md))
- [x] `core/morse_core` C++17 library, `tools/hash_secret.py` & host unit tests
- [x] Interactive Wokwi ESP32-C6 simulator ([builds/wokwi/README.md](./builds/wokwi/README.md))
- [x] ESPHome (`esp-idf`) & Matter (`esp-matter`) build scaffolds
- [ ] Breadboard bring-up, door mounting & live tap test

### Try It Right Now (No Hardware Required)

- **Wokwi ESP32-C6 Simulator:** Open [builds/wokwi/README.md](./builds/wokwi/README.md) for 3-step instructions to paste `wokwi_single_file.ino` + `diagram.json` into [wokwi.com](https://wokwi.com/projects/new/esp32-c6) (demo password: **`OWL`** = `--- .-- .-..`).
- **Host Unit Tests:** Build `tests/` with CMake + Ninja + CTest to verify the ITU Morse table, Hybrid Adaptive WPM decoder, RFC PBKDF2-HMAC-SHA256 crypto, password grammar, and lockout state machine.

---

*Now go forth and tap responsibly.* `-- . - .-. ---` *(Wait — that's `METRO`, not your password.)*
