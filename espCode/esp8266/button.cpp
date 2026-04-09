#include "button.h"

#include <Arduino.h>

#include "actuators.h"
#include "config.h"

static bool buttonStableLevel = HIGH;
static bool buttonLastRawLevel = HIGH;
static unsigned long lastButtonChange = 0;
static unsigned long lastButtonPoll = 0;

static void toggle(AppState& state){
  setRedLed(!state.redLedState); 
}

void button_begin(AppState& state){
  pinMode(BUTTON_PIN, INPUT);
  buttonStableLevel = digitalRead(BUTTON_PIN);
  buttonLastRawLevel = buttonStableLevel;
  lastButtonChange = millis();
  lastButtonPoll = 0;
}

void button_loop(AppState& state, unsigned long now){
  if (now - lastButtonPoll < BUTTON_POLL_INTERVAL){
    return;
  }
  lastButtonPoll = now;

  bool rawLevel = digitalRead(BUTTON_PIN);

  if (rawLevel != buttonLastRawLevel){
    buttonLastRawLevel = rawLevel;
    lastButtonChange = now;
  }

  if (now - lastButtonChange < BUTTON_DEBOUNCE_INTERVAL){
    return;
  }

  if (rawLevel == buttonStableLevel){
    return;
  }

  bool previousStableLevel = buttonStableLevel;
  buttonStableLevel = rawLevel;

  if (previousStableLevel == HIGH && rawLevel == LOW){
    toggle(state);
  }
}
