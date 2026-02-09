/*
 * Button Control Module Implementation
 * Handles UP, DOWN, and MODE button inputs with debouncing
 */

#include "buttons.h"
#include "config.h"
#include "state.h"
#include "display.h"

// Forward declarations for MQTT publish (defined in mqtt.cpp)
extern void publishState();

// Button debounce state
struct ButtonDebounce {
  unsigned long lastPressTime = 0;
  unsigned long pressStartTime = 0;
  bool isPressed = false;
  bool longPressTriggered = false;
};

static ButtonDebounce upButton;
static ButtonDebounce downButton;
static ButtonDebounce modeButton;

// Helper function to read and debounce a button
ButtonState readButton(int pin, ButtonDebounce& debounce) {
  bool currentState = (digitalRead(pin) == LOW); // Active LOW (using internal pull-up)
  unsigned long now = millis();

  if (currentState && !debounce.isPressed) {
    // Button just pressed
    if (now - debounce.lastPressTime > BUTTON_DEBOUNCE_MS) {
      debounce.isPressed = true;
      debounce.pressStartTime = now;
      debounce.longPressTriggered = false;
      debounce.lastPressTime = now;
    }
  } else if (!currentState && debounce.isPressed) {
    // Button just released
    debounce.isPressed = false;
    if (!debounce.longPressTriggered) {
      return BUTTON_PRESSED; // Short press
    }
  } else if (currentState && debounce.isPressed) {
    // Button held down
    if (!debounce.longPressTriggered &&
        (now - debounce.pressStartTime > BUTTON_LONG_PRESS_MS)) {
      debounce.longPressTriggered = true;
      return BUTTON_LONG_PRESS;
    }
  }

  return BUTTON_RELEASED;
}

void setupButtons() {
  // Initialize button pins with internal pull-up resistors
  pinMode(BUTTON_UP_PIN, INPUT_PULLUP);
  pinMode(BUTTON_DOWN_PIN, INPUT_PULLUP);
  pinMode(BUTTON_MODE_PIN, INPUT_PULLUP);

  DEBUG_PRINTLN("[Buttons] Button pins initialized with internal pull-ups");
}

void processButtons() {
  // Read button states
  ButtonState upState = readButton(BUTTON_UP_PIN, upButton);
  ButtonState downState = readButton(BUTTON_DOWN_PIN, downButton);
  ButtonState modeState = readButton(BUTTON_MODE_PIN, modeButton);

  // Handle UP button (increase target temperature)
  if (upState == BUTTON_PRESSED) {
    state.targetTemp += TEMP_ADJUST_STEP;
    // Reasonable limits
    if (state.targetTemp > 35.0) state.targetTemp = 35.0;

    DEBUG_PRINTF("[Buttons] UP pressed - Target temp: %.1f°C\n", state.targetTemp);
    displayMessage("Temp UP");
    publishState(); // Publish immediately to MQTT
  }

  // Handle DOWN button (decrease target temperature)
  if (downState == BUTTON_PRESSED) {
    state.targetTemp -= TEMP_ADJUST_STEP;
    // Reasonable limits
    if (state.targetTemp < 10.0) state.targetTemp = 10.0;

    DEBUG_PRINTF("[Buttons] DOWN pressed - Target temp: %.1f°C\n", state.targetTemp);
    displayMessage("Temp DOWN");
    publishState(); // Publish immediately to MQTT
  }

  // Handle MODE button (cycle through modes)
  if (modeState == BUTTON_PRESSED) {
    // Cycle through modes: off -> heat -> cool -> fan_only -> off
    if (!state.powerOn || state.mode == "off") {
      state.powerOn = true;
      state.mode = "heat";
      displayMessage("Mode: HEAT");
    } else if (state.mode == "heat") {
      state.mode = "cool";
      displayMessage("Mode: COOL");
    } else if (state.mode == "cool") {
      state.mode = "fan_only";
      displayMessage("Mode: FAN");
    } else if (state.mode == "fan_only") {
      state.powerOn = false;
      state.mode = "off";
      displayMessage("Mode: OFF");
    }

    DEBUG_PRINTF("[Buttons] MODE pressed - Mode: %s (Power: %s)\n",
                 state.mode.c_str(), state.powerOn ? "ON" : "OFF");
    publishState(); // Publish immediately to MQTT
  }

  // Handle MODE button long press (cycle fan modes in cool/fan_only)
  if (modeState == BUTTON_LONG_PRESS) {
    if (state.mode == "cool" || state.mode == "fan_only") {
      // Cycle through fan modes: quiet -> normal -> blast -> quiet
      if (state.fanMode == "quiet") {
        state.fanMode = "normal";
      } else if (state.fanMode == "normal") {
        state.fanMode = "blast";
      } else {
        state.fanMode = "quiet";
      }

      String msg = "Fan: ";
      msg += state.fanMode.c_str();
      displayMessage(msg.c_str());

      DEBUG_PRINTF("[Buttons] MODE long press - Fan mode: %s\n", state.fanMode.c_str());
      publishState(); // Publish immediately to MQTT
    }
  }
}
