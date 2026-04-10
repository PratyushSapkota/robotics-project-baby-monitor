#include "app_state.h"
#include "scheduler.h"
#include "config.h"
#include "sensors.h"
#include "mqttClient.h"
#include "actuators.h"

void runDhtTask(AppState &state, unsigned long now){
  if (now - state.lastDhtRead < DHT_READ_INTERVAL){
    return;
  }
  state.lastDhtRead = now;

  float t = NAN;
  float h = NAN;

  bool fetchDHT = readDht(t, h);
  if (fetchDHT){
    String payload = "{";
    payload += "\"temperature\":" + String(t, 2) + ",";
    payload += "\"humidity\":" + String(h, 2);
    payload += "}";
    mqtt_publish("node-1/sensor/dht", payload);
  }

  if (t > temperatureThreshold){
    state.buzzerActive = true;
  }else {
    state.buzzerActive = false;
  }

}

void runMicTask(AppState &state, unsigned long now){
  if (now - state.lastMicRead < MIC_READ_INTERVAL){
    return;
  }
  state.lastMicRead = now;

  bool noise = noiseDetected();

  // if (noise){
  //   setRGBLed('b', 230);
  // }else{
  //   setRGBLed('b', 0);
  // }

  if (noise){
    state.soundInCycle = true;
  }

  if (now - state.lastMicCycle >= MIC_CYCLE){
    mqtt_publish("node-1/sensor/mic", String(state.soundInCycle));
    state.lastMicCycle = now;
    state.soundInCycle = false;
  }
}

void runSystemLEDTask(AppState &state, unsigned long now){
  if (now - state.lastSystemLEDCheck < SYSTEM_LED_CHECK_INTERVAL){
    return;
  }
  state.lastSystemLEDCheck = now;

  if (state.cloudAvailable){
    setRGBLed('g', 225);
    setRGBLed('r', 0);
  }else {
    setRGBLed('r', 225);
    setRGBLed('g', 0);
  }
}


void runBuzzerCheck(AppState &state, unsigned long now){
  if (!state.buzzerActive){
    setBuzzer(false);
    return;
  }

  unsigned long elapsed = now - state.lastBuzzerBuzz;
  
  unsigned long cycle = BUZZER_INTERVAL + BUZZER_PULSE;

  if (elapsed >= cycle){
    state.lastBuzzerBuzz = now;
    elapsed = 0;
  }
  setBuzzer(elapsed >= BUZZER_INTERVAL);
}


