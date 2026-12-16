#include <Arduino.h>
#include <esp_task_wdt.h>

#include "IrrigationMqttClient.h"
#include "RelayController.h"
#include "RetryBackoff.h"
#include "WifiConnector.h"
#include "config.h"

namespace {

constexpr uint32_t cRetryInitialDelayMs = 1000;
constexpr uint32_t cRetryMaxDelayMs = 60000;
constexpr uint32_t cHeartbeatIntervalMs = 30000;
// Short, so a waiting ON starts close to its RELAY_ON_MIN_GAP_MS.
constexpr uint32_t cLoopIdleDelayMs = 20;

constexpr uint8_t cRelayPins[RELAY_COUNT] = {RELAY_GPIO_1, RELAY_GPIO_2,
                                             RELAY_GPIO_3};

RelayController relays(cRelayPins, RELAY_ON_MIN_GAP_MS, RELAY_MAX_ON_MS);
bool statePublishPending = true;

void onRelayCommand(size_t relayIndex, bool on) {
  if (relays.request(relayIndex, on)) {
    statePublishPending = true;
  }
}

IrrigationMqttClient irrigationMqtt(MQTT_NODE_ID, onRelayCommand);
RetryBackoff wifiRetry(cRetryInitialDelayMs, cRetryMaxDelayMs);
RetryBackoff mqttRetry(cRetryInitialDelayMs, cRetryMaxDelayMs);
bool discoveryPublished = false;
uint32_t lastHeartbeatMs = 0;

// Relay safety must keep working while WiFi or MQTT is down: the state is
// published once the connection is back.
void serviceRelays() {
  if (relays.update(millis())) {
    statePublishPending = true;
  }
  esp_task_wdt_reset();
}

WifiConnector wifi(WIFI_CONNECT_TIMEOUT_MS, serviceRelays);

}  // namespace

void setup() {
  // Relays OFF first, before anything that can take time.
  relays.begin();

  Serial.begin(115200);
  delay(1000);
  Serial.println("Booting irrigation controller...");

  // Reboot instead of hanging silently: the controller must recover by itself.
  esp_task_wdt_init(WATCHDOG_TIMEOUT_S, true);
  enableLoopWDT();
}

void loop() {
  serviceRelays();
  const uint32_t nowMs = millis();

  if ((nowMs - lastHeartbeatMs) >= cHeartbeatIntervalMs) {
    Serial.printf("Heartbeat: wifi=%d mqtt=%d relays=%d%d%d uptime=%lu ms\n",
                  wifi.isConnected(), irrigationMqtt.isConnected(),
                  relays.isOn(0), relays.isOn(1), relays.isOn(2),
                  static_cast<unsigned long>(nowMs));
    lastHeartbeatMs = nowMs;
  }

  if (!wifi.isConnected() && !wifiRetry.isDue(nowMs)) {
    delay(cLoopIdleDelayMs);
    return;
  }
  if (!wifi.ensureConnected()) {
    mqttRetry.reset();
    wifiRetry.schedule("WiFi");
    delay(cLoopIdleDelayMs);
    return;
  }
  wifiRetry.reset();

  if (!irrigationMqtt.isConnected()) {
    if (!mqttRetry.isDue(nowMs)) {
      delay(cLoopIdleDelayMs);
      return;
    }
    const bool connected = irrigationMqtt.connect(MQTT_CONNECT_TIMEOUT_MS);
    esp_task_wdt_reset();
    if (!connected) {
      mqttRetry.schedule("MQTT");
      delay(cLoopIdleDelayMs);
      return;
    }
    mqttRetry.reset();
    discoveryPublished = false;
    statePublishPending = true;
  }

  irrigationMqtt.loop();

  if (!discoveryPublished) {
    discoveryPublished = irrigationMqtt.publishDiscovery();
  }
  if (discoveryPublished && statePublishPending &&
      irrigationMqtt.publishState(relays)) {
    statePublishPending = false;
  }

  delay(cLoopIdleDelayMs);
}
