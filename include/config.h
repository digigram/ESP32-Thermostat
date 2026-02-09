/*
 * ESP32 Thermostat Configuration
 * Pin definitions, constants, and compile-time configuration
 */

#ifndef CONFIG_H
#define CONFIG_H

// Include credentials (WiFi and MQTT settings)
#include "credentials.h"

// Debug configuration
#ifdef ENABLE_DEBUG
  #define DEBUG_PRINT(x) Serial.print(x)
  #define DEBUG_PRINTLN(x) Serial.println(x)
  #define DEBUG_PRINTF(...) Serial.printf(__VA_ARGS__)
#else
  #define DEBUG_PRINT(x)
  #define DEBUG_PRINTLN(x)
  #define DEBUG_PRINTF(...)
#endif

// WiFi and MQTT Configuration
// These are defined in credentials.h (not committed to git)
// See credentials.example.h for template

// MQTT Topics
#define MQTT_BASE_TOPIC         "homeassistant/climate/thermostat"
#define MQTT_STATE_TOPIC        MQTT_BASE_TOPIC "/state"
#define MQTT_TEMP_STATE_TOPIC   MQTT_BASE_TOPIC "/temperature"
#define MQTT_HUMIDITY_STATE_TOPIC MQTT_BASE_TOPIC "/humidity"
#define MQTT_MODE_STATE_TOPIC   MQTT_BASE_TOPIC "/mode"
#define MQTT_ACTION_STATE_TOPIC MQTT_BASE_TOPIC "/action"
#define MQTT_FAN_STATE_TOPIC    MQTT_BASE_TOPIC "/fan"
#define MQTT_FAN_MODE_STATE_TOPIC MQTT_BASE_TOPIC "/fan_mode"

#define MQTT_MODE_CMD_TOPIC     MQTT_BASE_TOPIC "/mode/set"
#define MQTT_TEMP_CMD_TOPIC     MQTT_BASE_TOPIC "/temperature/set"
#define MQTT_POWER_CMD_TOPIC    MQTT_BASE_TOPIC "/power/set"
#define MQTT_FAN_CMD_TOPIC      MQTT_BASE_TOPIC "/fan/set"
#define MQTT_FAN_MODE_CMD_TOPIC MQTT_BASE_TOPIC "/fan_mode/set"

#define MQTT_CONFIG_TOPIC       "homeassistant/climate/thermostat/config"

// Configuration command topics for tunable parameters
#define MQTT_CONFIG_BASE        MQTT_BASE_TOPIC "/config"
#define MQTT_CFG_QUIET_DELTA_CMD    MQTT_CONFIG_BASE "/quiet_delta/set"
#define MQTT_CFG_NORMAL_DELTA_CMD   MQTT_CONFIG_BASE "/normal_delta/set"
#define MQTT_CFG_BLAST_DELTA_CMD    MQTT_CONFIG_BASE "/blast_delta/set"
#define MQTT_CFG_QUIET_SPEED_CMD    MQTT_CONFIG_BASE "/quiet_speed/set"
#define MQTT_CFG_NORMAL_SPEED_CMD   MQTT_CONFIG_BASE "/normal_speed/set"
#define MQTT_CFG_BLAST_SPEED_CMD    MQTT_CONFIG_BASE "/blast_speed/set"

// Configuration state topics
#define MQTT_CFG_QUIET_DELTA_STATE  MQTT_CONFIG_BASE "/quiet_delta"
#define MQTT_CFG_NORMAL_DELTA_STATE MQTT_CONFIG_BASE "/normal_delta"
#define MQTT_CFG_BLAST_DELTA_STATE  MQTT_CONFIG_BASE "/blast_delta"
#define MQTT_CFG_QUIET_SPEED_STATE  MQTT_CONFIG_BASE "/quiet_speed"
#define MQTT_CFG_NORMAL_SPEED_STATE MQTT_CONFIG_BASE "/normal_speed"
#define MQTT_CFG_BLAST_SPEED_STATE  MQTT_CONFIG_BASE "/blast_speed"

// Hardware Pins
#define RELAY_HEATER_PIN    2
#define RELAY_COOLER_PIN    16  // Pump control (NPN transistor)
#define RELAY_FAN_PIN       17  // Fan PWM control (GPIO17 -> RC filter -> NPN pull-DOWN)
#define ONE_WIRE_BUS        5
#define DHT22_PIN           18  // DHT22 humidity sensor
#define STATUS_LED_PIN      4   // Status LED with 220 ohm resistor

// OLED Display (I2C)
#define OLED_SDA_PIN        21  // I2C SDA (default ESP32 I2C pin)
#define OLED_SCL_PIN        22  // I2C SCL (default ESP32 I2C pin)
#define OLED_WIDTH          128
#define OLED_HEIGHT         64
#define OLED_I2C_ADDR       0x3C // Common I2C address for SSD1306 OLED

// Button Pins (with internal pull-up resistors)
#define BUTTON_UP_PIN       19  // UP button (temp increase)
#define BUTTON_DOWN_PIN     23  // DOWN button (temp decrease)
#define BUTTON_MODE_PIN     25  // MODE button (cycle through modes)

// PWM configuration for fan control
#define FAN_PWM_CHANNEL     0          // LEDC channel for fan
#define PUMP_PWM_CHANNEL    1          // LEDC channel for pump
#define FAN_PWM_FREQ        5000       // 5kHz PWM frequency
#define FAN_PWM_RESOLUTION  8          // 8-bit resolution (0-255)
#define PUMP_ON_PWM         170        // PWM value for pump ON (~67% duty cycle, ~2.9V)

// Timing Configuration
#define TEMP_READ_INTERVAL      5000   // Read temperature every 5 seconds
#define MQTT_PUBLISH_INTERVAL   30000  // Publish to MQTT every 30 seconds
#define DISPLAY_UPDATE_INTERVAL 1000   // Update OLED display every 1 second
#define BAUD_RATE               115200

// Button Configuration
#define BUTTON_DEBOUNCE_MS      50     // Debounce time in milliseconds
#define BUTTON_LONG_PRESS_MS    1000   // Long press threshold in milliseconds
#define TEMP_ADJUST_STEP        0.5    // Temperature adjustment step (°C)

// LED Blink Pattern Configuration
#define LED_BLINK_ON_TIME   150    // ms - LED on duration for each blink
#define LED_BLINK_OFF_TIME  300    // ms - LED off duration between blinks
#define LED_PATTERN_PAUSE   1500   // ms - Pause between pattern repeats

// Control Configuration
#define TEMP_HYSTERESIS         1.0    // Temperature hysteresis in °C (heating and cooling)
#define TEMP_HYSTERESIS_PUMP    1.0    // Temperature hysteresis for pump shutdown in °C
#define TEMP_SENSOR_FAIL_COUNT  3      // Number of consecutive failures before safety shutdown
#define MQTT_RECONNECT_INTERVAL 10000  // Try MQTT reconnect every 10 seconds (non-blocking)

// Pump cycling protection (prevent rapid on/off cycles)
#define PUMP_MIN_ON_TIME        180000 // Minimum pump ON time in ms (3 minutes)
#define PUMP_MIN_OFF_TIME       120000 // Minimum pump OFF time in ms (2 minutes)
#define PUMP_EMERGENCY_DELTA    5.0    // Emergency override: allow pump if temp delta > this (°C)

// Humidity control for evaporative cooling
#define HUMIDITY_THRESHOLD      65.0   // Disable evap cooling above this humidity (%)
#define FAN_SPEED_HIGH_HUMIDITY 50     // Fan speed when humidity is too high for evap cooling (%)

#endif // CONFIG_H
