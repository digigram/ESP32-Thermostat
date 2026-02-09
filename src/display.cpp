/*
 * OLED Display Module Implementation
 * Displays thermostat status on SSD1306 128x64 OLED
 */

#include "display.h"
#include "config.h"
#include "state.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>

// OLED display object
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

// Message display state
static unsigned long messageStartTime = 0;
static bool showingMessage = false;
static String currentMessage = "";

void setupDisplay() {
  // Initialize I2C with custom pins
  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);

  // Initialize OLED display
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
    DEBUG_PRINTLN("[Display] ERROR: SSD1306 allocation failed!");
    return;
  }

  DEBUG_PRINTLN("[Display] SSD1306 OLED initialized");

  // Clear display and show startup message
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("ESP32 Thermostat");
  display.println("Initializing...");
  display.display();

  delay(2000); // Show startup message briefly
}

void updateDisplay() {
  // Check if we're showing a temporary message
  if (showingMessage) {
    if (millis() - messageStartTime < 2000) {
      return; // Keep showing the message
    } else {
      showingMessage = false; // Message timeout, return to normal display
    }
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  // Line 1: Current Temperature (large text)
  display.setTextSize(2);
  display.setCursor(0, 0);
  display.print(state.currentTemp, 1);
  display.print("C");

  // WiFi status icon (top right)
  display.setTextSize(1);
  int wifiStrength = WiFi.RSSI();
  display.setCursor(110, 0);
  if (WiFi.status() == WL_CONNECTED) {
    if (wifiStrength > -50) {
      display.print("***"); // Excellent signal
    } else if (wifiStrength > -60) {
      display.print("** "); // Good signal
    } else if (wifiStrength > -70) {
      display.print("*  "); // Fair signal
    } else {
      display.print(".  "); // Weak signal
    }
  } else {
    display.print("X  "); // No WiFi
  }

  // Line 2: Target Temperature
  display.setTextSize(1);
  display.setCursor(0, 18);
  display.print("Target: ");
  display.print(state.targetTemp, 1);
  display.print("C");

  // Line 3: Mode
  display.setCursor(0, 28);
  display.print("Mode: ");
  if (!state.powerOn) {
    display.print("OFF");
  } else if (state.mode == "heat") {
    display.print("HEAT");
  } else if (state.mode == "cool") {
    display.print("COOL");
  } else if (state.mode == "fan_only") {
    display.print("FAN");
  } else {
    display.print(state.mode);
  }

  // Line 4: Action/Status
  display.setCursor(0, 38);
  display.print("Status: ");
  if (state.tempSensorFailed) {
    display.print("ERROR");
  } else if (state.action == "heating") {
    display.print("HEATING");
  } else if (state.action == "cooling") {
    display.print("COOLING");
  } else if (state.action == "fan") {
    display.print("FAN ON");
  } else if (state.action == "pump_only") {
    display.print("PUMP");
  } else if (state.action == "fan_only_high_humidity") {
    display.print("FAN(HUM)");
  } else {
    display.print("IDLE");
  }

  // Line 5: Humidity
  display.setCursor(0, 48);
  display.print("Humidity: ");
  if (state.currentHumidity > 0.0) {
    display.print(state.currentHumidity, 0);
    display.print("%");
  } else {
    display.print("--");
  }

  // Line 6: Fan Speed (if running)
  if (state.fanSpeed > 0) {
    display.setCursor(0, 56);
    display.print("Fan: ");
    display.print(state.fanSpeed);
    display.print("% (");
    display.print(state.fanMode);
    display.print(")");
  }

  display.display();
}

void displayMessage(const char* message, int durationMs) {
  currentMessage = String(message);
  showingMessage = true;
  messageStartTime = millis();

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  // Center the message
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(message, 0, 0, &x1, &y1, &w, &h);

  int cursorX = (OLED_WIDTH - w) / 2;
  int cursorY = (OLED_HEIGHT - h) / 2;

  display.setCursor(cursorX, cursorY);
  display.println(message);
  display.display();

  DEBUG_PRINTF("[Display] Showing message: %s\n", message);
}

void clearDisplay() {
  display.clearDisplay();
  display.display();
}
