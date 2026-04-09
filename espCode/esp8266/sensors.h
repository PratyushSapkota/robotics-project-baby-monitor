#pragma once

void sensor_begin(AppState* appState);
bool readDht(float& temp, float& hum);
bool noiseDetected();