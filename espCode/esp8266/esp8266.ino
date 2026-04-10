#include <Arduino.h>
#include "config.h"
#include "app_state.h"
#include "sensors.h"
#include "mqttClient.h"
#include "scheduler.h"
#include "button.h"
#include "actuators.h"

static AppState state;

void setup(){
  Serial.begin(115200);
  delay(500);

  sensor_begin(&state);
  button_begin(state);
  actuators_begin(&state);
  mqtt_begin(&state);

  Serial.println("Boot complete");
}

void loop(){
  unsigned long now = millis();

  button_loop(state, now);
  runBuzzerCheck(state, now);
  mqtt_loop();
  runDhtTask(state, now);
  runMicTask(state, now);
  runSystemLEDTask(state, now);
}
