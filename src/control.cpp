/*
 * Climate Control Module Implementation
 */

#include "control.h"
#include "config.h"
#include "state.h"
#include <Arduino.h>

// Forward declaration for MQTT publish (defined in mqtt.cpp)
extern void publishState();

void setupControl() {
  // Initialize heater relay
  pinMode(RELAY_HEATER_PIN, OUTPUT);
  digitalWrite(RELAY_HEATER_PIN, LOW);

  // Configure PWM on GPIO17 for fan control
  ledcSetup(FAN_PWM_CHANNEL, FAN_PWM_FREQ, FAN_PWM_RESOLUTION);
  ledcAttachPin(RELAY_FAN_PIN, FAN_PWM_CHANNEL);
  ledcWrite(FAN_PWM_CHANNEL, 0);  // Start with fan off (no pull-down)
  DEBUG_PRINTLN("[Control] PWM fan control initialized on GPIO17");

  // Configure PWM on GPIO16 for pump control
  ledcSetup(PUMP_PWM_CHANNEL, FAN_PWM_FREQ, FAN_PWM_RESOLUTION);
  ledcAttachPin(RELAY_COOLER_PIN, PUMP_PWM_CHANNEL);
  ledcWrite(PUMP_PWM_CHANNEL, 0);  // Start with pump off (no pull-down)
  DEBUG_PRINTLN("[Control] PWM pump control initialized on GPIO16");

  setFanSpeed(0); // Start with fan off
}

void controlHeaterCooler() {
  String previousAction = state.action;
  int targetFanSpeed = state.fanSpeed; // Will be updated based on mode

  // Safety: Disable heating/cooling if temperature sensor has failed
  if (state.tempSensorFailed) {
    digitalWrite(RELAY_HEATER_PIN, LOW);
    setPumpState(false);
    targetFanSpeed = 0;
    state.action = "sensor_error";
    // Only call setFanSpeed if speed changed
    if (targetFanSpeed != state.previousFanSpeed) {
      setFanSpeed(targetFanSpeed);
      state.previousFanSpeed = targetFanSpeed;
    }
    if (state.action != previousAction) {
      DEBUG_PRINTLN("[Control] SAFETY: Sensor failed, all heating/cooling disabled");
      publishState();
    }
    return;
  }

  if (!state.powerOn || state.mode == "off") {
    // Turn everything off
    digitalWrite(RELAY_HEATER_PIN, LOW);
    setPumpState(false);
    // Fan controlled by setFanSpeed below
    state.action = "idle";
    targetFanSpeed = 0;
  }
  else if (state.mode == "heat") {
    // Heating mode
    setPumpState(false);
    // Fan controlled by setFanSpeed below
    targetFanSpeed = 0;

    if (state.currentTemp < state.targetTemp - TEMP_HYSTERESIS) {
      digitalWrite(RELAY_HEATER_PIN, HIGH);
      state.action = "heating";
    }
    else if (state.currentTemp > state.targetTemp + TEMP_HYSTERESIS) {
      digitalWrite(RELAY_HEATER_PIN, LOW);
      state.action = "idle";
    }
    // else maintain current state (hysteresis)
  }
  else if (state.mode == "cool") {
    // Cooling mode with variable fan speed based on temperature delta
    digitalWrite(RELAY_HEATER_PIN, LOW);

    if (state.currentTemp > state.targetTemp + TEMP_HYSTERESIS) {
      // Calculate temperature delta for emergency override
      float tempDelta = state.currentTemp - state.targetTemp;

      // Check humidity - disable evaporative cooling if too high
      if (state.currentHumidity > HUMIDITY_THRESHOLD) {
        // High humidity - fan-only mode (no evaporative cooling)
        setPumpState(false);
        state.action = "fan_only_high_humidity";
        targetFanSpeed = FAN_SPEED_HIGH_HUMIDITY;
        DEBUG_PRINTF("[Humidity Control] Humidity %.1f%% exceeds threshold - fan-only mode\n",
                     state.currentHumidity);
      } else {
        // Humidity is acceptable for evaporative cooling

        // Pump cycling protection: Check if pump can turn ON
        bool canTurnPumpOn = true;
        if (!state.pumpState) {  // Pump is currently OFF
          unsigned long timeSincePumpOff = millis() - state.pumpOffTime;

          // Emergency override: if temp delta is extreme, allow immediate restart
          if (tempDelta > PUMP_EMERGENCY_DELTA) {
            DEBUG_PRINTLN("[Pump Protection] Emergency override - temp delta exceeds threshold");
            canTurnPumpOn = true;
          }
          // Normal case: require minimum OFF time
          else if (timeSincePumpOff < PUMP_MIN_OFF_TIME) {
            canTurnPumpOn = false;
            DEBUG_PRINTF("[Pump Protection] Pump must remain OFF for %.1f more seconds\n",
                         (PUMP_MIN_OFF_TIME - timeSincePumpOff) / 1000.0);
          }
        }

        if (canTurnPumpOn) {
          setPumpState(true);
        }
        state.action = "cooling";

        // Determine max delta based on fan mode (using configurable values)
        float maxDelta;
        if (state.fanMode == "quiet") {
          maxDelta = state.quietDelta;
        } else if (state.fanMode == "blast") {
          maxDelta = state.blastDelta;
        } else { // normal (default/auto)
          maxDelta = state.normalDelta;
        }

        // Map temperature delta to fan speed using the selected max delta
        // Linear interpolation: fanSpeed = (tempDelta / maxDelta) * 100
        // Minimum 10% fan speed while pump is actively cooling
        if (tempDelta >= maxDelta) {
          targetFanSpeed = 100;
        } else if (tempDelta <= 0.0) {
          targetFanSpeed = 10;  // Maintain 10% minimum while pump is on
        } else {
          // Linear mapping: fanSpeed = (tempDelta / maxDelta) * 100
          // Ensure minimum 10% even for small deltas
          targetFanSpeed = max(10, (int)((tempDelta / maxDelta) * 100.0));
        }
        // Update state.fanSpeed to match calculated value
        state.fanSpeed = targetFanSpeed;
      }  // End humidity check else block
    }
    else if (state.currentTemp < state.targetTemp - TEMP_HYSTERESIS_PUMP) {
      // Second stage: temp dropped far enough, turn pump off completely
      // Pump cycling protection: Check if pump can turn OFF
      bool canTurnPumpOff = true;
      if (state.pumpState) {  // Pump is currently ON
        unsigned long timeSincePumpOn = millis() - state.pumpOnTime;
        if (timeSincePumpOn < PUMP_MIN_ON_TIME) {
          canTurnPumpOff = false;
          DEBUG_PRINTF("[Pump Protection] Pump must remain ON for %.1f more seconds\n",
                       (PUMP_MIN_ON_TIME - timeSincePumpOn) / 1000.0);
        }
      }

      if (canTurnPumpOff) {
        setPumpState(false);
        state.action = "idle";
        targetFanSpeed = 0;
      } else {
        // Keep pump on, transition to pump_only mode
        setPumpState(true);
        state.action = "pump_only";
        targetFanSpeed = 0;
      }
    }
    else if (state.currentTemp < state.targetTemp - TEMP_HYSTERESIS) {
      // First stage: turn fan off but keep pump running (slowing down cooling)
      setPumpState(true); // Explicitly keep pump ON
      state.action = "pump_only";
      targetFanSpeed = 0;
    }
    // else maintain current state (hysteresis) - keep current action and speeds
  }
  else if (state.mode == "fan_only") {
    // Fan only mode: run fan at user-set speed, no heating or cooling
    digitalWrite(RELAY_HEATER_PIN, LOW);
    setPumpState(false);
    state.action = "fan";
    // Use the fan speed set by user via MQTT or fan mode preset
    targetFanSpeed = state.fanSpeed;
    // Default to normal preset if not set, and update state.fanSpeed
    if (targetFanSpeed == 0) {
      targetFanSpeed = state.normalSpeed;
      state.fanSpeed = state.normalSpeed;  // Update state to match
    }
  }

  // Only call setFanSpeed if the speed has actually changed
  if (targetFanSpeed != state.previousFanSpeed) {
    setFanSpeed(targetFanSpeed);
    state.previousFanSpeed = targetFanSpeed;
  }

  if (state.action != previousAction) {
    DEBUG_PRINTF("[Control] Action changed to: %s\n", state.action.c_str());
    DEBUG_PRINTF("[Control] Heater:%d (PWM-based pump and fan control active)\n",
                 digitalRead(RELAY_HEATER_PIN));
    publishState(); // Publish immediately on action change
  }
}

void setFanSpeed(int speedPercent) {
  if (speedPercent < 0) speedPercent = 0;
  if (speedPercent > 100) speedPercent = 100;

  // Note: state.fanSpeed is already set by the caller, so we update the hardware
  // We don't set state.fanSpeed here to avoid conflicts

  // NPN transistor with pull-up resistor (tested 2026-02-01)
  // Circuit: GPIO17 → 1kΩ → 10µF → 100kΩ → 2N2222 base, collector → 10kΩ pull-up → VCC
  // Wall circuit has high impedance, requires 10kΩ pull-up to maintain proper idle voltage
  // Higher PWM = transistor ON more = pulls down more = lower FAN voltage = HIGHER fan speed
  //
  // Tested PWM mapping (final calibration 2026-02-01):
  // - PWM 0 → 5.70V (fan OFF)
  // - PWM 53 → 3.30V (fan 10% - absolute slowest)
  // - PWM 62 → 1.12V (fan 100% - absolute fastest)

  int pwmValue;
  if (speedPercent == 0) {
    pwmValue = 0;  // Fan OFF (5.70V on FAN pin)
  } else if (speedPercent < 10) {
    // Map 1-9% to PWM 1-52 (below minimum operating speed)
    pwmValue = map(speedPercent, 1, 9, 1, 52);
  } else {
    // Map 10-100% fan speed to PWM 53-62 (calibrated usable range)
    pwmValue = map(speedPercent, 10, 100, 53, 62);
  }

  ledcWrite(FAN_PWM_CHANNEL, pwmValue);

  // Calculate expected FAN pin voltage based on measured values
  // Linear interpolation between measured points for debug output
  float expectedVoltage;
  if (pwmValue == 0) {
    expectedVoltage = 5.70;  // Measured: PWM 0
  } else if (pwmValue <= 53) {
    // Interpolate between PWM 0 (5.70V) and PWM 53 (3.30V)
    expectedVoltage = 5.70 - ((pwmValue / 53.0) * (5.70 - 3.30));
  } else if (pwmValue <= 62) {
    // Interpolate between PWM 53 (3.30V) and PWM 62 (1.12V)
    expectedVoltage = 3.30 - (((pwmValue - 53) / 9.0) * (3.30 - 1.12));
  } else {
    // Above PWM 62, extrapolate linearly (should not be used in normal operation)
    expectedVoltage = 1.12 - (((pwmValue - 62) / 193.0) * (1.12 - 0.00));
  }

  DEBUG_PRINTF("[Fan] Speed set to %d%% (PWM: %d/255, expected FAN voltage: %.2fV)\n",
               speedPercent, pwmValue, expectedVoltage);
}

void setPumpState(bool pumpOn) {
  // PWM method: Pull PUMP pin down to ~2.9V when ON, release to 4.6V when OFF
  // Based on measurements: Pump OFF = 4.6V, Pump ON = 2.89V
  // PWM ~67% should achieve approximately 2.9V pull-down
  int pwmValue = pumpOn ? PUMP_ON_PWM : 0;
  int currentPwm = ledcRead(PUMP_PWM_CHANNEL);

  // Only update and log if state actually changed
  if (currentPwm == pwmValue) {
    return; // No change, skip update
  }

  ledcWrite(PUMP_PWM_CHANNEL, pwmValue);

  // Track pump state timing for cycling protection
  if (pumpOn && !state.pumpState) {
    // Pump turning ON
    state.pumpOnTime = millis();
    DEBUG_PRINTF("[Pump] Turned ON at %lu ms\n", state.pumpOnTime);
  } else if (!pumpOn && state.pumpState) {
    // Pump turning OFF
    state.pumpOffTime = millis();
    unsigned long onDuration = state.pumpOffTime - state.pumpOnTime;
    DEBUG_PRINTF("[Pump] Turned OFF at %lu ms (was on for %lu ms / %.1f min)\n",
                 state.pumpOffTime, onDuration, onDuration / 60000.0);
  }
  state.pumpState = pumpOn;

  // Calculate expected PUMP pin voltage for debugging
  // NOTE: This is a linear approximation. Actual voltage depends on RC filter time constant.
  // PWM 0% = 4.6V (pump off), PWM 67% = ~2.2V (pump on)
  float expectedVoltage = 4.6 - (pwmValue / 255.0) * 3.3;

  DEBUG_PRINTF("[Pump] State set to %s (PWM: %d/255, expected PUMP voltage: %.2fV)\n",
               pumpOn ? "ON" : "OFF", pwmValue, expectedVoltage);
}
