/*
 * OLED Display Module
 * SSD1306 128x64 OLED display interface for local status display
 */

#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>

// Initialize the OLED display
void setupDisplay();

// Update the display with current thermostat state
void updateDisplay();

// Show a message on the display (for alerts, notifications)
void displayMessage(const char* message, int durationMs = 2000);

// Clear the display
void clearDisplay();

#endif // DISPLAY_H
