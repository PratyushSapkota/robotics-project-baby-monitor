#include <cstdint>
#pragma once
#include <Arduino.h>

#define DHTTYPE DHT11

static const char* WIFI_SSID = "goon";
static const char* WIFI_PASSWORD = "goonpassword";
static const char* MQTT_HOST = "192.168.229.46";
static const char* MQTT_IDENTIFIER = "node-1";

static const uint8_t RED_LED_PIN = D1;
static const uint8_t RGB_R_PIN = D7;
static const uint8_t RGB_G_PIN = D5;
static const uint8_t RGB_B_PIN = D6;

static const uint8_t DHT_PIN = D2;
static const uint8_t MIC_PIN = A0;
static const uint8_t BUTTON_PIN = D0;
static const uint8_t BUZZER_PIN = D4;

static const unsigned long DHT_READ_INTERVAL = 30*1000;
static const unsigned long MIC_READ_INTERVAL = 20;
static const unsigned long SYSTEM_LED_CHECK_INTERVAL = 5 * 1000;

static const unsigned long MIC_CYCLE = 10*1000;

static const unsigned long BUTTON_POLL_INTERVAL = 5;
static const unsigned long BUTTON_DEBOUNCE_INTERVAL = 30;

static const unsigned long BUZZER_INTERVAL = 1500;
static const unsigned long BUZZER_PULSE = 200;

static const int temperatureThreshold = 35;

// filter settings
#define SAMPLE_SIZE 10
#define DELTA 2.0f
#define MIC_CENTER 400
#define DETECT_THRESHOLD 60

