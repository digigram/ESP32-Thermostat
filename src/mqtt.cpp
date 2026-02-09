/*
 * MQTT and WiFi Module Implementation
 */

#include "mqtt.h"
#include "config.h"
#include "state.h"
#include "control.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// WiFi and MQTT clients
static WiFiClient espClient;
static PubSubClient mqttClient(espClient);

// Forward declaration of callback
void mqttCallback(char* topic, byte* payload, unsigned int length);

void setupWiFi() {
  DEBUG_PRINTF("\n[WiFi] Connecting to SSID: %s\n", WIFI_SSID);
  DEBUG_PRINTF("[WiFi] Password length: %d\n", strlen(WIFI_PASS));

  // Disconnect any previous connection
  WiFi.disconnect(true);
  delay(1000);

  // Set WiFi mode to station (client)
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // Disable modem sleep for better responsiveness on wall power
  WiFi.setAutoReconnect(true);

  // Begin connection
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    DEBUG_PRINT(".");
    attempts++;

    // Print detailed status every 10 attempts
    if (attempts % 10 == 0) {
      wl_status_t status = WiFi.status();
      DEBUG_PRINTF("\n[WiFi] Status code: %d (", status);
      switch(status) {
        case WL_NO_SHIELD: DEBUG_PRINT("NO_SHIELD"); break;
        case WL_IDLE_STATUS: DEBUG_PRINT("IDLE"); break;
        case WL_NO_SSID_AVAIL: DEBUG_PRINT("NO_SSID_AVAILABLE"); break;
        case WL_SCAN_COMPLETED: DEBUG_PRINT("SCAN_COMPLETED"); break;
        case WL_CONNECT_FAILED: DEBUG_PRINT("CONNECT_FAILED"); break;
        case WL_CONNECTION_LOST: DEBUG_PRINT("CONNECTION_LOST"); break;
        case WL_DISCONNECTED: DEBUG_PRINT("DISCONNECTED"); break;
        default: DEBUG_PRINT("UNKNOWN"); break;
      }
      DEBUG_PRINTLN(")");
    }
  }

  if (WiFi.status() == WL_CONNECTED) {
    DEBUG_PRINTF("\n[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
    DEBUG_PRINTF("[WiFi] Signal strength: %d dBm\n", WiFi.RSSI());
  } else {
    DEBUG_PRINTLN("\n[WiFi] Failed to connect after 20 seconds!");
    DEBUG_PRINTF("[WiFi] Final status: %d\n", WiFi.status());
  }
}

void setupMQTT() {
  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setBufferSize(1024); // Increase buffer for JSON payloads
  reconnectMQTT();
}

void reconnectMQTT() {
  // Non-blocking single connection attempt (called periodically from loop)
  DEBUG_PRINTF("[MQTT] Connecting to %s:%d...", MQTT_SERVER, MQTT_PORT);

  // Try connection with or without credentials
  bool connected = false;
  if (strlen(MQTT_USER) > 0) {
    DEBUG_PRINTF(" (user: %s)", MQTT_USER);
    connected = mqttClient.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS);
  } else {
    DEBUG_PRINT(" (anonymous)");
    connected = mqttClient.connect(MQTT_CLIENT_ID);
  }

  if (connected) {
    DEBUG_PRINTLN(" connected!");

    // Subscribe to command topics
    mqttClient.subscribe(MQTT_MODE_CMD_TOPIC);
    mqttClient.subscribe(MQTT_TEMP_CMD_TOPIC);
    mqttClient.subscribe(MQTT_POWER_CMD_TOPIC);
    mqttClient.subscribe(MQTT_FAN_CMD_TOPIC);
    mqttClient.subscribe(MQTT_FAN_MODE_CMD_TOPIC);

    // Subscribe to configuration command topics
    mqttClient.subscribe(MQTT_CFG_QUIET_DELTA_CMD);
    mqttClient.subscribe(MQTT_CFG_NORMAL_DELTA_CMD);
    mqttClient.subscribe(MQTT_CFG_BLAST_DELTA_CMD);
    mqttClient.subscribe(MQTT_CFG_QUIET_SPEED_CMD);
    mqttClient.subscribe(MQTT_CFG_NORMAL_SPEED_CMD);
    mqttClient.subscribe(MQTT_CFG_BLAST_SPEED_CMD);

    // Publish discovery config for HomeAssistant
    publishDiscoveryConfig();

    // Publish initial state
    publishState();

    // Publish configuration state
    publishConfigState();

  } else {
    int errorCode = mqttClient.state();
    DEBUG_PRINTF(" failed! Error: %d (", errorCode);
    switch(errorCode) {
      case -4: DEBUG_PRINT("MQTT_CONNECTION_TIMEOUT"); break;
      case -3: DEBUG_PRINT("MQTT_CONNECTION_LOST"); break;
      case -2: DEBUG_PRINT("MQTT_CONNECT_FAILED"); break;
      case -1: DEBUG_PRINT("MQTT_DISCONNECTED"); break;
      case 1: DEBUG_PRINT("MQTT_BAD_PROTOCOL"); break;
      case 2: DEBUG_PRINT("MQTT_BAD_CLIENT_ID"); break;
      case 3: DEBUG_PRINT("MQTT_UNAVAILABLE"); break;
      case 4: DEBUG_PRINT("MQTT_BAD_CREDENTIALS"); break;
      case 5: DEBUG_PRINT("MQTT_UNAUTHORIZED"); break;
      default: DEBUG_PRINT("UNKNOWN"); break;
    }
    DEBUG_PRINTLN(")");
    DEBUG_PRINTF("[MQTT] Will retry in %d seconds\n", MQTT_RECONNECT_INTERVAL / 1000);
  }
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message;
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  DEBUG_PRINTF("[MQTT] Message on %s: %s\n", topic, message.c_str());

  bool needsControlUpdate = false;

  if (String(topic) == MQTT_MODE_CMD_TOPIC) {
    state.mode = message;
    // Set powerOn when mode is not "off"
    if (state.mode != "off") {
      state.powerOn = true;
    }
    DEBUG_PRINTF("[Control] Mode set to: %s\n", state.mode.c_str());
    needsControlUpdate = true;
  }
  else if (String(topic) == MQTT_TEMP_CMD_TOPIC) {
    state.targetTemp = message.toFloat();
    DEBUG_PRINTF("[Control] Target temperature set to: %.1f°C\n", state.targetTemp);
    needsControlUpdate = true;
  }
  else if (String(topic) == MQTT_POWER_CMD_TOPIC) {
    state.powerOn = (message == "ON");
    if (!state.powerOn) {
      state.mode = "off";
    }
    DEBUG_PRINTF("[Control] Power: %s\n", state.powerOn ? "ON" : "OFF");
    needsControlUpdate = true;
  }
  else if (String(topic) == MQTT_FAN_CMD_TOPIC) {
    // Check if message is a fan mode preset (quiet/normal/blast/auto) or numeric speed
    if (message == "quiet" || message == "normal" || message == "blast" || message == "auto") {
      // User sent fan mode to fan speed topic, redirect to fan mode handling
      state.fanMode = message;
      // Treat "auto" as an alias for "normal"
      if (state.fanMode == "auto") {
        state.fanMode = "normal";
      }

      if (state.fanMode == "quiet") {
        state.fanSpeed = state.quietSpeed;
      } else if (state.fanMode == "normal") {
        state.fanSpeed = state.normalSpeed;
      } else if (state.fanMode == "blast") {
        state.fanSpeed = state.blastSpeed;
      }
      DEBUG_PRINTF("[Control] Fan mode (via /fan/set) set to: %s (%d%%)\n", state.fanMode.c_str(), state.fanSpeed);
    } else {
      // Numeric fan speed
      state.fanSpeed = message.toInt();
      // Update fanMode based on speed range for consistency
      if (state.fanSpeed <= 15) {
        state.fanMode = "quiet";
      } else if (state.fanSpeed <= 35) {
        state.fanMode = "normal";
      } else {
        state.fanMode = "blast";
      }
      DEBUG_PRINTF("[Control] Fan speed set to: %d%% (mode: %s)\n", state.fanSpeed, state.fanMode.c_str());
    }
    setFanSpeed(state.fanSpeed);
  }
  else if (String(topic) == MQTT_FAN_MODE_CMD_TOPIC) {
    state.fanMode = message;
    // Treat "auto" as an alias for "normal"
    if (state.fanMode == "auto") {
      state.fanMode = "normal";
    }

    // Map fan mode presets to speed percentages (using configurable values)
    if (state.fanMode == "quiet") {
      state.fanSpeed = state.quietSpeed;
    } else if (state.fanMode == "normal") {
      state.fanSpeed = state.normalSpeed;
    } else if (state.fanMode == "blast") {
      state.fanSpeed = state.blastSpeed;
    }
    setFanSpeed(state.fanSpeed);
    DEBUG_PRINTF("[Control] Fan mode set to: %s (%d%%)\n", state.fanMode.c_str(), state.fanSpeed);
  }
  // Configuration commands for Cool mode delta mappings
  else if (String(topic) == MQTT_CFG_QUIET_DELTA_CMD) {
    float value = message.toFloat();
    // Validate: must be > 0 to avoid division by zero
    if (value > 0.1) {
      state.quietDelta = value;
      DEBUG_PRINTF("[Config] Quiet delta set to: %.1f°C\n", state.quietDelta);
      mqttClient.publish(MQTT_CFG_QUIET_DELTA_STATE, String(state.quietDelta, 1).c_str(), true);
    } else {
      DEBUG_PRINTF("[Config] ERROR: Quiet delta %.1f invalid (must be > 0.1)\n", value);
    }
  }
  else if (String(topic) == MQTT_CFG_NORMAL_DELTA_CMD) {
    float value = message.toFloat();
    // Validate: must be > 0 to avoid division by zero
    if (value > 0.1) {
      state.normalDelta = value;
      DEBUG_PRINTF("[Config] Normal delta set to: %.1f°C\n", state.normalDelta);
      mqttClient.publish(MQTT_CFG_NORMAL_DELTA_STATE, String(state.normalDelta, 1).c_str(), true);
    } else {
      DEBUG_PRINTF("[Config] ERROR: Normal delta %.1f invalid (must be > 0.1)\n", value);
    }
  }
  else if (String(topic) == MQTT_CFG_BLAST_DELTA_CMD) {
    float value = message.toFloat();
    // Validate: must be > 0 to avoid division by zero
    if (value > 0.1) {
      state.blastDelta = value;
      DEBUG_PRINTF("[Config] Blast delta set to: %.1f°C\n", state.blastDelta);
      mqttClient.publish(MQTT_CFG_BLAST_DELTA_STATE, String(state.blastDelta, 1).c_str(), true);
    } else {
      DEBUG_PRINTF("[Config] ERROR: Blast delta %.1f invalid (must be > 0.1)\n", value);
    }
  }
  // Configuration commands for Fan_Only mode speed presets
  else if (String(topic) == MQTT_CFG_QUIET_SPEED_CMD) {
    int value = message.toInt();
    // Validate: must be 0-100
    if (value >= 0 && value <= 100) {
      state.quietSpeed = value;
      DEBUG_PRINTF("[Config] Quiet speed set to: %d%%\n", state.quietSpeed);
      mqttClient.publish(MQTT_CFG_QUIET_SPEED_STATE, String(state.quietSpeed).c_str(), true);
    } else {
      DEBUG_PRINTF("[Config] ERROR: Quiet speed %d invalid (must be 0-100)\n", value);
    }
  }
  else if (String(topic) == MQTT_CFG_NORMAL_SPEED_CMD) {
    int value = message.toInt();
    // Validate: must be 0-100
    if (value >= 0 && value <= 100) {
      state.normalSpeed = value;
      DEBUG_PRINTF("[Config] Normal speed set to: %d%%\n", state.normalSpeed);
      mqttClient.publish(MQTT_CFG_NORMAL_SPEED_STATE, String(state.normalSpeed).c_str(), true);
    } else {
      DEBUG_PRINTF("[Config] ERROR: Normal speed %d invalid (must be 0-100)\n", value);
    }
  }
  else if (String(topic) == MQTT_CFG_BLAST_SPEED_CMD) {
    int value = message.toInt();
    // Validate: must be 0-100
    if (value >= 0 && value <= 100) {
      state.blastSpeed = value;
      DEBUG_PRINTF("[Config] Blast speed set to: %d%%\n", state.blastSpeed);
      mqttClient.publish(MQTT_CFG_BLAST_SPEED_STATE, String(state.blastSpeed).c_str(), true);
    } else {
      DEBUG_PRINTF("[Config] ERROR: Blast speed %d invalid (must be 0-100)\n", value);
    }
  }

  // Immediately update control outputs if mode/temp/power changed
  if (needsControlUpdate) {
    controlHeaterCooler();
  }

  publishState(); // Immediately publish state after command
}

void processMQTT() {
  // Maintain MQTT connection (non-blocking reconnection)
  if (!mqttClient.connected()) {
    unsigned long currentMillis = millis();
    if (currentMillis - state.lastMqttReconnectAttempt >= MQTT_RECONNECT_INTERVAL) {
      state.lastMqttReconnectAttempt = currentMillis;
      reconnectMQTT();
    }
  }
  mqttClient.loop();
}

void publishState() {
  if (!mqttClient.connected()) return;

  // Publish individual state topics
  mqttClient.publish(MQTT_TEMP_STATE_TOPIC, String(state.currentTemp, 2).c_str(), true);
  mqttClient.publish(MQTT_HUMIDITY_STATE_TOPIC, String(state.currentHumidity, 1).c_str(), true);
  mqttClient.publish(MQTT_MODE_STATE_TOPIC, state.mode.c_str(), true);
  mqttClient.publish(MQTT_ACTION_STATE_TOPIC, state.action.c_str(), true);
  mqttClient.publish(MQTT_FAN_STATE_TOPIC, String(state.fanSpeed).c_str(), true);
  mqttClient.publish(MQTT_FAN_MODE_STATE_TOPIC, state.fanMode.c_str(), true);

  // Publish combined JSON state
  StaticJsonDocument<256> doc;
  doc["temperature"] = state.currentTemp;
  doc["humidity"] = state.currentHumidity;
  doc["target_temp"] = state.targetTemp;
  doc["mode"] = state.mode;
  doc["action"] = state.action;
  doc["power"] = state.powerOn ? "ON" : "OFF";
  doc["fan_speed"] = state.fanSpeed;
  doc["fan_mode"] = state.fanMode;

  char buffer[256];
  serializeJson(doc, buffer);
  mqttClient.publish(MQTT_STATE_TOPIC, buffer, true);

  DEBUG_PRINTF("[MQTT] State published: %s\n", buffer);
}

void publishDiscoveryConfig() {
  if (!mqttClient.connected()) return;

  // === Climate (Thermostat) Discovery ===
  StaticJsonDocument<1024> doc;

  doc["name"] = "ESP32 Thermostat";
  doc["unique_id"] = "esp32_thermostat_001";

  doc["current_temperature_topic"] = MQTT_TEMP_STATE_TOPIC;
  doc["temperature_command_topic"] = MQTT_TEMP_CMD_TOPIC;

  doc["mode_state_topic"] = MQTT_MODE_STATE_TOPIC;
  doc["mode_command_topic"] = MQTT_MODE_CMD_TOPIC;

  doc["action_topic"] = MQTT_ACTION_STATE_TOPIC;

  JsonArray modes = doc.createNestedArray("modes");
  modes.add("off");
  modes.add("heat");
  modes.add("cool");
  modes.add("fan_only");

  doc["min_temp"] = 10;
  doc["max_temp"] = 35;
  doc["temp_step"] = 0.5;
  doc["temperature_unit"] = "C";

  // Fan control configuration
  doc["fan_mode_state_topic"] = MQTT_FAN_MODE_STATE_TOPIC;
  doc["fan_mode_command_topic"] = MQTT_FAN_MODE_CMD_TOPIC;

  JsonArray fan_modes = doc.createNestedArray("fan_modes");
  fan_modes.add("quiet");
  fan_modes.add("normal");
  fan_modes.add("blast");

  doc["percentage_state_topic"] = MQTT_FAN_STATE_TOPIC;
  doc["percentage_command_topic"] = MQTT_FAN_CMD_TOPIC;
  doc["speed_range_min"] = 1;
  doc["speed_range_max"] = 100;

  // Add device information for better HomeAssistant integration
  JsonObject device = doc.createNestedObject("device");
  device["identifiers"][0] = "esp32_thermostat_001";
  device["name"] = "ESP32 Thermostat";
  device["model"] = "ESP32 Climate Controller";
  device["manufacturer"] = "DIY";

  char buffer[1024];
  size_t len = serializeJson(doc, buffer);

  DEBUG_PRINTF("[MQTT] Discovery payload size: %d bytes\n", len);
  DEBUG_PRINTF("[MQTT] Discovery payload: %s\n", buffer);

  bool published = mqttClient.publish(MQTT_CONFIG_TOPIC, buffer, true);

  if (published) {
    DEBUG_PRINTLN("[MQTT] Discovery config published successfully");
  } else {
    DEBUG_PRINTLN("[MQTT] ERROR: Failed to publish discovery config!");
  }

  // === Humidity Sensor Discovery ===
  StaticJsonDocument<512> humidityDoc;

  humidityDoc["name"] = "Thermostat Humidity";
  humidityDoc["unique_id"] = "esp32_thermostat_humidity";
  humidityDoc["state_topic"] = MQTT_HUMIDITY_STATE_TOPIC;
  humidityDoc["unit_of_measurement"] = "%";
  humidityDoc["device_class"] = "humidity";
  humidityDoc["value_template"] = "{{ value }}";

  // Link to same device as thermostat
  JsonObject humidityDevice = humidityDoc.createNestedObject("device");
  humidityDevice["identifiers"][0] = "esp32_thermostat_001";
  humidityDevice["name"] = "ESP32 Thermostat";
  humidityDevice["model"] = "ESP32 Climate Controller";
  humidityDevice["manufacturer"] = "DIY";

  char humidityBuffer[512];
  serializeJson(humidityDoc, humidityBuffer);

  bool humidityPublished = mqttClient.publish("homeassistant/sensor/thermostat_humidity/config", humidityBuffer, true);

  if (humidityPublished) {
    DEBUG_PRINTLN("[MQTT] Humidity sensor discovery config published successfully");
  } else {
    DEBUG_PRINTLN("[MQTT] ERROR: Failed to publish humidity sensor discovery config!");
  }
}

void publishConfigState() {
  if (!mqttClient.connected()) return;

  // Publish current configuration values
  mqttClient.publish(MQTT_CFG_QUIET_DELTA_STATE, String(state.quietDelta, 1).c_str(), true);
  mqttClient.publish(MQTT_CFG_NORMAL_DELTA_STATE, String(state.normalDelta, 1).c_str(), true);
  mqttClient.publish(MQTT_CFG_BLAST_DELTA_STATE, String(state.blastDelta, 1).c_str(), true);
  mqttClient.publish(MQTT_CFG_QUIET_SPEED_STATE, String(state.quietSpeed).c_str(), true);
  mqttClient.publish(MQTT_CFG_NORMAL_SPEED_STATE, String(state.normalSpeed).c_str(), true);
  mqttClient.publish(MQTT_CFG_BLAST_SPEED_STATE, String(state.blastSpeed).c_str(), true);

  DEBUG_PRINTLN("[MQTT] Configuration state published");
  DEBUG_PRINTF("[Config] Cool deltas - Quiet:%.1f Normal:%.1f Blast:%.1f\n",
               state.quietDelta, state.normalDelta, state.blastDelta);
  DEBUG_PRINTF("[Config] Fan speeds - Quiet:%d%% Normal:%d%% Blast:%d%%\n",
               state.quietSpeed, state.normalSpeed, state.blastSpeed);
}

PubSubClient& getMqttClient() {
  return mqttClient;
}
