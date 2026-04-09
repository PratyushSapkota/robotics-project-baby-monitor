#include "WString.h"
#include "mqttClient.h"
#include "config.h"
#include "actuators.h"
#include "app_state.h"

static EspMQTTClient client(
  WIFI_SSID,
  WIFI_PASSWORD,
  MQTT_HOST,
  MQTT_IDENTIFIER
);

EspMQTTClient& mqttClient(){
  return client;
}

static AppState* mqttState;

void mqtt_begin(AppState* appState){
  mqttState = appState;
  client.enableDebuggingMessages();
  client.enableLastWillMessage("node-1/status", "offline");
}

void mqtt_loop(){
  client.loop();
}

void mqtt_publish(String topic, String message){
  client.publish(topic, message);
}

void onConnectionEstablished(){
  mqtt_publish("node-1/status","online");
  // subscribe routes
  const String redLed_route = "node-1/VIn/red-led";
  const String rgbLed_route = "node-1/VIn/rgb-led";
  const String fakeTemp_route = "node-1/fakeTemp";

  client.subscribe(redLed_route, [redLed_route](const String& message){
    if (message == "on"){
      setRedLed(true);
    }else if (message == "off"){
      setRedLed(false);
    }else {
      Serial.println("unaccounted message in: " + redLed_route);
    }
  });

  client.subscribe(rgbLed_route, [rgbLed_route](const String& message){
    if (message.length() < 3) return;
    int colonIndex = message.indexOf(':');
    if (colonIndex == -1) return;

    char led = message.charAt(0);
    int value = message.substring(colonIndex + 1).toInt();

    if (value < 0) value = 0;
    if (value > 255) value = 255;

    setRGBLed(led, value);

    Serial.print("Channel: ");
    Serial.print(led);
    Serial.print(" Value: ");
    Serial.println(value);
    
  });

  client.subscribe(fakeTemp_route, [fakeTemp_route](const String& message) {
    if (message == "true"){
      mqttState->tempFakeValue = true;
    }else if (message == "false") {
      mqttState->tempFakeValue = false;
    }else {
      Serial.println("unaccounted message in: " + fakeTemp_route);
    }
  });

}
