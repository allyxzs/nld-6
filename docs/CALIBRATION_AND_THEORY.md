# NLD 6 Technical Architecture & High-Speed Calibration

**Repository:** [https://github.com/allyxzs/nld-6](https://github.com/allyxzs/nld-6)  
**Based on:** [NLD v1 — CALIBRATION_AND_THEORY.md](https://github.com/allyxzs/nld-lathe-spindle-counter/blob/main/docs/CALIBRATION_AND_THEORY.md)

---

## 1. Why Hardware Interrupts (`IRAM_ATTR`) Matter on Metal Lathes

Conventional hobbyist tachometers poll `digitalRead()` inside the main `loop()`. When driving an I2C character LCD (`LiquidCrystal_I2C`), each screen refresh takes **12 ms to 25 ms** over the 100 kHz I2C bus.

At **240 RPM** (4 revolutions/second), the N52 magnet passes the 8 mm sensing window in less than **4 milliseconds**. A software polling loop blocked by an I2C LCD transaction completely misses the magnet pass, leading to dropped counts and erratic RPM readings.

### The NLD Solution:
- **Zero-Latency Hardware ISR:** By attaching a falling-edge interrupt (`attachInterrupt(..., FALLING)`) stored in internal instruction RAM (`IRAM_ATTR`), the ESP32 preempts any ongoing I2C transaction and captures the exact microsecond timestamp (`esp_timer_get_time()`) in **< 2 microseconds**.
- **Critical Section Spinlocks (`portMUX_TYPE`):** Guarantees atomic 64-bit timestamp transfers between the ISR and main loop without race conditions.

---

## 2. Adaptive Red Pulse Strobe Algorithm

If the visual indicator LED uses a fixed `150 ms` turn-on delay, at speeds above **200 RPM** (period $\le 300\text{ ms}$) the LED stays illuminated for more than half the cycle, blurring into a continuous glow.

The NLD firmware dynamically scales the red pulse duration $T_{\text{pulse}}$ as a function of the measured revolution period $T_{\text{rev}}$:

$$T_{\text{pulse}} = \text{clamp}\left(0.28 \times T_{\text{rev}},\; 28\text{ ms},\; 90\text{ ms}\right)$$

| Spindle Speed (RPM) | Revolution Period ($T_{\text{rev}}$) | Adaptive Red Pulse Width ($T_{\text{pulse}}$) | Duty Cycle | Visual Appearance |
| :---: | :---: | :---: | :---: | :---: |
| **30 RPM** | 2000 ms | 90 ms | 4.5% | Full bright flash |
| **60 RPM** | 1000 ms | 90 ms | 9.0% | Crisp 1 Hz strobe |
| **120 RPM** | 500 ms | 90 ms | 18.0% | Sharp 2 Hz strobe |
| **240 RPM** | 250 ms | 70 ms | 28.0% | Distinct high-speed pulse |
| **300 RPM** | 200 ms | 56 ms | 28.0% | Zero blur, clean separation |
| **600 RPM** | 100 ms | 28 ms | 28.0% | Ultra-crisp micro-strobe |

---

## 3. NEW IN v6 — Direction Detection by Quadrature (2 Hall Sensors)

The v6 firmware reads **two** A3144 sensors: Hall A (primary, GPIO 27, FALLING interrupt) and Hall B (GPIO 32), mounted with a quarter-period phase offset.

On every falling edge of Hall A, the ISR samples the level of Hall B:

| Hall B level at Hall A falling edge | Direction |
| :---: | :--- |
| HIGH (3.3V) | **CW** — clockwise / horário (+1 turn) |
| LOW (0V) | **CCW** — counter-clockwise / anti-horário (−1 turn) |

The phase offset is what matters, not the absolute angle:

| Magnets on chuck | Angular spacing between magnets | Sensor A ↔ B spacing for quadrature |
| :---: | :---: | :---: |
| 1 | 360° | **90°** |
| 2 | 180° | **45°** |
| 4 | 90° | **22.5°** |

The net turn counter (`turns_net`) goes up on CW passes and down on CCW passes, so reversing the lathe mid-job no longer inflates the count. Separate lifetime counters (`turns_cw`, `turns_ccw`) are kept for diagnostics.

## 4. NEW IN v6 — Multi-Magnet RPM

With `PULSES_PER_REV` magnets, each revolution produces that many Hall A pulses, so:

$$\text{RPM} = \frac{60 \times 10^6}{\Delta t_{\mu s} \times \text{PULSES\_PER\_REV}}$$

More magnets = finer time resolution at low RPM (the period between pulses shrinks), at the cost of a lower maximum RPM before the 5 ms ISR debounce starts filtering real pulses (12,000 RPM with 1 magnet, 6,000 RPM with 2, 3,000 RPM with 4 — far above any lathe spindle).

## 5. NEW IN v6 — Target Mode (Coil Winding / Threading)

Set `TARGET_TURNS` (or `GET /api/target?turns=N`): when `turns_net >= target`, the firmware fires a 3-beep fanfare on the buzzer, holds the red strobe on, and shows `META!` on the LCD. The session can be reset with the pushbutton (or `POST /api/reset`).

## 6. NEW IN v6 — Battery Curve

The 18650 voltage is read on GPIO 34 through a 100k/100k divider and mapped linearly:

| Voltage | Charge |
| :---: | :---: |
| 4.20 V | 100% |
| 3.70 V | ~58% (nominal) |
| 3.40 V | ~33% — low-battery warning threshold |
| 3.00 V | 0% |

Below 20% the buzzer double-beeps once and the LCD shows `BAT!`.

## 7. NEW IN v6 — Persistence (NVS)

Lifetime counters are stored in ESP32 NVS (`Preferences`, namespace `nld6`) and saved every 100 net turns (and every 30 s if dirty), so a power cut mid-job does not lose the count. The reset button zeroes the counters **and** the saved values — it is a deliberate operator action, not an accident.
