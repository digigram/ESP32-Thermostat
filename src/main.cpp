/*
 * ESP32 Thermostat with Heater and Cooler Control
 * - HomeAssistant integration via MQTT
 * - Dallas Temperature sensor
 * - Relay control for heater and cooler
 * - Digital potentiometer for fan speed control
 *
 * PlatformIO C++ Project Structure
 */

#include <Arduino.h>
#include "config.h"
#include "state.h"
#include "mqtt.h"
#include "temperature.h"
#include "control.h"
#include "led.h"
#include "display.h"
#include "buttons.h"

// Global state instance
ThermostatState state;

void setup() {
  Serial.begin(BAUD_RATE);
  DEBUG_PRINTLN("\n\n=== ESP32 Thermostat Starting ===");

  // Initialize all subsystems
  setupControl();
  setupLED();
  setupDisplay();
  setupButtons();
  setupTemperature();
  setupWiFi();
  setupMQTT();

  DEBUG_PRINTLN("=== Setup Complete ===\n");
}

void loop() {
  // Process MQTT (handles reconnection and message processing)
  processMQTT();

  // Process button inputs
  processButtons();

  // Read temperature periodically
  if (millis() - state.lastTempRead >= TEMP_READ_INTERVAL) {
    readTemperature();
    state.lastTempRead = millis();
  }

  // Control heater/cooler based on temperature
  controlHeaterCooler();

  // Update status LED
  updateStatusLED();

  // Update OLED display periodically
  if (millis() - state.lastDisplayUpdate >= DISPLAY_UPDATE_INTERVAL) {
    updateDisplay();
    state.lastDisplayUpdate = millis();
  }

  // Publish state to MQTT periodically
  if (millis() - state.lastMqttPublish >= MQTT_PUBLISH_INTERVAL) {
    publishState();
    state.lastMqttPublish = millis();
  }
}
