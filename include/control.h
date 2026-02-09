/*
 * Climate Control Module
 * Heater, cooler (pump), and fan control logic
 */

#ifndef CONTROL_H
#define CONTROL_H

// Initialize control hardware (relays, PWM)
void setupControl();

// Main control loop - updates heater/cooler/fan based on current state
void controlHeaterCooler();

// Set fan speed (0-100%)
void setFanSpeed(int speedPercent);

// Set pump state (on/off)
void setPumpState(bool pumpOn);

#endif // CONTROL_H
