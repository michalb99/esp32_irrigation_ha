#include "RelayController.h"

namespace {
constexpr uint8_t cRelayOnLevel = LOW;  // active-LOW relay module
constexpr uint8_t cRelayOffLevel = HIGH;
}  // namespace

RelayController::RelayController(const uint8_t (&pins)[RELAY_COUNT],
                                 uint32_t minOnGapMs, uint32_t maxOnMs)
    : minOnGapMs_(minOnGapMs), maxOnMs_(maxOnMs) {
  for (size_t i = 0; i < RELAY_COUNT; ++i) {
    pins_[i] = pins[i];
  }
}

void RelayController::begin() {
  for (const uint8_t pin : pins_) {
    // Output latch HIGH (relay OFF) before the pin starts driving.
    digitalWrite(pin, cRelayOffLevel);
    pinMode(pin, OUTPUT);
    digitalWrite(pin, cRelayOffLevel);
  }
}

bool RelayController::request(size_t index, bool on) {
  if (index >= RELAY_COUNT) {
    return false;
  }
  if (on) {
    if (!on_[index] && pendingOnSeq_[index] == 0) {
      pendingOnSeq_[index] = nextSeq_++;
    }
    return false;
  }
  pendingOnSeq_[index] = 0;
  if (!on_[index]) {
    return false;
  }
  set(index, false, millis());
  return true;
}

bool RelayController::update(uint32_t nowMs) {
  bool changed = false;

  for (size_t i = 0; i < RELAY_COUNT; ++i) {
    if (on_[i] && nowMs - onSinceMs_[i] >= maxOnMs_) {
      Serial.printf("Relay %u safety timeout (%lu min) - forcing OFF\n",
                    static_cast<unsigned>(i + 1),
                    static_cast<unsigned long>(maxOnMs_ / 60000UL));
      set(i, false, nowMs);
      changed = true;
    }
  }

  // At most one ON per call; the next one waits for its gap.
  size_t next = RELAY_COUNT;
  for (size_t i = 0; i < RELAY_COUNT; ++i) {
    if (pendingOnSeq_[i] != 0 &&
        (next == RELAY_COUNT || pendingOnSeq_[i] < pendingOnSeq_[next])) {
      next = i;
    }
  }
  if (next < RELAY_COUNT && (!anyOnYet_ || nowMs - lastOnMs_ >= minOnGapMs_)) {
    pendingOnSeq_[next] = 0;
    set(next, true, nowMs);
    anyOnYet_ = true;
    lastOnMs_ = nowMs;
    changed = true;
  }

  return changed;
}

void RelayController::set(size_t index, bool on, uint32_t nowMs) {
  on_[index] = on;
  onSinceMs_[index] = nowMs;
  digitalWrite(pins_[index], on ? cRelayOnLevel : cRelayOffLevel);
  Serial.printf("Relay %u -> %s\n", static_cast<unsigned>(index + 1),
                on ? "ON" : "OFF");
}
