# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Repository Overview

A collection of independent ESPHome device configs for home automation, all reporting to Home
Assistant. Each top-level `<device>.yaml` is one device (or one device class) and compiles on its
own. The treadmill heart rate controller is by far the largest and is the only one with custom C++
components; most of the others are under 200 lines of YAML.

## Devices

| Config | Hardware | Framework | What it does |
|--------|----------|-----------|--------------|
| `treadmill_controller.yaml` | ESP32 (esp32dev) | esp-idf | Closed-loop PID control of treadmill speed from BLE heart rate. See [Treadmill controller](#treadmill-controller). |
| `rs232_test_harness.yaml` | ESP32 (esp32dev) | esp-idf | Bench tool for the treadmill UART link: send arbitrary hex, switch baud rate, view responses. Same UART pins as the treadmill controller. |
| `sauna.yaml` | ESP32-C3 SuperMini | esp-idf | Two DHT22 temp/humidity sensors (upper and lower) in the sauna. Each sensor is powered from its own GPIO and power-cycled on a failed read. |
| `sauna_remote.yaml` | ESP32-C3 SuperMini, battery | esp-idf | Battery-powered button with RGB status LED. Deep-sleeps, wakes on button press, toggles the sauna outlet via Home Assistant and shows the sauna state as a colour. |
| `buzzer.yaml` | ESP32-C3, battery | default | Apartment door buzzer: relay to buzz the door, opto input to detect the door button, which triggers a Home Assistant script to unlock the front door. KiCad design in `buzzer/`. |
| `heat_pump.yaml` | ESP8266 (ESP-01) | n/a | Mitsubishi heat pump control over the CN105 port, plus filter-clean tracking. One config for every unit; identity comes from `-s` substitutions. |
| `watt_meter.yaml` | ESP32-C3 with 72x40 OLED | default | Shows a Home Assistant outlet power reading on a tiny OLED. Also a Bluetooth proxy. |
| `bluetooth_proxy.yaml` | ESP32 | esp-idf | Plain Bluetooth proxy. |
| `parking_sensor.yaml` | ESP32 (upesy_wroom) | arduino | Ultrasonic distance sensor in the garage with a "clear to close" binary sensor. |
| `projector_screen.yaml` | ESP32 (upesy_wroom) | arduino | Motorized projector screen as a time-based cover: two interlocked relays, IR remote and pushbutton inputs. |
| `doorbell.yaml` | ESP8266 (ESP-01) | n/a | Doorbell button and chime relay with an enable switch. |

`doorbell.yaml` and `projector_screen.yaml` are older and standalone: they do not include
`_common.yaml` and still use an empty API password instead of an encryption key.

## Shared Config

- `_common.yaml` - Base for most devices: WiFi, fallback AP, API (encrypted), OTA (encrypted),
  web server (with its plaintext OTA upload disabled), HA time sync, diagnostic sensors, restart
  button. Expects `name`, `friendly_name` and `area` substitutions.
- `_common32.yaml` - Wraps `_common.yaml` and adds ESP32 WiFi settings. Splitting the base
  into ESP32 and ESP8266 variants and moving other devices over is in progress.
- `components/battery_meter.yaml` - Package for battery voltage and percentage via an ADC pin and
  voltage divider. Takes `adc_pin` and `voltage_divider_multiplier` vars. Used by `buzzer.yaml`
  and `sauna_remote.yaml`.
- `secrets.yaml` - WiFi credentials and keys. Gitignored.

Devices pull in the base with `packages: device_base: !include _common.yaml` and override or
remove pieces locally (for example `web_server: !remove` in `bluetooth_proxy.yaml`).

## Commands

The esphome CLI lives in a virtualenv: `~/.virtualenvs/esphome/bin/esphome`.

Most device files define their own `substitutions:` block and need no flags:

```bash
esphome config sauna.yaml     # validate and print the merged config
esphome compile sauna.yaml
esphome run sauna.yaml        # compile, upload, then tail logs
esphome logs sauna.yaml
```

`treadmill_controller.yaml`, `rs232_test_harness.yaml` and `heat_pump.yaml` have no usable
`substitutions:` of their own and need `-s` flags on the command line:

```bash
esphome -s name 'treadmill_controller' -s area 'Gym' -s friendly_name 'Treadmill controller' compile treadmill_controller.yaml
esphome -s name 'living_room_56' -s area 'Living room 56' -s friendly_name 'Living Room 56' run heat_pump.yaml
```

`esphome config <file>.yaml` is the quick way to check package merges, `!extend` and `!remove`.

## Framework Notes

- The framework differs per device (see the table). Check the device's `esp32:` or `esp8266:`
  block before suggesting APIs.
- The treadmill controller and its custom components are **ESP-IDF**. Do not suggest Arduino-style
  includes, HAL calls or framework changes there; use `esp-idf` compatible APIs for C++ work.
- Pin names differ by platform: ESP8266 boards use `D1`-style names or raw numbers, ESP32 uses
  `GPIOn`. On the ESP32-C3, avoid strapping pins (GPIO2, 8, 9) and the USB pins (GPIO18, 19).

## Treadmill Controller

An ESP32 that adjusts treadmill speed to hold a target heart rate zone, using HR from a
BLE-connected HeartCast device (iOS app) or Polar H10.

### Custom Components

| Component | File | Purpose |
|-----------|------|---------|
| `pid_controller/` | `pid_controller.{cpp,h}`, `__init__.py` | Custom PID controller with anti-windup and integral limit |
| `treadmill_csafe_parser/` | `treadmill_csafe_parser.{cpp,h}`, `__init__.py` | CSAFE protocol parser for treadmill UART communication |
| `rs232_test_harness/` | `rs232_test_harness.{cpp,h}`, `__init__.py` | UART test harness for debugging |

Each custom component has a **Python schema file** (`__init__.py`) for ESPHome's config
validation and codegen, and a **C++ implementation** (`.cpp`/`.h`) for the runtime logic. Changes
to config keys must be reflected in both.

### Data Flow

```
BLE Heart Rate → ESP32 → Averaging → PID Controller → Actuator layer → Treadmill (via CSAFE)
                    ↓
             Home Assistant (via ESPHome API — exposes HR, speed, zone sensors)
```

1. **Heart Rate Collection**: BLE client receives HR notifications (100ms-1s intervals)
2. **Averaging**: 15-second sliding window for smooth control
3. **PID Control**: Compares average HR to target, adjusts speed in 0.05-1.0 mph steps
4. **Treadmill Control**: CSAFE protocol sent via UART (inverted TX/RX on GPIO16/17)

### Design Patterns

1. **Globals** track state (HR sum/count, commanded speed, flags)
2. **Intervals** run PID update and actuator logic every 15s
3. **Display** shows HR, speed, and zone indicator on SSD1306 OLED

### Related Files

- `treadmill_controller.h` - BLE device name constants for matching advertisements
- `treadmill_controller.scad` - OpenSCAD enclosure
- `OLED emulator.html` - Browser emulator for the 128x64 SSD1306 layout, using the two `.ttf`
  fonts in the repo root
- `ESP32-Wroom-pinout.jpg` - Pinout reference

### Gotchas

- **CSAFE timing**: The treadmill requires specific inter-byte delays; don't optimize UART writes
  without testing against hardware
- **BLE reconnection**: HeartCast/Polar H10 can drop; the component handles reconnect — don't
  add redundant connection logic
- **PID integral windup**: Anti-windup is intentional; don't "simplify" the integral clamping
- **15s interval**: The PID update interval matches the HR averaging window — changing one
  without the other will break control behavior

## Other Device Gotchas

- **ESP32-C3 SuperMini WiFi**: these boards have a poorly matched antenna and fail to
  authenticate at full transmit power. `output_power: 8.5dB` under `wifi:` is the fix, set in
  `_common32.yaml`, `buzzer.yaml` and `sauna_remote.yaml`.
- **Bluetooth proxy and RAM**: drop `web_server` and `captive_portal` on devices running
  `bluetooth_proxy`, as `bluetooth_proxy.yaml` does.
- **Sauna DHT22s**: the lower sensor has hung when the sauna heater is switched on and only
  recovers when its power is cut. That is why each sensor is powered from a GPIO and cycled on a
  NaN read. The sensors run at 3.3V because ESP32-C3 pins are not 5V tolerant and the breakout's
  pull-up goes to its supply.
- **Buzzer wiring**: only the two switch-loop wires reach the board, in series with the buzzer,
  so it cannot sense across the load. The opto input reads ON for a button press and also for
  loss of AC. `use_interrupt: false` on that input is deliberate: the zero-crossing edge storm
  kills WiFi. The door must unlock on press, not on release.
- **Sauna remote sleep**: it stays awake only while the sauna outlet is on, and decides what to
  do from the wakeup cause. The wake pin (GPIO5) uses an external pull-up so the level survives
  deep sleep.
- **Heat pump logger**: `hardware_uart: UART1` is required because the CN105 link uses UART0.
