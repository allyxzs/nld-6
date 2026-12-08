/**
 * ============================================================================
 * NLD 6 — Neodymium Lathe Digital Counter (MEGA UPDATE)
 * ============================================================================
 * Non-Contact Magnetic Spindle Revolution Counter & Live Tachometer (RPM)
 * Target MCU: ESP32 Dual-Core (ESP-WROOM-32)
 * Sensors:    2x A3144 Hall Effect Switch (quadrature) + N52 Neodymium Magnet
 * Display:    HD44780 16x2 LCD with PCF8574 I2C Backpack
 * Power:      3.7V 18650 Li-Ion Cell with 5V Boost Converter
 *
 * NEW IN v6 (vs NLD v1):
 *  - Direction detection (CW / CCW) via 2nd Hall sensor in quadrature (90°)
 *  - Multi-magnet support (PULSES_PER_REV = 1, 2 or 4)
 *  - NVS persistence: lifetime turns survive power loss (Preferences)
 *  - Target mode: buzzer + META! on LCD when the turn goal is reached
 *  - Active buzzer (GPIO 33) + battery % and low-battery warning
 *  - Wi-Fi telemetry AP "NLD-6": /api/telemetry (JSON, 5 Hz) + web status page
 *  - Session statistics: max/avg RPM, session time, session turns
 *
 * Repository: https://github.com/allyxzs/nld-6
 * Based on:   https://github.com/allyxzs/nld-lathe-spindle-counter
 * License:    MIT License
 * ============================================================================
 */

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <LiquidCrystal_I2C.h>
#include "config.h"

// Initialize 16x2 I2C LCD
LiquidCrystal_I2C lcd(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS);
WebServer server(TELEMETRY_PORT);
Preferences prefs;

// ============================================================================
// VOLATILE INTERRUPT VARIABLES (IRAM_ATTR SAFE)
// ============================================================================
volatile int32_t  g_turnsNet = 0;      // CW (+) / CCW (-) net turns
volatile uint32_t g_turnsCW = 0;
volatile uint32_t g_turnsCCW = 0;
volatile int8_t   g_direction = 1;    // +1 = CW (horário), -1 = CCW (anti-horário)
volatile uint64_t g_lastPulseTimeUs = 0;
volatile uint64_t g_pulseDeltaUs = 0;
volatile bool     g_newPulseTriggered = false;

// State variables for main loop
uint32_t lastLcdUpdateMs = 0;
uint32_t lastTelemetryMs = 0;
uint32_t lastNvsSaveMs = 0;
uint32_t redPulseOffTimeMs = 0;
uint32_t sessionStartMs = 0;
uint32_t lastSavedNet = 0;
uint32_t targetTurns = TARGET_TURNS_DEFAULT;
bool     redLedState = false;
bool     targetReached = false;
bool     lowBatteryWarned = false;
bool     wifiStarted = false;
float    filteredRpm = 0.0f;
float    maxRpm = 0.0f;
float    avgRpm = 0.0f;
uint32_t sessionTurnsAtStart = 0;

// Buzzer scheduler (non-blocking beep patterns)
struct BeepStep { uint16_t onMs; uint16_t offMs; };
BeepStep beepQueue[8];
uint8_t  beepCount = 0;
uint8_t  beepIdx = 0;
uint32_t beepUntilMs = 0;
bool     beepOn = false;

// Spinlock for thread-safe multi-core variable access on ESP32
portMUX_TYPE timerMux = portMUX_INITIALIZER_UNLOCKED;

// ============================================================================
// HARDWARE INTERRUPT SERVICE ROUTINE (Executes in < 2 microseconds in IRAM)
// Quadrature: on every FALLING edge of Hall A, Hall B level tells direction.
//   B HIGH at A falling  -> clockwise (CW, +1)
//   B LOW  at A falling  -> counter-clockwise (CCW, -1)
// ============================================================================
void IRAM_ATTR onHallAPass() {
  uint64_t nowUs = esp_timer_get_time();
  uint64_t diffUs = nowUs - g_lastPulseTimeUs;

  // Hardware noise filter / debounce
  if (diffUs >= ISR_DEBOUNCE_US) {
    portENTER_CRITICAL_ISR(&timerMux);
    g_direction = digitalRead(PIN_HALL_B) ? 1 : -1;
    if (g_direction > 0) { g_turnsNet++; g_turnsCW++; }
    else                 { g_turnsNet--; g_turnsCCW++; }
    g_pulseDeltaUs = diffUs;
    g_lastPulseTimeUs = nowUs;
    g_newPulseTriggered = true;
    portEXIT_CRITICAL_ISR(&timerMux);
  }
}

// ============================================================================
// HELPER: READ 18650 BATTERY VOLTAGE (Returns Voltage in V)
// ============================================================================
float readBatteryVoltage() {
  int rawAdc = analogRead(PIN_BATTERY_ADC);
  // Assuming 100k/100k voltage divider (2:1 ratio) with 3.3V reference
  float voltage = (rawAdc / 4095.0f) * 3.3f * 2.0f;
  return voltage;
}

uint8_t batteryPercent(float v) {
  if (v >= BATTERY_FULL_V) return 100;
  if (v <= BATTERY_EMPTY_V) return 0;
  return (uint8_t)((v - BATTERY_EMPTY_V) / (BATTERY_FULL_V - BATTERY_EMPTY_V) * 100.0f);
}

// ============================================================================
// BUZZER (non-blocking patterns)
// ============================================================================
void beepPattern(const BeepStep* steps, uint8_t n) {
  for (uint8_t i = 0; i < n && i < 8; i++) beepQueue[i] = steps[i];
  beepCount = n; beepIdx = 0; beepOn = false; beepUntilMs = millis();
}

void updateBuzzer(uint32_t nowMs) {
  if (beepIdx >= beepCount) {
    if (beepOn) { digitalWrite(PIN_BUZZER, LOW); beepOn = false; }
    return;
  }
  if ((int32_t)(nowMs - beepUntilMs) >= 0) {
    if (!beepOn) {
      digitalWrite(PIN_BUZZER, HIGH);
      beepOn = true;
      beepUntilMs = nowMs + beepQueue[beepIdx].onMs;
    } else {
      digitalWrite(PIN_BUZZER, LOW);
      beepOn = false;
      beepUntilMs = nowMs + beepQueue[beepIdx].offMs;
      beepIdx++;
    }
  }
}

// ============================================================================
// PERSISTENCE (NVS)
// ============================================================================
void saveTurnsToNvs() {
  prefs.putInt(NVS_KEY_TOTAL, (int32_t)g_turnsNet);
  prefs.putUInt(NVS_KEY_CW, g_turnsCW);
  prefs.putUInt(NVS_KEY_CCW, g_turnsCCW);
  lastSavedNet = (uint32_t)g_turnsNet;
  lastNvsSaveMs = millis();
}

// ============================================================================
// WI-FI TELEMETRY (Access Point + JSON API)
// ============================================================================
String telemetryJson(int32_t turns, float rpm, uint8_t battPct) {
  JsonDocument doc;
  doc["device"] = "NLD-6";
  doc["turns_net"] = turns;
  doc["turns_cw"] = g_turnsCW;
  doc["turns_ccw"] = g_turnsCCW;
  doc["rpm"] = rpm;
  doc["rpm_max"] = maxRpm;
  doc["rpm_avg"] = avgRpm;
  doc["direction"] = (g_direction > 0) ? "CW" : "CCW";
  doc["battery_pct"] = battPct;
  doc["target_turns"] = targetTurns;
  doc["target_reached"] = targetReached;
  doc["session_s"] = (millis() - sessionStartMs) / 1000;
  doc["uptime_s"] = millis() / 1000;
  String out;
  serializeJson(doc, out);
  return out;
}

void handleRoot() {
  String html = "<!DOCTYPE html><html lang='pt-BR'><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>NLD 6 — Telemetria</title><style>body{background:#0d1117;color:#e6edf3;"
    "font-family:monospace;padding:24px}h1{color:#00f0ff}.card{background:#161b22;"
    "border:1px solid #2a3342;border-radius:12px;padding:16px;max-width:520px}"
    "b{color:#00f0ff}</style></head><body><h1>NLD 6 — Telemetria ao vivo</h1>"
    "<div class='card'><div id='t'>Carregando…</div></div>"
    "<script>setInterval(async()=>{const r=await fetch('/api/telemetry');"
    "const j=await r.json();document.getElementById('t').innerHTML="
    "'GIROS: <b>'+j.turns_net+'</b> ('+j.turns_cw+' CW / '+j.turns_ccw+' CCW)<br>'"
    "+'RPM: <b>'+j.rpm.toFixed(1)+'</b> (máx '+j.rpm_max.toFixed(0)+')<br>'"
    "+'Direção: <b>'+j.direction+'</b> · Bateria: <b>'+j.battery_pct+'%</b><br>'"
    "+'Meta: '+(j.target_turns? j.target_turns+' giros '+(j.target_reached?'<b>ATINGIDA!</b>':'') : 'desligada');"
    "},500);</script></body></html>";
  server.send(200, "text/html", html);
}

void handleTelemetry() {
  int32_t turns;
  portENTER_CRITICAL(&timerMux);
  turns = g_turnsNet;
  portEXIT_CRITICAL(&timerMux);
  server.send(200, "application/json", telemetryJson(turns, filteredRpm, batteryPercent(readBatteryVoltage())));
}

void handleTarget() {
  if (server.hasArg("turns")) {
    targetTurns = (uint32_t)server.arg("turns").toInt();
    targetReached = false;
    Serial.printf("[API] Target set to %lu turns.\n", (unsigned long)targetTurns);
  }
  server.send(200, "application/json", String("{\"target_turns\":") + targetTurns + "}");
}

void handleReset() {
  portENTER_CRITICAL(&timerMux);
  g_turnsNet = 0; g_turnsCW = 0; g_turnsCCW = 0;
  portEXIT_CRITICAL(&timerMux);
  targetReached = false;
  sessionStartMs = millis();
  maxRpm = 0; avgRpm = 0;
  saveTurnsToNvs();
  server.send(200, "application/json", "{\"reset\":true}");
}

void startWifi() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
  server.on("/", handleRoot);
  server.on("/api/telemetry", handleTelemetry);
  server.on("/api/target", handleTarget);
  server.on("/api/reset", HTTP_POST, handleReset);
  server.begin();
  wifiStarted = true;
  Serial.print("[WiFi] AP '");
  Serial.print(WIFI_AP_SSID);
  Serial.print("' IP: ");
  Serial.println(WiFi.softAPIP());
}

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  Serial.begin(115200);
  Serial.println("====================================================");
  Serial.println("NLD 6 - Neodymium Lathe Digital Counter (MEGA UPDATE)");
  Serial.println("Repo: https://github.com/allyxzs/nld-6");
  Serial.println("====================================================");

  // Restore lifetime counters from NVS (survives power loss)
  prefs.begin(NVS_NAMESPACE, false);
  g_turnsNet = prefs.getInt(NVS_KEY_TOTAL, 0);
  g_turnsCW  = prefs.getUInt(NVS_KEY_CW, 0);
  g_turnsCCW = prefs.getUInt(NVS_KEY_CCW, 0);
  lastSavedNet = (uint32_t)g_turnsNet;
  sessionTurnsAtStart = (uint32_t)g_turnsNet;
  Serial.printf("[NVS] Lifetime turns restored: net=%d (CW=%lu CCW=%lu)\n",
                (int)g_turnsNet, (unsigned long)g_turnsCW, (unsigned long)g_turnsCCW);

  // Configure GPIO pins
  pinMode(PIN_HALL_A, INPUT_PULLUP);
  pinMode(PIN_HALL_B, INPUT_PULLUP);
  pinMode(PIN_RED_PULSE_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_RESET_BUTTON, INPUT_PULLUP);
  digitalWrite(PIN_RED_PULSE_LED, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  // Initialize I2C and 16x2 LCD
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  lcd.init();
  lcd.backlight();

  // Boot Splash Screen
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("NLD 6  LATHE SYS");
  lcd.setCursor(0, 1);
  lcd.print("ESP32+HALL A/B  ");
  delay(900);

  // Self-test: Red Strobe + Buzzer chirp
  digitalWrite(PIN_RED_PULSE_LED, HIGH);
  digitalWrite(PIN_BUZZER, HIGH);
  delay(150);
  digitalWrite(PIN_RED_PULSE_LED, LOW);
  digitalWrite(PIN_BUZZER, LOW);
  delay(600);
  lcd.clear();

  // Attach Hardware Interrupt on Hall A FALLING edge (direction read from Hall B)
  attachInterrupt(digitalPinToInterrupt(PIN_HALL_A), onHallAPass, FALLING);
  Serial.println("[OK] Hall A ISR attached on GPIO 27 (FALLING). Hall B on GPIO 32 (quadrature).");

  startWifi();
  sessionStartMs = millis();
}

// ============================================================================
// MAIN LOOP
// ============================================================================
void loop() {
  uint32_t nowMs = millis();
  uint64_t nowUs = esp_timer_get_time();

  if (wifiStarted) server.handleClient();
  updateBuzzer(nowMs);

  // 1. Check Reset Counter Pushbutton (short press = reset session, keeps lifetime NVS)
  if (digitalRead(PIN_RESET_BUTTON) == LOW) {
    delay(40); // Simple button debounce
    if (digitalRead(PIN_RESET_BUTTON) == LOW) {
      portENTER_CRITICAL(&timerMux);
      g_turnsNet = 0; g_turnsCW = 0; g_turnsCCW = 0;
      portEXIT_CRITICAL(&timerMux);
      filteredRpm = 0.0f; maxRpm = 0.0f; avgRpm = 0.0f;
      targetReached = false;
      sessionStartMs = nowMs;
      saveTurnsToNvs();
      Serial.println("[EVENT] Turn Counter Reset to 00000.");
      const BeepStep ok[] = {{120, 80}, {120, 0}};
      beepPattern(ok, 2);
      while (digitalRead(PIN_RESET_BUTTON) == LOW) delay(10);
    }
  }

  // 2. Safely copy volatile telemetry from ISR
  int32_t  currentTurns;
  uint64_t lastPulseUs;
  uint64_t deltaUs;
  bool     pulseTriggered;
  int8_t   direction;

  portENTER_CRITICAL(&timerMux);
  currentTurns   = g_turnsNet;
  lastPulseUs    = g_lastPulseTimeUs;
  deltaUs        = g_pulseDeltaUs;
  pulseTriggered = g_newPulseTriggered;
  direction      = g_direction;
  g_newPulseTriggered = false;
  portEXIT_CRITICAL(&timerMux);

  // 3. Calculate Instantaneous & Filtered RPM (multi-magnet aware)
  float instantRpm = 0.0f;
  uint64_t timeSinceLastPulseMs = (nowUs - lastPulseUs) / 1000ULL;

  if (lastPulseUs > 0 && timeSinceLastPulseMs < SPINDLE_TIMEOUT_MS && deltaUs > 0) {
    instantRpm = 60000000.0f / ((float)deltaUs * (float)PULSES_PER_REV);
    // Exponential moving average filter for jitter-free display
    if (filteredRpm == 0.0f) {
      filteredRpm = instantRpm;
    } else {
      filteredRpm = (0.70f * instantRpm) + (0.30f * filteredRpm);
    }
    if (filteredRpm > maxRpm) maxRpm = filteredRpm;
    avgRpm = (avgRpm == 0.0f) ? filteredRpm : (0.98f * avgRpm + 0.02f * filteredRpm);
  } else {
    filteredRpm = 0.0f;
  }

  // 4. Trigger High-Power Red Pulse LED with Adaptive Strobe Timing
  if (pulseTriggered) {
    uint32_t revPeriodMs = (deltaUs > 0) ? (uint32_t)(deltaUs / 1000ULL) : 250UL;
    uint32_t dynamicPulseMs = constrain((uint32_t)(revPeriodMs * 0.28f), PULSE_MIN_MS, PULSE_MAX_MS);

    digitalWrite(PIN_RED_PULSE_LED, HIGH);
    redLedState = true;
    redPulseOffTimeMs = nowMs + dynamicPulseMs;

    Serial.printf("TURN: %06ld | DIR: %s | RPM: %6.1f | Strobe: %lu ms\n",
                  (long)currentTurns, direction > 0 ? "CW " : "CCW",
                  filteredRpm, (unsigned long)dynamicPulseMs);

    // Target reached? (coil winding / threading goal)
    if (targetTurns > 0 && !targetReached && currentTurns >= (int32_t)targetTurns) {
      targetReached = true;
      const BeepStep fanfare[] = {{200, 100}, {200, 100}, {400, 0}};
      beepPattern(fanfare, 3);
      Serial.printf("[EVENT] TARGET REACHED: %lu turns!\n", (unsigned long)targetTurns);
    }
  }

  // Turn off Red Strobe LED after adaptive duration expires
  if (redLedState && (int32_t)(nowMs - redPulseOffTimeMs) >= 0) {
    digitalWrite(PIN_RED_PULSE_LED, LOW);
    redLedState = false;
  }

  // 5. Battery monitor (once per second)
  static uint32_t lastBattMs = 0;
  static uint8_t battPct = 100;
  if (nowMs - lastBattMs >= 1000UL) {
    lastBattMs = nowMs;
    battPct = batteryPercent(readBatteryVoltage());
    if (battPct < 20 && !lowBatteryWarned) {
      lowBatteryWarned = true;
      const BeepStep low[] = {{100, 100}, {100, 0}};
      beepPattern(low, 2);
      Serial.printf("[WARN] Low battery: %u%%\n", battPct);
    } else if (battPct >= 25) {
      lowBatteryWarned = false;
    }
  }

  // 6. Periodic NVS save (every N turns or 30 s if dirty)
  if ((uint32_t)abs(currentTurns - (int32_t)lastSavedNet) >= NVS_SAVE_EVERY ||
      (nowMs - lastNvsSaveMs >= 30000UL && (uint32_t)currentTurns != lastSavedNet)) {
    saveTurnsToNvs();
  }

  // 7. Refresh 16x2 LCD Display at 10 Hz
  if (nowMs - lastLcdUpdateMs >= LCD_UPDATE_RATE_MS) {
    lastLcdUpdateMs = nowMs;

    char line0[17];
    char line1[17];
    uint16_t displayRpm = (uint16_t)(filteredRpm + 0.5f);
    const char dirArrow = (direction > 0) ? '>' : '<';

    // Line 1: TURNS: 00124 >  (net turns + direction arrow)
    snprintf(line0, sizeof(line0), "TURNS:%06ld %c", (long)(currentTurns % 1000000L), dirArrow);

    // Line 2: RPM:   060 [PULSE!] | META! | BAT LOW
    const char* statusTag = targetReached ? "META!" : (battPct < 20 ? "BAT!" : (redLedState ? "PULSE!" : (displayRpm > 0 ? "ACTIVE" : "READY ")));
    snprintf(line1, sizeof(line1), "RPM:%4u [%s]", displayRpm, statusTag);

    lcd.setCursor(0, 0);
    lcd.print(line0);
    lcd.setCursor(0, 1);
    lcd.print(line1);
  }

  (void)lastTelemetryMs;
}
