/*
 * Temperature Sensor Module
 * Dallas DS18B20 temperature sensor and DHT22 humidity sensor reading
 */

#ifndef TEMPERATURE_H
#define TEMPERATURE_H

#include <OneWire.h>
#include <DallasTemperature.h>
#include <DHT.h>

// Initialize temperature and humidity sensor subsystem
void setupTemperature();

// Read temperature and humidity, update state
void readTemperature();

// Get sensor instances (for advanced usage if needed)
OneWire& getOneWire();
DallasTemperature& getSensors();

#endif // TEMPERATURE_H
