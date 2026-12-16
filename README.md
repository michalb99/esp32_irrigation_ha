# esp32_irrigation_ha

Mains-powered irrigation controller for Home Assistant, built on an ESP32-C3
with Arduino and PlatformIO. It drives three relays (one per irrigation zone)
that appear in Home Assistant as switches through MQTT discovery. It stays
connected all the time and reconnects by itself after WiFi, broker or Home
Assistant restarts.

The previous ESP-IDF version is kept on the `esp-idf` branch.

## Features

- 3 relay channels (active-LOW module); all relays OFF at boot
- Minimum gap between relay activations (inrush current), 700 ms
- Safety cut-off: a zone left ON for 3 hours is switched OFF, also while
  WiFi or MQTT is down
- Retained commands are never acted on (a stale "ON" cannot start a zone
  after a reboot)
- MQTT last will: HA shows the zones unavailable when the controller drops off
- Task watchdog: reboots if the firmware hangs for 30 s

## Hardware

| Part | Connection |
|---|---|
| Seeed Studio XIAO ESP32C3 (`seeed_xiao_esp32c3`) | |
| Relay 1 (Greenhouse 1) | GPIO3 |
| Relay 2 (Greenhouse 2) | GPIO9 |
| Relay 3 (Outside) | GPIO10 |

The relay module is active-LOW: GPIO LOW energises the relay.

## Setup

The project depends on the shared
[esp32_ha_kit](https://github.com/michalb99/esp32_ha_kit) library (WiFi,
MQTT, Home Assistant discovery, retry back-off), version 2.1.0 or later,
which it expects next to this folder:

```
PlatformIO/
├── esp32_ha_kit/
└── esp32_irrigation_ha/
```

1. Clone both repositories into the same folder.
2. In `esp32_ha_kit/src`, copy `secrets.h.example` to `secrets.h` and fill in
   the WiFi and MQTT credentials. The file is git-ignored and shared by all
   projects that use the library.
3. Build and upload:

   ```bash
   pio run -t upload
   pio device monitor        # 115200 baud
   ```

## How it works

- **Commands.** A command from Home Assistant switches a zone OFF at once. ON
  waits until at least `RELAY_ON_MIN_GAP_MS` has passed since the previous
  ON; several waiting zones start in the order they were switched on.
- **Reconnects.** WiFi and MQTT are retried with exponential back-off (1 s
  doubling up to 60 s). After every MQTT connect the controller deletes any
  retained command, subscribes to the command topics and publishes discovery
  and the relay states again.
- **Heartbeat.** A status line (WiFi, MQTT, relays, uptime) is written to the
  serial log every 30 seconds.

## Home Assistant

Device **Irrigation Controller** (node ID `esp32_irrigation`) with the switches
**Greenhouse 1** (relay 1), **Greenhouse 2** (relay 2) and **Outside**
(relay 3). Home Assistant shows them as "Irrigation Controller Greenhouse 1" …,
with entity IDs `switch.irrigation_controller_greenhouse_1`,
`switch.irrigation_controller_greenhouse_2` and
`switch.irrigation_controller_outside`.

| Topic | Direction | Payload |
|---|---|---|
| `homeassistant/device/esp32_irrigation/config` | device → HA | discovery (retained) |
| `homeassistant/sensor/esp32_irrigation/state` | device → HA | `{"relay1":"ON","relay2":"OFF","relay3":"OFF"}` (retained) |
| `homeassistant/sensor/esp32_irrigation/relay<N>/set` | HA → device | `ON` / `OFF` |
| `homeassistant/sensor/esp32_irrigation/availability` | device → HA | `online` / `offline` (retai### Migrating from the ESP-IDF version

The topics and entity names changed (the old names repeated the device:
"Irrigation Controller Irrigation Zone 1"). The unique IDs
(`esp32_irrigation_relay1` …) did not, so Home Assistant would keep the old
entity IDs. To get the new ones, delete the **Irrigation Controller** device
in Home Assistant (Settings → Devices → MQTT) and then remove the old retained
messages from the broker:

```bash
mosquitto_pub -h <broker> -u <user> -P <pass> -r -n -t homeassistant/device/esp32_irrigation/config
for n in 1 2 3; do
  mosquitto_pub -h <broker> -u <user> -P <pass> -r -n -t homeassistant/switch/esp32_irrigation_relay$n/state
done
mosquitto_pub -h <broker> -u <user> -P <pass> -r -n -t homeassistant/device/esp32_irrigation/availability
```

Then flash the new firmware; it publishes discovery again on connect.
Automations that use the old entity IDs have to be updated.

one
mosquitto_pub -h <broker> -u <user> -P <pass> -r -n -t homeassistant/device/esp32_irrigation/availability
```

## Configuration

| Setting (`include/config.h`) | Default | Meaning |
|---|---|---|
| `RELAY_GPIO_1` / `_2` / `_3` | 3 / 9 / 10 | relay pins |
| `RELAY_ON_MIN_GAP_MS` | 700 | minimum gap between ON activations |
| `RELAY_MAX_ON_MS` | 3 h | safety cut-off |
| `WATCHDOG_TIMEOUT_S` | 30 | reboot if `loop()` hangs this long |
| `MQTT_NODE_ID` | `esp32_irrigation` | MQTT client id and topic prefix; must be unique |

## Project structure

```
src/
├── main.cpp                  start-up, reconnect logic, watchdog
├── IrrigationMqttClient.cpp  HA switches: discovery, state, commands
└── RelayController.cpp       relay pins, ON gap, safety cut-off
include/
├── config.h                  pins, timing, HA metadata
└── ...                       headers for the files above
```

WiFi, MQTT and the retry back-off come from esp32_ha_kit.
