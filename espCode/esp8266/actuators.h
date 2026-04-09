#pragma once
#include <Arduino.h>
#include "app_state.h"

void actuators_begin(AppState* appState);
void setRedLed(bool led_state);
void setRGBLed(char led, int val);
void setBuzzer(bool on);