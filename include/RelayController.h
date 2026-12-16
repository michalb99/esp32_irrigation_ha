#pragma once

#include <Arduino.h>

#include "config.h"

// Drives RELAY_COUNT active-LOW relays (GPIO LOW = relay energised).
//
// Safety rules, enforced in update():
//   - Successive ON activations are at least minOnGapMs apart (inrush current
//     when several zones start together). An ON request that comes too early
//     waits; requests are served in the order they arrived.
//   - A relay that stays ON for maxOnMs is forced OFF.
// OFF requests act immediately and cancel a waiting ON of the same relay.
class RelayController {
 public:
  RelayController(const uint8_t (&pins)[RELAY_COUNT], uint32_t minOnGapMs,
                  uint32_t maxOnMs);

  // Sets every relay OFF, then makes the pins outputs, so they never pulse ON.
  void begin();

  // Returns true if a relay changed state now (OFF only; ON happens in update()).
  bool request(size_t index, bool on);

  // Call often. Returns true if any relay changed state.
  bool update(uint32_t nowMs);

  bool isOn(size_t index) const { return on_[index]; }

 private:
  void set(size_t index, bool on, uint32_t nowMs);

  uint8_t pins_[RELAY_COUNT];
  uint32_t minOnGapMs_;
  uint32_t maxOnMs_;

  bool on_[RELAY_COUNT] = {};
  uint32_t onSinceMs_[RELAY_COUNT] = {};
  // Waiting ON requests: 0 = none, otherwise its arrival order (lowest first).
  uint32_t pendingOnSeq_[RELAY_COUNT] = {};
  uint32_t nextSeq_ = 1;
  bool anyOnYet_ = false;  // the first ON never waits
  uint32_t lastOnMs_ = 0;
};
