
#include <initializer_list>

// pins
#define MIC_PIN A0
#define LED_PIN D1

// filter parameters
#define SAMPLE_SIZE 10
#define DELTA 1.5
#define MIC_CENTER 400

// detection parameters
#define DETECT_THRESHOLD 100
#define BASELINE_ALPHA 0.02f
#define BASELINE_FREEZE_DELTA 2.0f

void setup() {
  pinMode(MIC_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);
}

void plot(std::initializer_list<float> values) {
  for (float v : values) {
    Serial.printf("%.2f\t", v);
  }
  Serial.println();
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

float readMic() {
  int val = analogRead(MIC_PIN);
  int amplitude = abs(val - MIC_CENTER);

  if (amplitude < 1) amplitude = 1;

  return 20.0f * log10f((float)amplitude);
}

float updateBaseline(float level) {
  static float baseline = 0.0f;
  static bool initialized = false;

  if (!initialized) {
    baseline = level;
    initialized = true;
    return baseline;
  }

  float delta = level - baseline;

  // only update baseline when things are relatively calm
  if (delta < BASELINE_FREEZE_DELTA) {
    baseline = baseline * (1.0f - BASELINE_ALPHA) + level * BASELINE_ALPHA;
  }

  return baseline;
}


void loop() {
  int micValue = analogRead(MIC_PIN);
  float filtered = gaussianFilter(micValue);

  float delta = abs(filtered - MIC_CENTER);
  
  if (delta > DETECT_THRESHOLD){
    digitalWrite(LED_PIN, HIGH);
  }else{
    digitalWrite(LED_PIN, LOW);
  }

  // detectNoise(filtered, baseline);
  plot({0, 1000, filtered, delta});

  delay(10);
}