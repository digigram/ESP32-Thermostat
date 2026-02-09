/*
 * Thermostat State Management
 * Global state structure definition
 */

#ifndef STATE_H
#define STATE_H

#include <Arduino.h>

// State Variables
struct ThermostatState {
  float currentTemp = 20.0;
  float targetTemp = 20.0;
  float currentHumidity = 0.0;   // Current relative humidity (0-100%)
  String mode = "off";           // off, heat, cool, fan_only
  bool powerOn = false;
  String action = "idle";        // idle, heating, cooling, fan, pump_only, sensor_error, fan_only_high_humidity
  int fanSpeed = 0;              // 0-100%
  String fanMode = "normal";     // quiet, normal, blast (presets for fan_only mode)
  int previousFanSpeed = -1;     // Track previous fan speed to avoid spam
  unsigned long lastTempRead = 0;
  unsigned long lastMqttPublish = 0;
  unsigned long lastDisplayUpdate = 0; // Last OLED display update

  // LED status indicator state
  unsigned long ledLastUpdate = 0;
  int ledBlinkCount = 0;         // Current blink in pattern
  bool ledState = false;         // Current LED on/off state
  int ledPhase = 0;              // 0=on, 1=off, 2=pause

  // Configurable parameters for Cool mode (temperature delta mapping)
  float quietDelta = 20.0;       // Quiet: 0-20°C delta -> 0-100% fan
  float normalDelta = 15.0;      // Normal: 0-15°C delta -> 0-100% fan
  float blastDelta = 6.0;        // Blast: 0-6°C delta -> 0-100% fan

  // Configurable parameters for Fan_Only mode (fixed fan speeds)
  int quietSpeed = 10;           // Quiet: 10% fan speed
  int normalSpeed = 20;          // Normal: 20% fan speed
  int blastSpeed = 50;           // Blast: 50% fan speed

  // Temperature sensor error tracking
  int tempSensorFailCount = 0;   // Count consecutive sensor failures
  bool tempSensorFailed = false; // Sensor failure flag

  // MQTT reconnection tracking
  unsigned long lastMqttReconnectAttempt = 0; // Last MQTT reconnect attempt

  // Pump cycling protection
  unsigned long pumpOnTime = 0;      // When pump last turned on (millis)
  unsigned long pumpOffTime = 0;     // When pump last turned off (millis)
  bool pumpState = false;            // Current pump state (true = on, false = off)
};

// Global state instance (defined in main.cpp)
extern ThermostatState state;

#endif // STATE_H
