/*
 * MQTT and WiFi Module
 * WiFi connection, MQTT client, HomeAssistant integration
 */

#ifndef MQTT_H
#define MQTT_H

#include <PubSubClient.h>

// Initialize WiFi connection
void setupWiFi();

// Initialize MQTT client
void setupMQTT();

// Attempt MQTT reconnection (non-blocking)
void reconnectMQTT();

// Process MQTT messages (call from main loop)
void processMQTT();

// Publish current state to MQTT
void publishState();

// Publish HomeAssistant discovery configuration
void publishDiscoveryConfig();

// Publish configuration state (tunable parameters)
void publishConfigState();

// Get MQTT client instance (for advanced usage if needed)
PubSubClient& getMqttClient();

#endif // MQTT_H
