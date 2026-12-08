/**
 * @file config.h
 * @brief NLD 6 — Pin definitions and hardware parameters
 * @repository https://github.com/allyxzs/nld-6
 * @based_on https://github.com/allyxzs/nld-lathe-spindle-counter (NLD v1)
 */

#ifndef NLD6_CONFIG_H
#define NLD6_CONFIG_H

// ============================================================================
// GPIO PIN DEFINITIONS (ESP32 WROOM-32 DevKit V1)
// ============================================================================
#define PIN_HALL_A          27    // A3144 Hall A (primário) — FALLING ISR, conta giros
#define PIN_HALL_B          32    // A3144 Hall B (quadratura, 90°) — lido na borda de A p/ direção
#define PIN_RED_PULSE_LED   25    // High-Power Red Strobe Indicator LED
#define PIN_RESET_BUTTON    26    // Tactile Pushbutton to Reset Turn Counter (Active LOW)
#define PIN_BUZZER          33    // Active Buzzer 5V (meta atingida / bateria baixa)
#define PIN_BATTERY_ADC     34    // 18650 Battery Voltage Divider Monitor (ADC1_CH6)
#define PIN_I2C_SDA         21    // HD44780 16x2 LCD I2C Data
#define PIN_I2C_SCL         22    // HD44780 16x2 LCD I2C Clock

// ============================================================================
// LCD DISPLAY CONFIGURATION
// ============================================================================
#define LCD_I2C_ADDR        0x27  // Standard PCF8574 I2C address (use 0x3F if alternate)
#define LCD_COLS            16
#define LCD_ROWS            2

// ============================================================================
// SPINDLE / SENSOR CALIBRATION
// ============================================================================
// Magnets mounted on the chuck (1, 2 or 4). RPM = 60e6 / (deltaUs * PULSES_PER_REV)
#define PULSES_PER_REV      1

// Minimum microseconds between magnetic pulses (5,000 us = up to 12,000 RPM ceiling)
// Filters high-frequency electrical switching noise from lathe spindle motors
#define ISR_DEBOUNCE_US     5000UL

// Timeout in milliseconds to reset RPM to 0 when lathe chuck stops spinning
#define SPINDLE_TIMEOUT_MS  2500UL

// LCD refresh rate in milliseconds (10 Hz smooth human-readable update)
#define LCD_UPDATE_RATE_MS  100UL

// Adaptive Red Pulse Strobe Duration bounds (ms)
#define PULSE_MIN_MS        28UL  // Crisp strobe separation at high RPM (240-300+ RPM)
#define PULSE_MAX_MS        90UL  // Full bright flash at low RPM (10-60 RPM)

// ============================================================================
// TARGET MODE — coil winding / threading (0 = disabled)
// ============================================================================
#define TARGET_TURNS_DEFAULT 0UL  // Set e.g. 500 to stop at 500 turns (buzzer + META!)

// ============================================================================
// BATTERY MONITOR (18650 Li-Ion, 100k/100k divider, 3.3V ref)
// ============================================================================
#define BATTERY_FULL_V      4.20f // 100%
#define BATTERY_EMPTY_V     3.00f // 0%
#define BATTERY_LOW_V       3.40f // Low-battery warning threshold

// ============================================================================
// WI-FI TELEMETRY (Access Point mode — no router needed)
// ============================================================================
#define WIFI_AP_SSID        "NLD-6"
#define WIFI_AP_PASS        "nld123456"
#define TELEMETRY_PORT      80
#define TELEMETRY_POLL_MS   200UL // Dashboard polls /api/telemetry at 5 Hz

// ============================================================================
// PERSISTENCE (ESP32 NVS / Preferences)
// ============================================================================
#define NVS_NAMESPACE       "nld6"
#define NVS_KEY_TOTAL       "total"   // Lifetime net turns (int32)
#define NVS_KEY_CW          "cw"      // Lifetime clockwise turns (uint32)
#define NVS_KEY_CCW         "ccw"     // Lifetime counter-clockwise turns (uint32)
#define NVS_SAVE_EVERY      100UL     // Save to flash every N net turns

#endif // NLD6_CONFIG_H
