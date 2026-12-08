# NLD 6 — Neodymium Lathe Digital Counter ⚙️🔴

[![License: MIT](https://img.shields.io/badge/License-MIT-00f0ff.svg)](https://opensource.org/licenses/MIT)
[![Platform: ESP32](https://img.shields.io/badge/MCU-ESP32%20Dual--Core-10b981.svg)](https://www.espressif.com/)
[![Sensor: 2x A3144 Hall](https://img.shields.io/badge/Sensor-2x%20A3144%20Hall%20%2B%20N52-ef4444.svg)](#hardware)
[![Display: LCD 16x2](https://img.shields.io/badge/Display-HD44780%2016x2%20I2C-3b82f6.svg)](#firmware)
[![Wi-Fi Telemetry](https://img.shields.io/badge/Wi--Fi-AP%20NLD--6%20%2B%20JSON-8b5cf6.svg)](docs/WIFI_TELEMETRY.md)

> **MEGA UPDATE do [NLD v1](https://github.com/allyxzs/nld-lathe-spindle-counter) — contador de giros e tacômetro digital sem contato para tornos mecânicos, agora com detecção de sentido de rotação, meta de giros com alarme, telemetria Wi-Fi, giros que sobrevivem a quedas de energia e um dashboard ao vivo.**
>
> *Open-Source Non-Contact Magnetic Spindle Revolution Counter & Live Tachometer (RPM) for Mechanical Lathes — now with direction detection, target mode, Wi-Fi telemetry and a live dashboard.*

![Dashboard do NLD 6](assets/demo-dashboard.gif)

## 🆕 O que mudou no NLD 6

| Recurso | NLD v1 | **NLD 6** |
| :--- | :--- | :--- |
| Sensores Hall | 1× A3144 | **2× A3144 em quadratura** — detecta o sentido (CW/CCW) |
| Contagem | Só soma | **Líquida: soma no horário, subtrai no anti-horário** |
| Imãs na placa | 1 | **1, 2 ou 4** (`PULSES_PER_REV`) |
| Persistência | Perde tudo ao desligar | **Giros salvos na flash (NVS)** — sobrevivem a quedas de energia |
| Meta de giros | — | **Buzzer + `META!` no LCD** ao atingir a meta (ideal p/ enrolar bobinas) |
| Bateria | Só leitura no código | **% no LCD e na telemetria + aviso de bateria baixa** |
| Telemetria | Só Serial/LCD | **Wi-Fi AP `NLD-6` + API JSON** (`/api/telemetry`) |
| Dashboard | — | **Novo: gauge de RPM, gráfico ao vivo, log de eventos** |
| Simulação 3D | 1 sensor, sem meta | **2º sensor, 2 osciloscópios, sparkline de RPM, meta com alarme** |
| Hardware | Suporte de 1 sensor | **Novo suporte duplo `nld_dual_hall_bracket.stl`** |

## 🌐 Overview (English)

**NLD 6** is a high-precision, zero-friction telemetry system that counts cumulative spindle revolutions (**TURNS**) and computes live rotational speed (**RPM**) on metalworking lathes. A **N52 Neodymium magnet** on the chuck passes beneath **two stationary A3144 Hall sensors**; an **ESP32** captures every pass with a sub-2µs hardware interrupt, detects the rotation direction from the quadrature phase, and serves live telemetry over Wi-Fi.

### Key Engineering Features
- **Direction detection (quadrature):** Hall B is sampled on every Hall A falling edge — CW counts up, CCW counts down.
- **Sub-2µs Hardware Interrupt Capture:** `IRAM_ATTR` ISR on GPIO 27, 0% missed revolutions even while refreshing the I2C LCD.
- **NVS persistence:** lifetime turns are saved to flash every 100 turns.
- **Target mode:** set a turn goal for coil winding or threading — 3-beep fanfare + `META!` when reached.
- **High-Power Red Strobe with Adaptive Timing:** pulse duration scales from 28 ms to 90 ms with RPM.
- **Wi-Fi telemetry:** AP `NLD-6`, JSON at `/api/telemetry` (5 Hz), remote target/reset.
- **Live dashboard + upgraded 3D simulation** included.

## 🇧🇷 Visão Geral (Português)

O **NLD 6** conta os giros acumulados da placa (**TURNS**) e calcula a rotação em tempo real (**RPM**) em tornos mecânicos — agora sabendo **para qual lado** o fuso gira, com **meta de giros** para enrolamento de bobinas e roscas, e **telemetria Wi-Fi** para acompanhar tudo no celular ou no computador.

---

## 📊 Dashboard de telemetria

Abra `dashboard/index.html` no navegador — arquivo único, sem dependências.

![Dashboard do NLD 6](assets/print-dashboard.png)

- **Gauge de RPM (0–300)** com leitura digital e frequência em Hz
- **Contador de giros** (líquido, CW e CCW) + bateria 18650
- **Gráfico de RPM ao vivo** (últimos 60 s)
- **Meta de giros** com barra de progresso e alarme (banner + som + log)
- **Registro de eventos** (meta atingida, inversão de sentido, conexão)
- **Modo demo** (padrão): simula o fuso localmente — mova o slider de RPM, inverta o sentido, defina uma meta
- **Modo ao vivo**: conecte no Wi-Fi `NLD-6` e informe o IP do ESP32 (`192.168.4.1`) — o dashboard passa a ler `/api/telemetry` a 5 Hz, com retorno automático ao demo se o ESP32 parar de responder

## 🎮 Simulação 3D

Abra `simulation_3d/index.html` no navegador para explorar o torno completo em Three.js: placa girando, imã N52, os **dois sensores Hall**, fluxo magnético, osciloscópios, LCD 3D e vista explodida.

![Simulação 3D do NLD 6](assets/print-simulacao.png)

![Simulação 3D girando](assets/demo-simulacao.gif)

Novidades da simulação v6:
- **Segundo sensor Hall B** (quadratura, 90°) com braço, LED e strobe próprios
- **Dois osciloscópios**: Hall A + Hall B (defasados) e **sparkline de RPM**
- **Meta de giros**: defina no dock, acompanhe o progresso no HUD e veja o banner + fanfarra ao atingir
- **Direção, bateria e meta** no HUD de telemetria; o LCD 3D mostra a seta de sentido (`>` / `<`) e o progresso da meta

Controles: pausar/girar, inverter sentido, zerar, presets de RPM (20/60/120/240), slider 10–300 RPM, câmeras (Geral, Sensor/Imã, Painel LCD, Placa), cotas, vista explodida e manual técnico.

---

## 🔌 Firmware

`firmware/nld6/` — `nld6.ino` + `config.h`, PlatformIO ou Arduino IDE.

### Novidades do firmware v6
- **ISR em quadratura:** na borda de descida do Hall A, o nível do Hall B define a direção
- **Multi-imã:** `PULSES_PER_REV` = 1, 2 ou 4; RPM = 60·10⁶ / (Δt · PULSES_PER_REV)
- **Persistência NVS:** giros totais salvos na flash (namespace `nld6`)
- **Meta + buzzer:** fanfarra de 3 bipes ao atingir a meta; bip duplo de bateria baixa
- **Bateria:** tensão → % (4,2 V = 100%, 3,0 V = 0%), aviso abaixo de 20%
- **Wi-Fi:** AP `NLD-6` (senha `nld123456`), página de status em `/`, JSON em `/api/telemetry`
- **Estatísticas de sessão:** RPM máx/médio, tempo de sessão
- **LCD:** seta de direção na linha 1; `META!` / `BAT!` na linha 2

### Pinagem (ESP32 DevKit V1)

| Módulo | ESP32 | Notas |
| :--- | :--- | :--- |
| **Hall A (primário)** | `GPIO 27` | ISR `FALLING`, pull-up 10kΩ |
| **Hall B (quadratura)** ✨ | `GPIO 32` | Lido na borda do Hall A |
| **LED strobe vermelho** | `GPIO 25` | Via resistor 220Ω |
| **Buzzer ativo** ✨ | `GPIO 33` | 5V |
| **Botão reset** | `GPIO 26` | `INPUT_PULLUP`, ativo em LOW |
| **LCD I2C SDA / SCL** | `GPIO 21` / `GPIO 22` | HD44780 16x2 + PCF8574 |
| **Bateria (divisor)** | `GPIO 34` | 100k/100k, ADC1 |

✨ = novo no NLD 6. Guia completo com diagrama ASCII em [`hardware/WIRING_GUIDE.md`](hardware/WIRING_GUIDE.md).

### Como gravar

**PlatformIO (recomendado):**
```bash
git clone https://github.com/allyxzs/nld-6.git
cd nld-6
pio run --target upload
pio device monitor
```

**Arduino IDE:** abra `firmware/nld6/nld6.ino`, instale o pacote ESP32 e as bibliotecas `LiquidCrystal_I2C` e `ArduinoJson`, selecione **DOIT ESP32 DEVKIT V1** e faça o upload.

---

## 🛠️ Hardware

Lista completa em [`hardware/BOM.csv`](hardware/BOM.csv). Novos itens do v6: segundo sensor A3144, buzzer ativo 5V, pull-up extra de 10kΩ, cabo blindado de 6 vias e suporte duplo impresso em 3D.

![Suporte duplo para os dois sensores Hall](assets/print-suporte.png)

O novo `hardware/cad_stl/nld_dual_hall_bracket.stl` segura os dois sensores a **45°** para setups com **2 imãs** (180° entre eles) em placa de Ø125 mm. Os 3 STLs originais do NLD v1 continuam compatíveis. Furos de fixação Ø4 mm são furados após a impressão.

**Calibração do gap:** 2,0–3,0 mm entre sensor e imã (ideal 2,5 mm). Com 1 imã, os sensores ficam a **90°**; com 2 imãs, a **45°**; com 4 imãs, a **22,5°** — o que importa é a defasagem de um quarto de período. Gire o fuso no sentido horário: o LCD deve mostrar `>`. Se mostrar `<`, troque os fios A/B.

---

## 📡 Telemetria Wi-Fi

Detalhes e exemplos de `curl` em [`docs/WIFI_TELEMETRY.md`](docs/WIFI_TELEMETRY.md).

| Endpoint | O que faz |
| :--- | :--- |
| `GET /` | Página de status com valores ao vivo |
| `GET /api/telemetry` | JSON: giros (líq/CW/CCW), RPM, RPM máx/médio, direção, bateria, meta, sessão |
| `GET /api/target?turns=N` | Define a meta de giros (`0` desliga) |
| `POST /api/reset` | Zera a sessão |

---

## 📂 Estrutura do repositório

```text
nld-6/
├── firmware/nld6/
│   ├── nld6.ino                # Firmware ESP32 v6 (Arduino / FreeRTOS)
│   └── config.h                # Pinos, calibração, Wi-Fi, bateria, NVS
├── dashboard/
│   └── index.html              # Dashboard de telemetria (arquivo único)
├── simulation_3d/
│   └── index.html              # Simulação 3D Three.js v6
├── hardware/
│   ├── BOM.csv                 # Lista de materiais v6
│   ├── WIRING_GUIDE.md         # Pinagem, diagrama ASCII e calibração
│   └── cad_stl/
│       └── nld_dual_hall_bracket.stl   # Suporte duplo (NOVO)
├── docs/
│   ├── CALIBRATION_AND_THEORY.md       # Quadratura, multi-imã, meta, bateria, NVS
│   ├── WIFI_TELEMETRY.md               # API Wi-Fi e dashboard
│   └── CHANGELOG.md                    # v1 → v6
├── platformio.ini              # Configuração PlatformIO
├── LICENSE                     # MIT
└── README.md                   # Esta documentação
```

## 📜 Licença

Distribuído sob a **MIT License**. Veja [`LICENSE`](LICENSE) para mais informações.

Baseado no [NLD v1 — Neodymium Lathe Digital Counter](https://github.com/allyxzs/nld-lathe-spindle-counter).
