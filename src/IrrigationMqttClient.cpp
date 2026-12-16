#include "IrrigationMqttClient.h"

namespace {

const HaDeviceInfo cDevice = {
    MQTT_DEVICE_NAME,
    MQTT_DEVICE_MANUFACTURER,
    MQTT_DEVICE_MODEL,
    "esp32_irrigation_ha",
    "2.0.0",
};

// Entity i is relay i. The keys keep the unique_ids of the ESP-IDF version
// (<nodeId>_relayN), so Home Assistant updates the existing entities in place.
// No availability of their own: the device-wide last will covers them.
const HaEntity cEntities[RELAY_COUNT] = {
    {"switch", "relay1", "Greenhouse 1", "switch", nullptr, nullptr,
     "{{ value_json.relay1 }}", false, true},
    {"switch", "relay2", "Greenhouse 2", "switch", nullptr, nullptr,
     "{{ value_json.relay2 }}", false, true},
    {"switch", "relay3", "Outside", "switch", nullptr, nullptr,
     "{{ value_json.relay3 }}", false, true},
};

constexpr uint8_t cCommandQos = 1;

}  // namespace

IrrigationMqttClient::IrrigationMqttClient(const char* nodeId,
                                           CommandHandler onCommand)
    : mqtt_(nodeId, MQTT_PACKET_BUFFER_SIZE), onCommand_(onCommand) {
  // Mains powered: HA marks the zones unavailable as soon as the broker
  // notices the controller is gone.
  mqtt_.enableLastWill();
  for (size_t i = 0; i < RELAY_COUNT; ++i) {
    commandTopics_[i] = mqtt_.commandTopic(cEntities[i].key);
  }
  mqtt_.setCallback([this](char* topic, uint8_t* payload, unsigned int length) {
    onMessage(topic, payload, length);
  });
}

bool IrrigationMqttClient::connect(uint32_t timeoutMs) {
  if (!mqtt_.connect(timeoutMs)) {
    return false;
  }

  for (const String& topic : commandTopics_) {
    // PubSubClient does not report the retain flag, so a retained command
    // (e.g. a stale "ON") would act on every reconnect. An empty retained
    // message deletes it; the broker handles it before the subscription.
    if (!mqtt_.publish(topic.c_str(), "", true)) {
      Serial.printf("Failed to clear retained command on %s\n", topic.c_str());
    }
    if (!mqtt_.subscribe(topic.c_str(), cCommandQos)) {
      Serial.printf("Failed to subscribe to %s\n", topic.c_str());
      mqtt_.disconnect();
      return false;
    }
    Serial.printf("Subscribed to %s\n", topic.c_str());
  }
  return true;
}

void IrrigationMqttClient::loop() { mqtt_.loop(); }

bool IrrigationMqttClient::isConnected() { return mqtt_.isConnected(); }

bool IrrigationMqttClient::publishDiscovery() {
  // No expire_after: switches do not support it.
  if (!mqtt_.publishDeviceDiscovery(cDevice, cEntities)) {
    return false;
  }
  Serial.println("Published device discovery payload");
  return true;
}

bool IrrigationMqttClient::publishState(const RelayController& relays) {
  HaStatePayload state;
  for (size_t i = 0; i < RELAY_COUNT; ++i) {
    state.addText(cEntities[i].key, relays.isOn(i) ? "ON" : "OFF");
  }
  return mqtt_.publishState(state);
}

void IrrigationMqttClient::onMessage(const char* topic, const uint8_t* payload,
                                     unsigned int length) {
  for (size_t i = 0; i < RELAY_COUNT; ++i) {
    if (commandTopics_[i] != topic) {
      continue;
    }
    // Empty: our own clearing of a retained command, not a command.
    if (length == 0) {
      return;
    }
    // Like the ESP-IDF version: anything other than "ON" switches the zone
    // OFF, the safe direction for irrigation.
    const bool on = length == 2 && strncasecmp(
                                       reinterpret_cast<const char*>(payload),
                                       "ON", 2) == 0;
    Serial.printf("Relay %u command -> %s\n", static_cast<unsigned>(i + 1),
                  on ? "ON" : "OFF");
    onCommand_(i, on);
    return;
  }
}
