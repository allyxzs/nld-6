# NLD 6 Hardware Wiring & Schematic Guide

**Repository:** [https://github.com/allyxzs/nld-6](https://github.com/allyxzs/nld-6)  
**Based on:** [NLD v1 wiring guide](https://github.com/allyxzs/nld-lathe-spindle-counter/blob/main/hardware/WIRING_GUIDE.md)

---

## 1. Complete Pinout Mapping (ESP32 DevKit V1)

| Peripheral / Module | Module Pin | ESP32 Pin | Wire Color (Standard) | Electrical Notes |
| :--- | :--- | :--- | :--- | :--- |
| **A3144 Hall Sensor A** | `VCC` (Pin 1) | `3V3` or `5V` | Red | Accepts 4.5V–24V (use 10k pull-up to 3.3V on OUT) |
| **A3144 Hall Sensor A** | `GND` (Pin 2) | `GND` | Black | Common ground with shielded cable drain wire |
| **A3144 Hall Sensor A** | `OUT` (Pin 3) | `GPIO 27` | Yellow | Open-collector output; 10kΩ pull-up resistor to `3V3` — **FALLING ISR** |
| **A3144 Hall Sensor B** ✨ | `VCC` (Pin 1) | `3V3` or `5V` | Red | Same supply as sensor A |
| **A3144 Hall Sensor B** ✨ | `GND` (Pin 2) | `GND` | Black | Common ground |
| **A3144 Hall Sensor B** ✨ | `OUT` (Pin 3) | `GPIO 32` | Orange | 10kΩ pull-up to `3V3`; read at Hall A edge for **direction (quadrature)** |
| **16x2 LCD (I2C)** | `VCC` | `5V (VIN)` | Red | Requires 5V for crisp contrast on blue backlight |
| **16x2 LCD (I2C)** | `GND` | `GND` | Black | Common ground |
| **16x2 LCD (I2C)** | `SDA` | `GPIO 21` | Blue / Green | I2C Data line (built-in 4.7kΩ pull-up on backpack) |
| **16x2 LCD (I2C)** | `SCL` | `GPIO 22` | White / Yellow | I2C Clock line |
| **High-Power Red LED** | `Anode (+)` | `GPIO 25` | Red | Connect via `220Ω` current-limiting resistor |
| **High-Power Red LED** | `Cathode (-)` | `GND` | Black | Common ground |
| **Active Buzzer** ✨ | `+` | `GPIO 33` | Violet | 5V active buzzer, driven HIGH by ESP32 |
| **Active Buzzer** ✨ | `-` | `GND` | Black | Common ground |
| **Reset Pushbutton** | `Terminal A` | `GPIO 26` | Orange | Configured as `INPUT_PULLUP` (triggers on `LOW`) |
| **Reset Pushbutton** | `Terminal B` | `GND` | Black | Common ground |
| **18650 Battery Pack** | `5V Boost OUT+`| `VIN (5V)` | Red | Via SPST Master Power Switch |
| **18650 Battery Pack** | `5V Boost OUT-`| `GND` | Black | Common ground |
| **Battery Monitor** | Divider midpoint | `GPIO 34` | Grey | 100k/100k divider (ADC1_CH6), 3.0V–4.2V range |

✨ = novo no NLD 6.

---

## 2. ASCII Wiring Diagram

```text
                       +-----------------------------------------+
                       |         18650 LI-ION BATTERY (3.7V)     |
                       +-------------------+---------------------+
                                           |
                                           v
                       +-----------------------------------------+
                       |   TP4056 CHARGER + 5V BOOST CONVERTER   |
                       +--------+-------------------------+------+
                                | +5V                     | GND
                                v                         v
  +-----------------------------+-------------------------+------+
  |                         VIN (5V)                     GND     |
  |                                                              |
  |                    ESP32 DEVKIT V1 (ESP-WROOM-32)            |
  |                                                              |
  |  GPIO 27 (ISR A)  GPIO 32 (B)  GPIO 25 (LED)  GPIO 33 (BUZ)  |
  +------+---------------+---------------+------------+----------+
         |               |               |            |
         |               |        +------+            | [BUZZER]
         |               |        | [220R]            v
         |               |        v                (BUZZER)
         |               |    (RED LED)
         |               |        |
         |               |       GND
         |               |
         +<--[10k]-- 3.3V     (Shielded 6-Wire Cable Harness)
         |               |
         |               +<--[10k]-- 3.3V
         v               v
  +------+---------------+------+
  |  OUT-A   VCC(5V)   OUT-B   |  <-- Dual Hall bracket (90° apart)
  |   A3144 HALL A  A3144 HALL B|      or 45° apart with 2 magnets
  +-----------------------------+
         :               :
         :  ~ 2.5 mm Air Gap (Non-Contact)
         :
  +-----------------------------+
  |  [ N52 NEODYMIUM MAGNET(S) ]|  <-- 1, 2 or 4 magnets on chuck rim
  +-----------------------------+
```

---

## 3. Mechanical Installation & Air Gap Calibration

1. **Magnet Polarity Orientation:** The A3144 unipolar Hall switch triggers when the **South (S)** pole of the N52 magnet faces the branded flat face of the TO-92 package (or the **North (N)** pole faces the back side). Test orientation before final epoxy or collar tightening.
2. **Air Gap Adjustment (2.0 mm to 3.0 mm):** Mount the stationary sensor bracket onto the lathe headstock. Adjust the vertical rod so the sensor tip clears the rotating magnet by **2.5 mm**.
3. **Quadrature Spacing (NEW IN v6):** Sensor B must be offset from sensor A by **90°** around the chuck when using 1 magnet — or **45°** when using 2 magnets mounted 180° apart (the phase shift is what matters, not the absolute angle). The new `nld_dual_hall_bracket.stl` holds both sensors at 45° for a 2-magnet setup on a Ø125 mm chuck; drill the Ø4 mm mounting holes after printing.
4. **Direction Check:** Spin the chuck clockwise — the LCD shows `>` and the dashboard shows CW. If it shows `<`, swap the A/B sensor wires (or flip the bracket 180°).
5. **High-Speed Shielding:** Keep the 6-wire sensor cable away from VFD (Variable Frequency Drive) motor leads to prevent electromagnetic interference.
