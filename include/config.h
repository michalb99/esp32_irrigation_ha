#pragma once

// WiFi and MQTT broker credentials: esp32_ha_kit/src/secrets.h (shared, git-ignored)

// ─── Hardware (Seeed Studio XIAO ESP32C3) ────────────────────────────────────

// GPIO pins of the three relay channels (active-LOW relay module:
// GPIO LOW = relay energised).
#define RELAY_COUNT   3
#define RELAY_GPIO_1  3
#define RELAY_GPIO_2  9
#define RELAY_GPIO_3  10

// ─── Relay safety ────────────────────────────────────────────────────────────

// Minimum gap (ms) between successive relay ON activations.
// Prevents inrush current overloads when multiple zones start close together.
#define RELAY_ON_MIN_GAP_MS  700

// Maximum time (ms) any relay may stay ON without an explicit OFF command.
// After this period the relay is forced OFF as a safety measure (3 hours).
#define RELAY_MAX_ON_MS  (3UL * 60UL * 60UL * 1000UL)

// Reboot if loop() hangs for this long. Must stay above the longest blocking
// call (MQTT connect: MQTT_CONNECT_TIMEOUT_MS + PubSubClient's 15 s socket
// timeout; the WiFi wait feeds the watchdog itself).
#define WATCHDOG_TIMEOUT_S  30

// ─── MQTT / Home Assistant ───────────────────────────────────────────────────

// Node ID: MQTT client id and prefix of all topics / HA unique_ids.
// Must be unique per device.
#define MQTT_NODE_ID              "esp32_irrigation"
#define MQTT_DEVICE_NAME          "Irrigation Controller"
#define MQTT_DEVICE_MODEL         "ESP32-C3"
#define MQTT_DEVICE_MANUFACTURER  "Espressif"
#define MQTT_PACKET_BUFFER_SIZE   2048  // discovery for 3 switches is ~1.2 KB

#define WIFI_CONNECT_TIMEOUT_MS   15000
#define MQTT_CONNECT_TIMEOUT_MS   5000
