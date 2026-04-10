#pragma once

#include <Arduino.h>

struct AppState{
  bool redLedState = false;
  bool buzzerActive = false;

  unsigned int rgb_r = 0;
  unsigned int rgb_g = 0;
  unsigned int rgb_b = 0;
  
  unsigned long lastMicCycle = 0;
  bool soundInCycle = false;

  unsigned long lastDhtRead = 0;
  unsigned long lastMicRead = 0;
  unsigned long lastBuzzerBuzz = 0;
  unsigned long lastSystemLEDCheck=0;

  bool cloudAvailable = false;

  // testing purpose
  bool tempFakeValue = false;
};
