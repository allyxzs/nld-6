# NLD 6 — Changelog

## v6.0 — MEGA UPDATE (2026-12-07)

Base: [NLD v1 (nld-lathe-spindle-counter)](https://github.com/allyxzs/nld-lathe-spindle-counter).

### Firmware (`firmware/nld6/`)
- **Direction detection (CW/CCW):** second Hall sensor (GPIO 32) in quadrature — the ISR samples Hall B on every Hall A falling edge. Net turns go up on CW and down on CCW, with separate lifetime CW/CCW counters.
- **Multi-magnet support:** `PULSES_PER_REV` = 1, 2 or 4 magnets; RPM formula updated accordingly.
- **NVS persistence:** lifetime turns saved to flash (Preferences) every 100 turns — a power cut no longer loses the count.
- **Target mode:** set a turn goal (`TARGET_TURNS` or `/api/target`); buzzer fanfare + `META!` on the LCD when reached.
- **Active buzzer (GPIO 33):** target fanfare, reset confirmation, low-battery warning.
- **Battery monitor:** voltage → % (4.2V = 100%, 3.0V = 0%), low-battery warning below 20% with `BAT!` on the LCD.
- **Wi-Fi telemetry:** AP `NLD-6` with `/` status page, `/api/telemetry` (JSON, 5 Hz), `/api/target`, `POST /api/reset`.
- **Session statistics:** max/avg RPM, session time, session turns.
- **LCD:** line 1 now shows the direction arrow (`>` CW / `<` CCW); line 2 shows `META!` / `BAT!` statuses.

### Dashboard (`dashboard/index.html`) — NEW
- Single-file, zero-dependency web dashboard: RPM gauge (0–300), live 60 s RPM chart, turns (net/CW/CCW), direction, battery, session stats, target progress bar, event log.
- **Demo mode** simulates the spindle locally; **live mode** polls the ESP32 `/api/telemetry` at 5 Hz with automatic fallback to demo.

### 3D Simulation (`simulation_3d/index.html`) — upgraded from v1
- Second Hall sensor B (quadrature, 90°) with its own bracket arm, LED and strobe light.
- Dual oscilloscope: Hall A + Hall B traces (phase-shifted) + RPM sparkline.
- Target mode: set a turn goal in the dock, progress in the HUD, banner + fanfare when reached.
- Direction, battery and target progress in the telemetry HUD; 3D LCD shows direction arrow and target progress.
- New "NOVO NO NLD 6" block in the technical manual modal.

### Hardware (`hardware/`)
- BOM: second A3144, active buzzer, extra 10k pull-up, 6-core shielded cable, optional OLED, multi-magnet options.
- Wiring guide: GPIO 32 (Hall B) and GPIO 33 (buzzer) added, updated ASCII diagram, quadrature spacing table (90° with 1 magnet / 45° with 2 magnets), direction check procedure.
- New STL: `nld_dual_hall_bracket.stl` — dual-sensor bracket for 2-magnet setups (45° spacing, Ø125 mm chuck). Original 3 STL files remain compatible.

### Docs (`docs/`)
- Calibration & theory: quadrature direction math, multi-magnet RPM formula, target mode, battery curve, NVS persistence.
- New `WIFI_TELEMETRY.md`: AP credentials, endpoint reference with JSON schema, dashboard instructions.

## v1.0 — Original (2026-11-04)
- ESP32 + single A3144 Hall sensor + N52 magnet, 16x2 I2C LCD, adaptive red strobe, 18650 battery, 3D Three.js simulation.
