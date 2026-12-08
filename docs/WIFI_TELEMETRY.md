# NLD 6 — Wi-Fi Telemetry

**Repository:** [https://github.com/allyxzs/nld-6](https://github.com/allyxzs/nld-6)

The NLD 6 firmware turns the ESP32 into a Wi-Fi access point with a small JSON API. No router, no internet, no app install: connect your phone or laptop to the network and open the dashboard.

## Network

| Item | Value |
| :--- | :--- |
| SSID | `NLD-6` |
| Password | `nld123456` |
| ESP32 IP | `192.168.4.1` |
| Port | `80` |

Change the SSID/password in `firmware/nld6/config.h` (`WIFI_AP_SSID`, `WIFI_AP_PASS`).

## Endpoints

### `GET /` — Status page

Minimal HTML page with live values (auto-refreshes every 500 ms via `fetch`).

### `GET /api/telemetry` — JSON (poll at 5 Hz)

```json
{
  "device": "NLD-6",
  "turns_net": 124,
  "turns_cw": 130,
  "turns_ccw": 6,
  "rpm": 120.4,
  "rpm_max": 148.0,
  "rpm_avg": 119.8,
  "direction": "CW",
  "battery_pct": 87,
  "target_turns": 500,
  "target_reached": false,
  "session_s": 312,
  "uptime_s": 312
}
```

| Field | Meaning |
| :--- | :--- |
| `turns_net` | Net turns (CW +, CCW −) |
| `turns_cw` / `turns_ccw` | Turns per direction |
| `rpm` | Filtered live RPM |
| `rpm_max` / `rpm_avg` | Session max / average RPM |
| `direction` | `"CW"` or `"CCW"` |
| `battery_pct` | 18650 charge, 0–100 |
| `target_turns` | Configured goal (0 = off) |
| `target_reached` | Goal reached? |
| `session_s` / `uptime_s` | Seconds since reset / boot |

### `GET /api/target?turns=N` — Set target

```bash
curl "http://192.168.4.1/api/target?turns=500"
# {"target_turns":500}
```

`turns=0` disables the target. Setting a new target clears `target_reached`.

### `POST /api/reset` — Reset session

```bash
curl -X POST http://192.168.4.1/api/reset
# {"reset":true}
```

Zeroes the counters (and the NVS-saved values), clears the target flag and restarts the session clock.

## Dashboard

`dashboard/index.html` is a standalone single-file dashboard (no dependencies). Open it in any browser:

- **Modo demo** (default): simulates the spindle locally — move the RPM slider, invert the direction, set a target and watch the alarm.
- **Ao vivo**: type the ESP32 IP (default `192.168.4.1`) and click **Conectar ao vivo**. The dashboard polls `/api/telemetry` every 200 ms (5 Hz). If the ESP32 stops answering 3 times in a row, it falls back to demo mode and logs the event.

The dashboard shows: RPM gauge (0–300), live RPM chart (last 60 s), turns (net/CW/CCW), direction, battery, session time, max/avg RPM, target progress bar and event log.
