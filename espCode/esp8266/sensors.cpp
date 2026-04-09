#include "HardwareSerial.h"
#include "app_state.h"
#include <cmath>
#include "sensors.h"
#include "config.h"
#include <DHT.h>
#include <DHT_U.h>

static DHT dht(DHT_PIN, DHTTYPE);

static AppState* sensorState;
void sensor_begin(AppState* appState){
  sensorState = appState;
  dht.begin();
}

bool readDht(float& temp, float& hum){
  if (sensorState->tempFakeValue){
    temp = 40;
    hum = 80;
    return true;
  }
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (std::isnan(h) || isnan(t)){
    return false;
  }
  temp = t;
  hum = h;

  return true;
}

float gaussianFilter(float input) {
  static float buffer[SAMPLE_SIZE] = {0};
  static int sampleIndex = 0;
  static bool filled = false;

  const float center = (SAMPLE_SIZE - 1) / 2.0f;

  buffer[sampleIndex] = input;
  sampleIndex = (sampleIndex + 1) % SAMPLE_SIZE;
  if (sampleIndex == 0) filled = true;

  if (!filled) return input;

  float weights[SAMPLE_SIZE];
  float sumW = 0.0f;

  for (int i = 0; i < SAMPLE_SIZE; i++) {
    float x = (i - center) / DELTA;
    weights[i] = expf(-0.5f * x * x);
    sumW += weights[i];
  }

  for (int i = 0; i < SAMPLE_SIZE; i++) {
    weights[i] /= sumW;
  }

  float result = 0.0f;
  int j = sampleIndex;

  for (int i = 0; i < SAMPLE_SIZE; i++) {
    result += buffer[(j + i) % SAMPLE_SIZE] * weights[i];
  }

  return result;
}

void plot(std::initializer_list<float> values) {
  for (float v : values) {
    Serial.printf("%.2f\t", v);
  }
  Serial.println();
}

bool noiseDetected(){
  if (sensorState->buzzerActive){
    unsigned long now = millis();
    unsigned long elapsed = now - sensorState->lastBuzzerBuzz;
    unsigned long cycle = BUZZER_INTERVAL + BUZZER_PULSE;

    if (elapsed < cycle && elapsed >= BUZZER_INTERVAL){
      return false;
    }
  }

  int micValue = analogRead(MIC_PIN);
  float filtered = gaussianFilter(micValue);
  float delta = std::abs(filtered - MIC_CENTER);
  // plot({delta, 0, 1000});
  return delta > DETECT_THRESHOLD;
}
