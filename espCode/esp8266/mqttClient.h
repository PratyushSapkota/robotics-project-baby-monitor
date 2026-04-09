#pragma once

#include <Arduino.h>
#include <EspMQTTClient.h>
#include "app_state.h"

EspMQTTClient& mqttClient();

void mqtt_begin(AppState* appState);
void mqtt_loop();
void mqtt_publish(String topic, String message);
