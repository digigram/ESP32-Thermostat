/*
 * Button Control Module
 * Handles UP, DOWN, and MODE button inputs with debouncing
 */

#ifndef BUTTONS_H
#define BUTTONS_H

#include <Arduino.h>

// Button states
enum ButtonState {
  BUTTON_RELEASED,
  BUTTON_PRESSED,
  BUTTON_LONG_PRESS
};

// Initialize button pins
void setupButtons();

// Process button inputs (call from main loop)
void processButtons();

#endif // BUTTONS_H
