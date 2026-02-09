/*
 * Status LED Module Implementation
 */

#include "led.h"
#include "config.h"
#include "state.h"
#include <Arduino.h>

void setupLED() {
  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, LOW);
  DEBUG_PRINTLN("[LED] Status LED initialized on GPIO4");
}

void updateStatusLED() {
  // LED Blink Pattern System:
  // - Off mode: LED completely off
  // - Idle: Single slow blink every 2 seconds
  // - Heating: Double blink pattern (blink-blink-pause)
  // - Cooling: Triple blink pattern (blink-blink-blink-pause)
  // - Fan Only: Steady on

  unsigned long currentMillis = millis();

  // Determine target blink count based on current action
  int targetBlinks = 0;
  bool steadyOn = false;

  if (!state.powerOn || state.mode == "off") {
    // Off mode: LED completely off
    targetBlinks = 0;
    digitalWrite(STATUS_LED_PIN, LOW);
    state.ledBlinkCount = 0;
    state.ledPhase = 0;
    state.ledState = false;
    return;
  }
  else if (state.mode == "fan_only") {
    // Fan only: Steady on
    steadyOn = true;
    digitalWrite(STATUS_LED_PIN, HIGH);
    return;
  }
  else if (state.action == "idle") {
    // Idle: Single blink
    targetBlinks = 1;
  }
  else if (state.action == "heating") {
    // Heating: Double blink
    targetBlinks = 2;
  }
  else if (state.action == "cooling" || state.action == "pump_only") {
    // Cooling: Triple blink
    targetBlinks = 3;
  }
  else if (state.action == "fan") {
    // Fan only action (should be caught above, but just in case)
    steadyOn = true;
    digitalWrite(STATUS_LED_PIN, HIGH);
    return;
  }

  // Execute blink pattern
  unsigned long elapsed = currentMillis - state.ledLastUpdate;

  if (state.ledPhase == 0) {
    // LED ON phase
    if (elapsed >= LED_BLINK_ON_TIME) {
      digitalWrite(STATUS_LED_PIN, LOW);
      state.ledState = false;
      state.ledPhase = 1;
      state.ledLastUpdate = currentMillis;
    } else if (!state.ledState) {
      digitalWrite(STATUS_LED_PIN, HIGH);
      state.ledState = true;
    }
  }
  else if (state.ledPhase == 1) {
    // LED OFF phase (between blinks)
    if (elapsed >= LED_BLINK_OFF_TIME) {
      state.ledBlinkCount++;
      if (state.ledBlinkCount < targetBlinks) {
        // More blinks in pattern
        state.ledPhase = 0;
        state.ledLastUpdate = currentMillis;
      } else {
        // Pattern complete, enter pause
        state.ledPhase = 2;
        state.ledLastUpdate = currentMillis;
      }
    }
  }
  else if (state.ledPhase == 2) {
    // Pause between pattern repeats
    if (elapsed >= LED_PATTERN_PAUSE) {
      state.ledBlinkCount = 0;
      state.ledPhase = 0;
      state.ledLastUpdate = currentMillis;
    }
  }
}
