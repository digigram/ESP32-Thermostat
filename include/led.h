/*
 * Status LED Module
 * Visual feedback through LED blink patterns
 */

#ifndef LED_H
#define LED_H

// Initialize LED hardware
void setupLED();

// Update LED status based on current state (call from main loop)
void updateStatusLED();

#endif // LED_H
