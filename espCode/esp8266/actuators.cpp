#include <sys/_types.h>
#include "actuators.h"
#include "config.h"
#include "app_state.h"
#include "mqttClient.h"

AppState* appState;


void setRedLed(bool led_state){
  appState->redLedState = led_state;
  digitalWrite(RED_LED_PIN, led_state ? HIGH : LOW);
  mqtt_publish("node-1/red-update", led_state ? "on" : "off");
}

int toPwm(int val){
  return map(val, 0, 255, 1023, 0);
}

void updateRGBLed(){
  unsigned int r = appState->rgb_r;
  unsigned int g = appState->rgb_g;
  unsigned int b = appState->rgb_b;


  // gamma correction
  // makes brightness look more natural to the eye
  const float gamma = 2.2f;

  int correctedR = (int)(pow(r / 255.0f, gamma) * 255.0f + 0.5f);
  int correctedG = (int)(pow(g / 255.0f, gamma) * 255.0f + 0.5f);
  int correctedB = (int)(pow(b / 255.0f, gamma) * 255.0f + 0.5f);

  analogWrite(RGB_R_PIN, toPwm(correctedR));
  analogWrite(RGB_G_PIN, toPwm(correctedG));
  analogWrite(RGB_B_PIN, toPwm(correctedB));

}

void setRGBLed(char led, int val){
  if (led == 'r'){
    appState->rgb_r = val;
  }else if (led == 'g'){
    appState->rgb_g = val;
  }else if (led == 'b'){
    appState->rgb_b = val;
  }else {
    return;
  }

  updateRGBLed();
}

void setBuzzer(bool on){
  digitalWrite(BUZZER_PIN, on ? LOW : HIGH);
}


void actuators_begin(AppState *state){
  appState = state;

  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(RGB_R_PIN, OUTPUT);
  pinMode(RGB_G_PIN, OUTPUT);
  pinMode(RGB_B_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  setBuzzer(false);

  updateRGBLed();
}
