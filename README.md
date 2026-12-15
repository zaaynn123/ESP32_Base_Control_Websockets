# ESP32 Base Control over WebSockets

[![build](https://github.com/zaaynn123/ESP32_Base_Control_Websockets/actions/workflows/build.yml/badge.svg)](https://github.com/zaaynn123/ESP32_Base_Control_Websockets/actions/workflows/build.yml)

Wireless control of a mobile platform from a phone or laptop browser. The ESP32 creates its own Wi-Fi network, serves a control page stored in its flash (SPIFFS), and receives commands over a WebSocket. It drives one drive motor and one steering motor through H-bridge drivers such as the BTS7960.

<p align="center">
  <img src="docs/base_drive.gif" width="300" alt="The mobile base driving outdoors, steered from the phone control page">
  &nbsp;
  <img src="docs/phone_control.png" width="430" alt="The control page on a phone at 192.168.4.1, idle and then driving forward while steering left">
</p>
<p align="center"><sub>The base driving under control from the phone page (<a href="docs/base_drive.mp4">full clip</a>), and the page itself at 192.168.4.1.</sub></p>

Built with **ESP-IDF 5.2** in C.

## Features

- Wi-Fi access point, so no router is needed (WPA2/WPA3)
- Control page served from SPIFFS, with live state and connection status
- WebSocket commands with low latency; the ESP32 pushes the motor state to every open page
- **Failsafe:** the motors stop if the page goes quiet for 1.5 s, for example when the phone leaves Wi-Fi range, the screen turns off or the tab is closed
- An H-bridge never has both of its inputs driven at once
- Pins, PWM frequency, duty cycle, Wi-Fi settings and failsafe timeout are all set in `menuconfig`

## How it works

```
 Phone browser                         ESP32
┌─────────────┐   GET /              ┌───────────────────────────────────────┐
│ web page    │ ────────────────────▶│ web_server  ── index.html from SPIFFS │
│             │   WebSocket /ws      │      │                                │
│  buttons ───┼──── "forward" ──────▶│      ▼                                │
│             │◀─── "forward,left" ──│ control task ── queue, toggles,       │
│  keep-alive │──── "ping" every ───▶│      │          failsafe timer        │
└─────────────┘      500 ms          │      ▼                                │
                                     │ motor ── LEDC PWM ──▶ H-bridge drivers│
                                     └───────────────────────────────────────┘
```

| Module | Responsibility |
|---|---|
| `main/main.c` | Start-up order: motors off first, then NVS, control task, Wi-Fi, web server |
| `main/wifi_ap.c` | Wi-Fi access point |
| `main/web_server.c` | HTTP server, page streaming from SPIFFS, WebSocket receive and broadcast |
| `main/control.c` | Command queue, drive and steering state, failsafe |
| `main/motor.c` | LEDC PWM outputs and driver enable pins |
| `data/index.html` | Control page, written to the SPIFFS partition at flash time |

### WebSocket protocol

| Page → ESP32 | Effect |
|---|---|
| `forward`, `reverse` | Start that drive direction, or stop driving if it is already active |
| `left`, `right` | Start that steering direction, or centre the steering if it is already active |
| `stop` | Stop both motors |
| `ping` | Keep-alive, sent every 500 ms; resets the failsafe timer |

After every change, the ESP32 sends `<drive>,<steer>` to all pages, for example `forward,left` or `stop,straight`.

## Hardware

Default pins (change them under `menuconfig` → **Base Control** → **Motor driver pins**):

| Signal | GPIO |
|---|---|
| Drive motor R_EN / L_EN | 18 / 19 |
| Drive motor forward PWM (R_PWM) | 5 |
| Drive motor reverse PWM (L_PWM) | 22 |
| Steering motor left PWM | 14 |
| Steering motor right PWM | 12 |

The board needs **8 MB flash** for the default partition table (1 MB app, 2 MB SPIFFS).

Power the motors from their own supply and connect its ground to the ESP32 ground.

## Getting started

1. Install [ESP-IDF 5.2](https://docs.espressif.com/projects/esp-idf/en/v5.2.3/esp32/get-started/) and open an ESP-IDF terminal.
2. Set the Wi-Fi password (the default is `change-me-123`, network `ESP32_WebSocket`):

   ```sh
   idf.py menuconfig      # Base Control → Wi-Fi access point
   ```

   Your settings are saved in `sdkconfig`, which git ignores, so your password stays out of the repository.
3. Build and flash. This writes both the firmware and the web page:

   ```sh
   idf.py build flash monitor
   ```

4. Join the `ESP32_WebSocket` network from your phone and open **http://192.168.4.1**.

Tap a direction to start it and tap it again to stop it. **STOP** stops everything.

If you change only `data/index.html`, run `idf.py flash` again to update the page.

## Configuration

All settings are under `idf.py menuconfig` → **Base Control**:

| Setting | Default |
|---|---|
| Network name, password, channel, max devices | `ESP32_WebSocket`, `change-me-123`, 1, 4 |
| PWM frequency | 4000 Hz |
| Drive / steering duty cycle | 50 % / 50 % |
| Failsafe timeout | 1500 ms |

## Limitations

- Fixed speed: the duty cycle is set in `menuconfig`, not from the page.
- Steering is driven open loop, with no position feedback.
- The page is served over plain HTTP on the ESP32's own network, so anyone who knows the Wi-Fi password can drive the base.

## Credits

The project layout started from Alija Bobija's [esp-idf-vscode-boilerplate](https://github.com/abobija/esp-idf-vscode-boilerplate). The Wi-Fi access point code is based on the ESP-IDF softAP example.

## Licence

[MIT](LICENSE)
