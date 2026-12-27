# Morse Code Electromagnetic Lock — Software Specification

> **Revision:** v1.0 (C++ / ESP-IDF Shared Core)
> **Target MCU:** Seeed Studio XIAO ESP32-C6 (RISC-V, 4 MB Flash, Wi-Fi 6 + IEEE 802.15.4 Thread + BLE 5)
> **Hardware Companion:** [HARDWARE.md](./HARDWARE.md) (v1.1 — Dual USB-C PD)

## Overview

This document specifies the C++ firmware architecture for the **Morse Code Electromagnetic Lock** on the Seeed Studio XIAO ESP32-C6. Both smart-home builds share a single framework-agnostic core library (**`morse_core`**) with thin ESP-IDF platform adapters:

1. **ESPHome Build (`esp-idf` external component):** Exposes a native Home Assistant `Lock` entity (remote Unlock/Lock + live state), configurable auto-relock duration, lockout status, failed-attempt count, last decoded WPM, and activity events.
2. **Matter Build (`esp-matter` ESP-IDF app):** Exposes the official Matter **Door Lock Device Type (`0x000A`) / Door Lock Cluster (`0x0101`)** over **Wi-Fi** or **Thread** (selected via `sdkconfig` preset) with BLE commissioning.

### Key Capabilities

- **Core Timing Logic (Hybrid Adaptive WPM):** Tracks user speed in real time (5–30 WPM) via exponential moving averages (EMA) and refines dot/dash thresholds per attempt with a 1D 2-cluster split.
- **No Plaintext Secrets:** Build-time `PBKDF2-HMAC-SHA256` hashing stores only a salted hash in firmware defaults and NVS (plus optional ESP-IDF NVS encryption).
- **In-Band Password Change:** Update the password directly from the button using `<Current Password> SET <New Password> SET <New Password>`.
- **Synchronized LED + Buzzer Feedback:** Red LED (`D3`) and 3.3V passive piezo buzzer (`D2`) mirror taps, flash/beep `"NO"` (`-. ---`) on bad sequences, chime + hold LED solid on unlock, and flash/beep `"OK"` (`--- -.-`) on password updates.
- **Brute-Force Protection:** 5 consecutive failed attempts trigger a 30-second lockout cooldown and emit an alert to Home Assistant / Matter.

---

## Repository & Build Architecture

```text
morse-code-lock/
├── HARDWARE.md
├── SOFTWARE.md
├── core/
│   └── morse_core/
│       ├── CMakeLists.txt
│       ├── include/morse_core/
│       │   ├── adaptive_decoder.hpp    # Hybrid Adaptive WPM decoder (static buffers)
│       │   ├── feedback_player.hpp     # Non-blocking LED + buzzer pattern engine
│       │   ├── hal_interfaces.hpp      # IPlatformHal & IPasswordStore abstractions
│       │   ├── lock_controller.hpp     # Top-level state machine & command router
│       │   ├── morse_table.hpp         # ITU A-Z, 0-9 lookup table
│       │   └── password_manager.hpp    # Grammar validation & PBKDF2-HMAC-SHA256
│       └── src/
│           ├── adaptive_decoder.cpp
│           ├── feedback_player.cpp
│           ├── lock_controller.cpp
│           ├── morse_table.cpp
│           └── password_manager.cpp
├── tools/
│   └── hash_secret.py                  # Build-time secret -> default_secret.h generator
├── builds/
│   ├── esphome/
│   │   ├── morse_lock.yaml             # ESPHome device config (esp-idf)
│   │   ├── secrets.yaml.example        # Template (real secrets.yaml is gitignored)
│   │   └── components/morse_lock/
│   │       ├── __init__.py             # ESPHome schema & codegen
│   │       ├── morse_lock_component.h
│   │       └── morse_lock_component.cpp
│   └── matter/
│       ├── CMakeLists.txt
│       ├── partitions_4mb_matter.csv   # 4 MB layout (>=3 MB app partition)
│       ├── sdkconfig.defaults          # Shared Matter + Door Lock + BLE settings
│       ├── sdkconfig.wifi              # Matter-over-Wi-Fi transport preset
│       ├── sdkconfig.thread            # Matter-over-Thread (802.15.4) preset
│       ├── secrets.env.example         # Template (real secrets.env is gitignored)
│       └── main/
│           ├── app_main.cpp
│           └── matter_lock_driver.cpp
└── tests/
    ├── CMakeLists.txt                  # Host CMake/CTest build (no ESP hardware)
    ├── test_adaptive_decoder.cpp
    ├── test_password_manager.cpp
    └── test_lock_controller.cpp
```

### Layered Architecture Diagram

```mermaid
flowchart TB
  subgraph APPS["Smart-Home Firmware Builds"]
    ESPH["ESPHome Adapter (esp-idf external component)"]
    MAT["Matter Adapter (esp-matter Door Lock 0x0101)"]
  end

  subgraph CORE["Shared C++ Library (morse_core)"]
    CTRL["LockController (State Machine & Cooldown)"]
    DEC["AdaptiveMorseDecoder (Hybrid EMA + 2-Cluster)"]
    PWM["PasswordManager (Grammar + PBKDF2-HMAC-SHA256)"]
    FB["FeedbackPlayer (Non-Blocking LED + Buzzer)"]
    TBL["MorseTable (ITU A-Z, 0-9)"]
    DEC --> TBL
    CTRL --> DEC
    CTRL --> PWM
    CTRL --> FB
  end

  subgraph HAL["ESP-IDF Hardware & Storage Layer"]
    GPIO["GPIO Driver (D0 Input, D1 MOSFET, D3 LED)"]
    LEDC["LEDC PWM (D2 Passive Piezo Buzzer)"]
    NVS["NVS Storage (morse_lock namespace + opt. enc.)"]
    CRYPTO["mbedTLS SHA-256 & esp_fill_random TRNG"]
  end

  ESPH --> CTRL
  MAT --> CTRL
  CTRL --> GPIO
  CTRL --> LEDC
  PWM --> NVS
  PWM --> CRYPTO
```

---

## Hardware Pinout & Software Driver Mapping

Pins match [HARDWARE.md](./HARDWARE.md) (Table A) verbatim:

| XIAO Pin | ESP32-C6 GPIO | Connected Hardware | Software Driver & Mode | Electrical / Timing Notes |
| :--- | :---: | :--- | :--- | :--- |
| **`D0`** | `GPIO0` | Gebildet 12mm switch (`Green #1`; `Green #2` → Logic `GND`) | Digital IN, `INPUT_PULLUP`, **active-`LOW`** | `25 ms` debounce; press/release timestamps via `esp_timer_get_time()`. |
| **`D1`** | `GPIO1` | `LR7843` MOSFET `PWM / IN` | Digital OUT, **active-`HIGH`** | **Initialized `LOW` before any network init (fail-secure locked).** Pulsed `HIGH` for `unlock_ms` (`4000 ms` default). |
| **`D2`** | `GPIO2` | 3.3V Passive Piezo Buzzer `+` (via `100 Ω` resistor) | ESP-IDF LEDC PWM (10-bit, 50% duty when active, 0% silent) | Passive piezo requires PWM square wave; static `HIGH` only clicks. |
| **`D3`** | `GPIO21` | Gebildet 12mm Red LED `+` (`Black` → Logic `GND`) | Digital OUT, **active-`HIGH`** | Internal resistor rated 3V–9V; safe directly on `D3`. |

> **Boot Safety Requirement:** Both ESPHome and Matter adapters **must** configure `D1` (`GPIO1`) as an output and drive it `LOW` as the very first hardware operation in `setup()` / `app_main()` so the electromagnetic lock stays bolted throughout boot and commissioning.

---

## System State Machine

```mermaid
stateDiagram-v2
  [*] --> IDLE

  IDLE --> RECEIVING: Button press (D0 LOW, debounced)
  IDLE --> UNLOCKING: Remote HA/Matter Unlock

  RECEIVING --> RECEIVING: Press/release buffered
  RECEIVING --> EVALUATING: Submit timeout (11T, 1.8s-3.0s)
  RECEIVING --> UNLOCKING: Remote HA/Matter Unlock (aborts buffer)

  EVALUATING --> UNLOCKING: 1-token match (reset fail_cnt)
  EVALUATING --> FEEDBACK_OK: 5-token SET valid (NVS commit, reset fail_cnt)
  EVALUATING --> FEEDBACK_NO: Bad code / invalid SET / ? (fail_cnt++)

  UNLOCKING --> IDLE: Auto-relock timer expired (D1 LOW)
  UNLOCKING --> IDLE: Remote HA/Matter Lock command (D1 LOW)

  FEEDBACK_OK --> IDLE: OK pattern + chime finished

  FEEDBACK_NO --> LOCKED_OUT: fail_cnt >= 5 (30 s cooldown + alert)
  FEEDBACK_NO --> IDLE: NO pattern finished (fail_cnt < 5)

  LOCKED_OUT --> LOCKED_OUT: Button press (play NO, do not evaluate)
  LOCKED_OUT --> UNLOCKING: Remote HA/Matter Unlock (resets fail_cnt)
  LOCKED_OUT --> IDLE: 30 s cooldown expired (fail_cnt = 0)
```

### Transition & Edge-Case Rules

- **Remote Unlock Priority:** A remote Home Assistant or Matter `Unlock` command overrides `IDLE`, `RECEIVING` (discards partial taps), and `LOCKED_OUT` (clears the cooldown and resets `fail_cnt = 0`).
- **Remote Lock Command:** Immediately drives `D1 = LOW`, cancels the auto-relock timer, stops the solid LED indicator, and transitions to `IDLE`.
- **Stuck-Button Guard:** Any single button press held longer than **`2000 ms`** is aborted (not classified as a dash), clears the current buffer, and returns to `IDLE` after release so a jammed switch cannot trigger endless false attempts.
- **Lockout Press Handling:** While in `LOCKED_OUT`, Morse input is not buffered or scored; pressing the button simply plays the `"NO"` flash/beep pattern so the user gets immediate feedback without extending the timer indefinitely.
- **No Input During Unlock:** While in `UNLOCKING`, the red LED stays solid and button presses are ignored until the lock returns to `IDLE`.

---

## Core Timing Logic (Hybrid Adaptive WPM Algorithm)

The decoder accepts human Morse tapping across **5–30 WPM** without hard-coding a fixed press duration. Using the standard PARIS timing relation (`WPM = 1200 / T_ms`):

- **Unit duration `T` bounds:** **`40 ms`** (30 WPM) to **`240 ms`** (5 WPM).
- **Initial cold-start baseline:** `T_dot = 120 ms` (10 WPM), `T_dash = 360 ms`, live midpoint threshold `τ_live = 240 ms`.
- **Debounce & stuck-button guard:** Ignore edges/pulses shorter than **`25 ms`**; abort presses longer than **`2000 ms`**.
- **Static symbol buffer:** Fixed array of **`256`** `{press_ms, gap_after_ms}` entries (zero heap allocation; worst-case 12-digit `<12> SET <12> SET <12>` = `180 + 10 = 190` symbols).

### ITU Ratios Used

| Interval | Ratio vs. `T` (`T_dot`) | Purpose |
| :--- | :---: | :--- |
| Dot (`.`) | `1T` | Short press (`< τ`) |
| Dash (`-`) | `3T` | Long press (`≥ τ`) |
| Intra-character gap | `< 2.2T` | Elements within the same letter/digit |
| Character gap | `≥ 2.2T` and `< 6.5T` | Separates letters/digits inside one token |
| Word gap (space) | `≥ 6.5T` | Separates tokens (e.g., around `SET`) |
| Submit timeout | `clamp(11T, 2200 ms, 3200 ms)` | Forgives `1.2–2.0 s` thinking pauses between letters without prematurely submitting |

### Two-Phase Decoding

1. **Phase 1 — Real-Time EMA Tracking & Buffering (During Tapping):**
   - Each debounced press duration `p` and following silence `g` are pushed into the 256-entry ring/linear buffer.
   - Update the running EMA (`α = 0.25`):
     - If `p < τ_live`: `T_dot = (1 - α) * T_dot + α * p`
     - Else: `T_dash = (1 - α) * T_dash + α * p`
   - Clamp `T_dot` to `[40, 240] ms`, enforce `2.0 * T_dot ≤ T_dash ≤ 4.5 * T_dot`, and update `τ_live = 0.5 * (T_dot + T_dash)`.
   - `T_dot` continuously controls the **live submit timeout** `clamp(11 * T_dot, 1800, 3000) ms`.

2. **Phase 2 — Per-Sequence 1D 2-Cluster Refinement (At Submit Timeout):**
   - Inspect all buffered press durations `{p_0, ..., p_{n-1}}` for this single attempt.
   - Compute `p_min = min(p)` and `p_max = max(p)`.
   - **Mixed dots & dashes (`p_max / p_min ≥ 1.8`):** Run a 1D 2-means split (up to 8 iterations, seeded at `c_dot = p_min`, `c_dash = p_max`) to compute `μ_dot`, `μ_dash`, refined threshold `τ_seq = 0.5 * (μ_dot + μ_dash)`, and `T_seq = clamp(μ_dot, 40, 240)`.
   - **All-dot or all-dash sequence (`p_max / p_min < 1.8`, e.g., `EEE`, `555`, `OOO`):** Fall back to the running EMA baseline (`τ_seq = τ_live`, `T_seq = T_dot`).
   - Re-classify every buffered press (`p < τ_seq` → `.`, `p ≥ τ_seq` → `-`) and segment characters (`gap ≥ 2.2 * T_seq`) and words (`gap ≥ 5.5 * T_seq`).
   - Look up each character string in `MorseTable` (`A–Z`, `0–9`); any unrecognized sequence emits `?` (causing evaluation to fail cleanly).
   - **Baseline update:** Only update the persistent EMA (`T_dot`, `T_dash`) with `μ_dot` / `μ_dash` when a sequence is **accepted** (valid unlock or valid `SET`), so random junk tapping cannot skew the stored baseline.

### C++ Pseudocode

```cpp
struct SymbolEvent {
  uint16_t press_ms;
  uint16_t gap_after_ms;
};

DecodedSequence AdaptiveMorseDecoder::finalize_sequence() {
  if (count_ == 0) return {};

  uint16_t p_min = buf_[0].press_ms, p_max = buf_[0].press_ms;
  for (size_t i = 1; i < count_; ++i) {
    p_min = std::min(p_min, buf_[i].press_ms);
    p_max = std::max(p_max, buf_[i].press_ms);
  }

  float t_seq = t_dot_ema_;
  float tau_seq = 0.5f * (t_dot_ema_ + t_dash_ema_);
  bool clustered = (p_min > 0) && (static_cast<float>(p_max) / p_min >= 1.8f);

  if (clustered) {
    float c0 = static_cast<float>(p_min);
    float c1 = static_cast<float>(p_max);
    for (int iter = 0; iter < 8; ++iter) {
      float sum0 = 0, sum1 = 0;
      size_t n0 = 0, n1 = 0;
      float mid = 0.5f * (c0 + c1);
      for (size_t i = 0; i < count_; ++i) {
        if (buf_[i].press_ms < mid) { sum0 += buf_[i].press_ms; ++n0; }
        else                        { sum1 += buf_[i].press_ms; ++n1; }
      }
      if (n0 == 0 || n1 == 0) break;
      float next_c0 = sum0 / n0;
      float next_c1 = sum1 / n1;
      if (std::fabs(next_c0 - c0) < 1.0f && std::fabs(next_c1 - c1) < 1.0f) {
        c0 = next_c0; c1 = next_c1;
        break;
      }
      c0 = next_c0; c1 = next_c1;
    }
    t_seq = std::clamp(c0, 40.0f, 240.0f);
    tau_seq = 0.5f * (c0 + c1);
    last_mu_dot_ = c0;
    last_mu_dash_ = c1;
    last_clustered_ = true;
  }

  // Classify presses and segment chars (>= 2.2T) / words (>= 5.5T)
  DecodedSequence out{};
  out.wpm = 1200.0f / t_seq;
  char glyph[8] = {};
  size_t glen = 0;

  for (size_t i = 0; i < count_; ++i) {
    if (glen < sizeof(glyph) - 1) {
      glyph[glen++] = (buf_[i].press_ms < tau_seq) ? '.' : '-';
    }
    bool is_last = (i + 1 == count_);
    uint16_t gap = is_last ? UINT16_MAX : buf_[i].gap_after_ms;

    if (gap >= 2.2f * t_seq) {
      glyph[glen] = '\0';
      out.append_char(morse_table_lookup(glyph)); // '?' if unknown
      glen = 0;
      if (!is_last && gap >= 5.5f * t_seq) {
        out.end_word();
      }
    }
  }
  count_ = 0;
  return out;
}
```

---

## Command Grammar, Password Security & NVS Storage

### Password Rules

- **Allowed characters:** Uppercase alphanumeric `A–Z` and `0–9` (single word, no spaces).
- **Length:** **`3` to `12` characters** inclusive.
- **Reserved keyword:** **`SET`** (`... . -`) cannot be used as a password.

### Morse Command Grammar

| Token Count | Pattern | Behavior |
| :---: | :--- | :--- |
| **Unlock attempt (no double `SET`)** | `<Attempt>` *(or split tokens like `O WL`)* | Reject if any `?` present. Join all tokens (e.g., `O` + `WL` → `OWL`) up to 12 chars and verify in constant time against NVS hash. Match → `UNLOCKING` (`fail_cnt = 0`); mismatch → `FEEDBACK_NO` (`fail_cnt++`). |
| **Password change (2 standalone `SET` tokens)** | `<Current> SET <New1> SET <New2>` *(extra pauses inside segments allowed)* | 1. Verify no `?` in any token.<br>2. Join tokens before the first `SET` (`<Current>`), between both `SET`s (`<New1>`), and after the second `SET` (`<New2>`).<br>3. Verify `<Current>` against NVS hash (constant time).<br>4. Verify `<New1> == <New2>`, length 3–12, alphanumeric only, `<New1> != "SET"`.<br>5. Generate fresh **16-byte TRNG salt** (`esp_fill_random`), compute **`PBKDF2-HMAC-SHA256`** (`10,000` iterations via mbedTLS), commit atomically to NVS, reset `fail_cnt = 0`, transition to `FEEDBACK_OK`. |

> **Example Password Change:** If the current password is `OWL` and the new password is `FOX`:
> `OWL` *(word gap)* `SET` *(word gap)* `FOX` *(word gap)* `SET` *(word gap)* `FOX` → *(submit timeout)* → flashes/beeps `"OK"`.

### Build-Time Secret Hashing Pipeline (No Plaintext on Flash)

Plaintext passwords are **never** compiled into the firmware image or committed to Git:

1. Developer puts `MORSE_INITIAL_PASSWORD` in a **gitignored** local file:
   - ESPHome: `builds/esphome/secrets.yaml` (alongside Wi-Fi / API / OTA keys)
   - Matter: `builds/matter/secrets.env`
2. Before compiling, **`tools/hash_secret.py`** validates the password rules, generates a random 16-byte salt, computes `PBKDF2-HMAC-SHA256(password, salt, 10000, dklen=32)`, and writes a **gitignored** header `default_secret.h`:
   ```cpp
   // Auto-generated by tools/hash_secret.py — DO NOT COMMIT
   #pragma once
   #include <cstdint>
   inline constexpr uint8_t DEFAULT_PW_SALT[16] = { /* 16 bytes */ };
   inline constexpr uint8_t DEFAULT_PW_HASH[32] = { /* 32 bytes */ };
   ```
3. On **first boot** (when NVS key `pw_hash` does not exist), `PasswordManager` seeds NVS with `DEFAULT_PW_SALT` and `DEFAULT_PW_HASH`. Any subsequent Morse password change overwrites NVS and persists across reboots and OTA updates.

### NVS Schema (`morse_lock` Namespace)

| NVS Key | Type | Size / Default | Description |
| :--- | :---: | :---: | :--- |
| `pw_ver` | `u8` | `1` | Schema version (allows future migrations) |
| `pw_salt` | `blob` | `16 bytes` | Per-password random salt |
| `pw_hash` | `blob` | `32 bytes` | `PBKDF2-HMAC-SHA256` derived key (10,000 iterations) |
| `unlock_ms` | `u32` | `4000` (clamped `2000–10000`) | Timed unlock pulse duration in milliseconds |
| `fail_cnt` | `u8` | `0` | Consecutive failed Morse attempts (persists across reboots to deter power-cycle brute forcing) |

> **Constant-Time Verification:** Password digests are compared with a fixed-length XOR accumulator (never `memcmp` early-exit).

### Optional NVS Encryption & Forgotten-Password Recovery

- **Hardened Build (Optional):** Enable `CONFIG_NVS_ENCRYPTION=y` (and `CONFIG_SECURE_FLASH_ENC_ENABLED=y` if encrypting flash via eFuses) alongside the `nvs_keys` partition in `partitions_4mb_matter.csv` (or equivalent ESPHome ESP-IDF `sdkconfig_options`) so NVS blobs cannot be read with a raw SPI flash dump.
- **Forgotten-Password Recovery:** There is **no physical reset button**. To recover a forgotten password, connect via USB-C and erase NVS (which restores the build-time `default_secret.h` hash on next boot), or erase and reflash:
  ```bash
  # ESP-IDF / Matter build
  parttool.py --port <PORT> erase_partition --partition-name nvs
  # Or full chip erase + reflash
  idf.py -p <PORT> erase-flash flash
  ```
  ```bash
  # ESPHome build (via esptool)
  esptool.py --port <PORT> erase_flash
  esphome run builds/esphome/morse_lock.yaml
  ```

---

## Synchronized Audio & Visual Feedback Specification

Both the **Red LED (`D3` / `GPIO21`)** and **3.3V Passive Piezo Buzzer (`D2` / `GPIO2`, LEDC PWM)** are driven together by `FeedbackPlayer::tick(uint32_t now_ms)` using **non-blocking** step tables (zero `delay()` calls, keeping Wi-Fi/Thread/Watchdog tasks responsive).

| Event / State | Red LED (`D3`) | Passive Piezo Buzzer (`D2` PWM) | Exact Pattern & Timing |
| :--- | :--- | :--- | :--- |
| **Live Button Tap** | ON while `D0 == LOW` | **`700 Hz`** sidetone while pressed | Mirrors user input directly in real time. |
| **Bad Code / Mismatch / Lockout Press (`"NO"`)** | Synchronized flash | **`350 Hz`** buzz | Plays **`-. ---`** at `100 ms` unit (12 WPM):<br>`-` (`300 ms`) · gap (`100 ms`) · `.` (`100 ms`) · char gap (`300 ms`) · `-` (`300 ms`) · gap (`100 ms`) · `-` (`300 ms`) · gap (`100 ms`) · `-` (`300 ms`). |
| **Unlock Success** | Solid ON for full `unlock_ms` (`4 s` default) | Ascending 3-note chime | `523 Hz` (`80 ms`) → `659 Hz` (`80 ms`) → `784 Hz` (`160 ms`); LED remains solid until auto-relock or remote Lock. |
| **Password Changed (`"OK"`)** | Synchronized flash | **`880 Hz`** tone | Plays **`--- -.-`** at `100 ms` unit:<br>`-` (`300 ms`) · gap (`100 ms`) · `-` (`300 ms`) · gap (`100 ms`) · `-` (`300 ms`) · char gap (`300 ms`) · `-` (`300 ms`) · gap (`100 ms`) · `.` (`100 ms`) · gap (`100 ms`) · `-` (`300 ms`) · gap (`200 ms`) · confirmation chime (`659 Hz` `80 ms` → `988 Hz` `140 ms`). |
| **Lockout Active (Idle)** | Off *(flashes `"NO"` if pressed)* | Silent *(beeps `"NO"` if pressed)* | `30 s` cooldown; HA/Matter lockout alert active. |

---

## Shared C++ Core (`morse_core`) Interfaces

`morse_core` is pure **C++17** with zero dependency on ESPHome or `esp-matter`, allowing complete host-side unit testing.

```cpp
// core/morse_core/include/morse_core/hal_interfaces.hpp
#pragma once
#include <cstdint>
#include <cstddef>

namespace morse_core {

enum class LockEventType : uint8_t {
  kMorseUnlock,
  kRemoteUnlock,
  kRelocked,
  kFailedAttempt,
  kPasswordChanged,
  kLockoutTriggered,
  kLockoutCleared,
};

struct LockEvent {
  LockEventType type;
  uint8_t fail_count;
  float last_wpm;
};

class IPlatformHal {
 public:
  virtual ~IPlatformHal() = default;
  virtual uint32_t now_ms() const = 0;
  virtual bool is_button_pressed() const = 0;     // true when D0 == LOW
  virtual void set_lock_energized(bool on) = 0;   // D1 HIGH = unlocked
  virtual void set_led(bool on) = 0;              // D3 HIGH = ON
  virtual void set_buzzer_hz(uint16_t hz) = 0;    // D2 LEDC PWM (0 = off)
  virtual void fill_random(uint8_t* dst, size_t len) = 0;
  virtual void on_event(const LockEvent& ev) = 0; // HA / Matter adapter hook
};

class IPasswordStore {
 public:
  virtual ~IPasswordStore() = default;
  virtual bool load_credentials(uint8_t salt[16], uint8_t hash[32]) = 0;
  virtual bool save_credentials(const uint8_t salt[16], const uint8_t hash[32]) = 0;
  virtual uint32_t load_unlock_ms(uint32_t fallback_ms) = 0;
  virtual bool save_unlock_ms(uint32_t unlock_ms) = 0;
  virtual uint8_t load_fail_count() = 0;
  virtual bool save_fail_count(uint8_t count) = 0;
};

}  // namespace morse_core
```

```cpp
// Key component signatures (core/morse_core/include/morse_core/)
class AdaptiveMorseDecoder {
 public:
  static constexpr size_t kMaxSymbols = 256;
  static constexpr uint16_t kMinDotMs = 40;
  static constexpr uint16_t kMaxDotMs = 240;
  static constexpr uint16_t kDebounceMs = 25;
  static constexpr uint16_t kStuckPressMs = 2000;

  void reset_buffer();
  void on_press_release(uint16_t press_ms, uint16_t gap_before_ms);
  uint32_t submit_timeout_ms() const;           // clamp(11 * T_dot, 2200, 3200)
  DecodedSequence finalize_sequence();          // Hybrid EMA + 1D 2-cluster split
  void commit_accepted_speed();                 // Updates persistent EMA baseline
  float current_wpm() const;
};

class PasswordManager {
 public:
  PasswordManager(IPasswordStore& store, IPlatformHal& hal);
  bool ensure_initialized(const uint8_t default_salt[16],
                          const uint8_t default_hash[32]);
  bool is_valid_password(std::string_view candidate) const; // 3-12, A-Z/0-9, != "SET"
  bool verify(std::string_view attempt) const;              // Constant-time PBKDF2
  bool update(std::string_view current,
              std::string_view next1,
              std::string_view next2);                      // Fresh salt + atomic save
};

class FeedbackPlayer {
 public:
  void play_no();
  void play_ok();
  void play_unlock_chime();
  void stop();
  bool is_active() const;
  void tick(uint32_t now_ms, IPlatformHal& hal);
};

class LockController {
 public:
  static constexpr uint8_t kMaxFailedAttempts = 5;
  static constexpr uint32_t kLockoutMs = 30000;

  LockController(IPlatformHal& hal, IPasswordStore& store);
  void begin(const uint8_t default_salt[16], const uint8_t default_hash[32]);
  void tick();                                  // Non-blocking poll (every 1-5 ms)
  void remote_unlock();
  void remote_lock();
  void set_unlock_duration_ms(uint32_t ms);     // Clamped 2000-10000, saved to NVS
  bool is_unlocked() const;
  bool is_locked_out() const;
};
```

---

## Build Target 1: ESPHome (`esp-idf` External Component)

ESPHome runs natively on **ESP-IDF** for the XIAO ESP32-C6, compiling `morse_core` directly inside a custom external component (`components/morse_lock`).

### Exposed Home Assistant Entities

| Entity Type | Name | Range / States | Purpose |
| :--- | :--- | :--- | :--- |
| `lock` | **Morse Code Lock** | `LOCKED` / `UNLOCKED` | Remote Unlock/Lock commands + live state + auto-relock after `unlock_ms` |
| `number` | **Unlock Pulse Duration** | `2` – `10` s (default `4` s) | Updates `unlock_ms` in NVS |
| `binary_sensor` | **Brute-Force Lockout Active** | `ON` / `OFF` | `ON` during the 30 s cooldown |
| `sensor` | **Consecutive Failed Attempts** | `0` – `5` | Resets on successful unlock or cooldown expiry |
| `sensor` | **Last Decoded WPM** | `5` – `30` WPM | Updated after each submitted Morse attempt |
| `event` | **Lock Activity** | `morse_unlock`, `remote_unlock`, `failed_attempt`, `password_changed`, `lockout_triggered` | Automations & security logging |

### Example `builds/esphome/morse_lock.yaml`

```yaml
esphome:
  name: morse-code-lock
  friendly_name: Morse Code Lock

esp32:
  board: seeed_xiao_esp32c6
  variant: esp32c6
  framework:
    type: esp-idf
    # Uncomment for optional NVS encryption:
    # sdkconfig_options:
    #   CONFIG_NVS_ENCRYPTION: y

external_components:
  - source:
      type: local
      path: components

wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password

api:
  encryption:
    key: !secret api_encryption_key

ota:
  - platform: esphome
    password: !secret ota_password

logger:
  level: INFO

morse_lock:
  button_pin: GPIO0     # D0 (INPUT_PULLUP, active LOW)
  lock_pin: GPIO1       # D1 (LR7843 MOSFET, active HIGH)
  buzzer_pin: GPIO2     # D2 (LEDC PWM via 100 Ohm)
  led_pin: GPIO21       # D3 (Gebildet red LED, active HIGH)
  default_unlock_seconds: 4
```

### Example `builds/esphome/secrets.yaml.example` (gitignored when copied to `secrets.yaml`)

```yaml
wifi_ssid: "YOUR_WIFI_SSID"
wifi_password: "YOUR_WIFI_PASSWORD"
api_encryption_key: "BASE64_32_BYTE_KEY"
ota_password: "STRONG_OTA_PASSWORD"
morse_initial_password: "OWL"   # Validated & hashed by tools/hash_secret.py
```

### Build & Flash Workflow

```bash
# 1. Generate salted PBKDF2 hash header (never commits plaintext)
python3 tools/hash_secret.py \
  --esphome-secrets builds/esphome/secrets.yaml \
  --out builds/esphome/components/morse_lock/default_secret.h

# 2. Build, flash, and monitor over USB-C
esphome run builds/esphome/morse_lock.yaml
```

---

## Build Target 2: Matter (`esp-matter` ESP-IDF App)

The Matter build exposes a standard **Matter Door Lock (`0x000A`)** node using Espressif's **`esp-matter`** SDK and links the exact same `core/morse_core` CMake component.

### Endpoint & Cluster Mapping

| Matter Item | ID | Mapping to `morse_core` |
| :--- | :---: | :--- |
| **Endpoint 1 Device Type** | `0x000A` | Door Lock |
| **Cluster: Door Lock** | `0x0101` | Primary lock server cluster |
| `LockState` attribute | `0x0000` | Mirrors `is_unlocked()` (`1` = Locked, `2` = Unlocked) |
| `LockDoor` / `UnlockDoor` commands | `0x00` / `0x01` | Invokes `remote_lock()` / `remote_unlock()` |
| `AutoRelockTime` attribute | `0x0023` | Bound in seconds to `unlock_ms` (`2–10 s`, persisted in NVS) |
| `WrongCodeEntryLimit` attribute | `0x0030` | Fixed to `5` (`kMaxFailedAttempts`) |
| `UserCodeTemporaryDisableTime` | `0x0031` | Fixed to `30` s (`kLockoutMs / 1000`) |
| `LockOperation` event | `0x0001` | Emitted on Morse unlock, remote unlock, and auto-relock |
| `LockAlarm` event | `0x0000` | Emitted on `kLockoutTriggered` (`AlarmCode::kWrongCodeEntryLimit`) |

### Transport Selection (`Wi-Fi` vs. `Thread`)

Select the Matter network transport at build time with the corresponding `sdkconfig` preset:

| Transport | Preset File | Hardware Radio | Controller Requirements |
| :--- | :--- | :--- | :--- |
| **Matter-over-Wi-Fi** | `sdkconfig.wifi` | 2.4 GHz Wi-Fi 6 + BLE (commissioning) | Standard home Wi-Fi router + Matter controller (Home Assistant, Apple Home, Google Home) |
| **Matter-over-Thread** | `sdkconfig.thread` | IEEE 802.15.4 OpenThread + BLE (commissioning) | Thread Border Router (e.g., Home Assistant Connect ZBT-1/OTBR, Apple HomePod mini, Google Nest Hub) |

> **Task Separation:** `LockController::tick()` runs inside a dedicated FreeRTOS task pinned to a `2 ms` cadence (`vTaskDelay`), while Matter cluster updates and event emissions are marshaled onto the CHIP lock (`chip::DeviceLayer::PlatformMgr().LockChipStack()`).

### 4 MB Flash Partition Table (`builds/matter/partitions_4mb_matter.csv`)

Matter binaries with BLE + crypto + IPv6 frequently exceed 2 MB, so the 4 MB flash layout allocates **3.25 MB (`0x340000`)** to the application partition:

```csv
# Name,    Type, SubType, Offset,   Size,     Flags
nvs,       data, nvs,     0x9000,   0xC000,
nvs_keys,  data, nvs_keys,0x15000,  0x1000,
phy_init,  data, phy,     0x16000,  0x1000,
fctry,     data, nvs,     0x17000,  0x6000,
factory,   app,  factory, 0x20000,  0x340000,
```

### Build, Flash & Commission Workflow

```bash
# 1. Generate salted PBKDF2 hash header from gitignored secrets.env
python3 tools/hash_secret.py \
  --env builds/matter/secrets.env \
  --out builds/matter/main/default_secret.h

# 2. Target ESP32-C6
cd builds/matter
idf.py set-target esp32c6

# 3A. Build & flash Matter-over-Wi-Fi
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.wifi" build
idf.py -p <PORT> flash monitor

# 3B. OR build & flash Matter-over-Thread (802.15.4)
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.thread" build
idf.py -p <PORT> flash monitor
```

On first boot, serial logs print the **Matter BLE onboarding QR code URL and manual pairing code** for commissioning into Home Assistant, Apple Home, Google Home, or SmartThings.

---

## Verification & Testing Plan

### Host-Side Unit Tests (`tests/`, No Hardware Required)

Build and run with standard CMake / CTest (`cmake -S tests -B build/tests && cmake --build build/tests && ctest --test-dir build/tests --output-on-failure`):

- **ITU Morse Table:** Exhaustive check of `A–Z`, `0–9`, and unknown symbols returning `?`.
- **Hybrid Adaptive WPM Decoder:**
  - Clean synthetic taps at **6 WPM**, **12 WPM**, and **25 WPM**.
  - Mid-session speed change (slow user immediately followed by fast user).
  - All-dot (`EEE`, `555`) and all-dash (`OOO`, `TTT`) fallback to EMA baseline.
  - Jittered human timing (`±25%` random variance on presses and gaps).
  - Debounce rejection (`< 25 ms`) and stuck-button abort (`> 2000 ms`).
  - Worst-case 12-char password change (`190` symbols) fitting inside the `256`-symbol buffer with zero overflow.
- **Password Manager & Crypto:**
  - Valid/invalid password rules (length `2`, `3`, `12`, `13`, punctuation, `"SET"` rejected).
  - `<Current> SET <New1> SET <New2>` valid update, wrong `<Current>`, mismatched `<New1>`/`<New2>`, wrong token count (`2`, `3`, `4`, `6`).
  - `PBKDF2-HMAC-SHA256` known-vector check and constant-time comparison.
- **Lock Controller State Machine:**
  - Timed auto-relock (`4 s` default, `2–10 s` configured).
  - Exact `"NO"` (`-. ---`, `350 Hz`) and `"OK"` (`--- -.-`, `880 Hz`) LED + buzzer step tables.
  - 5 consecutive failures → `LOCKED_OUT` for `30 s`, press during lockout plays `"NO"` without advancing counter, remote unlock clears lockout.
  - `fail_cnt` persists across simulated reboot.

### On-Hardware Verification Checklist (Run for Both ESPHome & Matter)

- [ ] **Boot safety:** Confirm `D1` stays `LOW` (lock bolted) from power-on through full Wi-Fi/Thread/BLE startup.
- [ ] **Tap sidetone & LED:** Pressing `D0` lights the red LED (`D3`) and emits a clean `700 Hz` tone on `D2`.
- [ ] **Valid Morse unlock:** Tap initial password → ascending chime, solid LED, bolt retracts for `4 s`, then cleanly relocks.
- [ ] **Bad code feedback:** Tap wrong password → LED and buzzer flash/beep **`"NO"` (`-. ---`) at `350 Hz`**; HA/Matter logs `failed_attempt`.
- [ ] **Adaptive WPM:** Unlock slowly (~7 WPM), then quickly (~20 WPM) without changing config.
- [ ] **In-band password change:** Tap `<Current> SET <New> SET <New>` → flashes/beeps **`"OK"` (`--- -.-`)**. Power-cycle the board and verify `<New>` unlocks while `<Current>` returns `"NO"`.
- [ ] **Brute-force cooldown:** Enter 5 wrong codes → verify 30 s lockout (`"NO"` on tap, HA/Matter alert fired). Confirm remote Unlock clears lockout.
- [ ] **Remote Lock/Unlock:** Trigger Unlock and early Lock from Home Assistant (ESPHome) or Matter controller (Wi-Fi / Thread); verify auto-relock timer respects configured duration.
- [ ] **USB-C recovery:** Erase NVS via USB-C and reboot → verify build-time default password works again.
