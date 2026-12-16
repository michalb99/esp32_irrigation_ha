#pragma once

#include <Arduino.h>

#include "HaMqttClient.h"
#include "RelayController.h"
#include "config.h"

// Irrigation-specific Home Assistant entities on top of esp32_ha_kit's
// HaMqttClient: one switch per relay ("Greenhouse 1", "Greenhouse 2",
// "Outside"; HA puts the device name in front).
class IrrigationMqttClient {
 public:
  // Called from loop() (inside mqtt.loop()) for every valid command.
  using CommandHandler = void (*)(size_t relayIndex, bool on);

  IrrigationMqttClient(const char* nodeId, CommandHandler onCommand);

  // Connects, deletes any retained command, then subscribes to the command
  // topics. Returns false (and disconnects) if a subscription fails.
  bool connect(uint32_t timeoutMs);
  void loop();
  bool isConnected();
  bool publishDiscovery();
  bool publishState(const RelayController& relays);

 private:
  void onMessage(const char* topic, const uint8_t* payload,
                 unsigned int length);

  HaMqttClient mqtt_;
  CommandHandler onCommand_;
  String commandTopics_[RELAY_COUNT];
};
