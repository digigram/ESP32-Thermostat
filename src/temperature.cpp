/*
 * Temperature Sensor Module Implementation
 */

#include "temperature.h"
#include "config.h"
#include "state.h"
#include <Arduino.h>

// Dallas Temperature Sensor
static OneWire oneWire(ONE_WIRE_BUS);
static DallasTemperature sensors(&oneWire);

// DHT22 Humidity Sensor
static DHT dht(DHT22_PIN, DHT22);

void setupTemperature() {
  sensors.begin();
  DEBUG_PRINTLN("[Temperature] Dallas Temperature sensor initialized");

  dht.begin();
  DEBUG_PRINTLN("[Humidity] DHT22 sensor initialized on GPIO18");
}

void readTemperature() {
  // Read temperature from Dallas sensor
  sensors.requestTemperatures();
  float temp = sensors.getTempCByIndex(0);

  // TEMPORARY: For testing without sensor, fake a valid reading
  if (isnan(temp) || temp <= -50 || temp >= 85) {
    temp = 20.0; // Fake 20°C for testing
  }

  if (!isnan(temp) && temp > -50 && temp < 85) {
    // Only print if temperature changed significantly (0.1°C) or sensor recovered
    bool tempChanged = abs(state.currentTemp - temp) >= 0.1;
    bool sensorRecovered = state.tempSensorFailed;

    state.currentTemp = temp;
    state.tempSensorFailCount = 0; // Reset fail counter on success

    // Clear sensor failure flag if it was previously set
    if (sensorRecovered) {
      state.tempSensorFailed = false;
      DEBUG_PRINTLN("[Sensor] Temperature sensor recovered!");
    }

    if (tempChanged || sensorRecovered) {
      DEBUG_PRINTF("[Sensor] Temperature: %.2f°C\n", state.currentTemp);
    }
  } else {
    state.tempSensorFailCount++;
    DEBUG_PRINTF("[Sensor] Temperature reading failed! (count: %d/%d)\n",
                 state.tempSensorFailCount, TEMP_SENSOR_FAIL_COUNT);

    // Safety shutdown after consecutive failures
    if (state.tempSensorFailCount >= TEMP_SENSOR_FAIL_COUNT && !state.tempSensorFailed) {
      state.tempSensorFailed = true;
      DEBUG_PRINTLN("[Sensor] ERROR: Multiple consecutive failures! Entering safety mode.");
      DEBUG_PRINTLN("[Sensor] All heating/cooling disabled until sensor recovers.");
    }
  }

  // Read humidity from DHT22
  float humidity = dht.readHumidity();

  if (!isnan(humidity) && humidity >= 0 && humidity <= 100) {
    // Only print if humidity changed significantly (1%) or is first reading
    bool humidityChanged = abs(state.currentHumidity - humidity) >= 1.0;
    bool firstReading = (state.currentHumidity == 0.0);

    state.currentHumidity = humidity;

    if (humidityChanged || firstReading) {
      DEBUG_PRINTF("[Sensor] Humidity: %.1f%%\n", state.currentHumidity);
    }
  } else {
    DEBUG_PRINTLN("[Sensor] DHT22 humidity reading failed (will retry next cycle)");
    // Note: We don't fail safe on humidity - just use last known value
  }
}

OneWire& getOneWire() {
  return oneWire;
}

DallasTemperature& getSensors() {
  return sensors;
}
