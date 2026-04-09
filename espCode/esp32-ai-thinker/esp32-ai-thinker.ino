#include <WiFi.h>
#include <WebSocketsClient.h>
#include "esp_camera.h"
#include "FS.h"
#include "SD_MMC.h"

// ==========================
// CONFIG LOADED FROM SD CARD
// ==========================
String WIFI_SSID = "";
String WIFI_PASS = "";
String WS_HOST = "";
uint16_t WS_PORT = 8000;
String WS_PATH = "/ws/camera";

uint16_t frameIntervalMs = 125;
int currentJpegQuality = 12;

// ==========================
// CAMERA PINS (AI THINKER)
// ==========================
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27

#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

WebSocketsClient webSocket;

String deviceId = "";
bool wsConnected = false;
bool joined = false;
bool streamEnabled = false;

unsigned long lastHeartbeatMs = 0;
unsigned long lastFrameMs = 0;

framesize_t currentFrameSize = FRAMESIZE_QVGA;

// ==========================
// HELPERS
// ==========================
String trimString(String s)
{
  s.trim();
  return s;
}

bool containsType(const String &payload, const char *typeName)
{
  String needle = String("\"type\":\"") + typeName + "\"";
  return payload.indexOf(needle) >= 0;
}

String extractStringField(const String &payload, const char *fieldName)
{
  String needle = String("\"") + fieldName + "\":\"";
  int start = payload.indexOf(needle);

  if (start < 0)
  {
    return "";
  }

  start += needle.length();
  int end = payload.indexOf("\"", start);

  if (end < 0)
  {
    return "";
  }

  return payload.substring(start, end);
}

void sendJson(const String &message)
{
  if (wsConnected)
  {
    webSocket.sendTXT(message.c_str());
  }
}

void sendJoin()
{
  sendJson("{\"type\":\"join\",\"joined\":\"camera\"}");
}

void sendExit()
{
  if (!joined || deviceId.isEmpty())
  {
    return;
  }

  String message =
      "{\"type\":\"exit\",\"device-id\":\"" + deviceId +
      "\",\"exit\":\"exit\"}";
  sendJson(message);
}

void sendHeartbeat()
{
  if (!joined || deviceId.isEmpty())
  {
    return;
  }

  String message =
      "{\"type\":\"heartbeat\",\"device-id\":\"" + deviceId +
      "\",\"memory-status\":" + String(ESP.getFreeHeap()) +
      ",\"is-connected\":true,\"is-streaming\":" +
      String(streamEnabled ? "true" : "false") + "}";

  sendJson(message);
}

framesize_t parseFrameSize(const String &name)
{
  if (name == "QQVGA")
    return FRAMESIZE_QQVGA;
  if (name == "HQVGA")
    return FRAMESIZE_HQVGA;
  if (name == "QVGA")
    return FRAMESIZE_QVGA;
  if (name == "CIF")
    return FRAMESIZE_CIF;
  if (name == "VGA")
    return FRAMESIZE_VGA;
  return currentFrameSize;
}

// ==========================
// SD CONFIG
// ==========================
bool loadConfigFromSD()
{
  if (!SD_MMC.begin("/sdcard", true))
  {
    Serial.println("[sd] mount failed");
    return false;
  }

  File file = SD_MMC.open("/config.txt", FILE_READ);
  if (!file)
  {
    Serial.println("[sd] could not open /config.txt");
    return false;
  }

  Serial.println("[sd] reading /config.txt");

  while (file.available())
  {
    String line = file.readStringUntil('\n');
    line = trimString(line);

    if (line.length() == 0 || line.startsWith("#"))
    {
      continue;
    }

    int eq = line.indexOf('=');
    if (eq < 0)
    {
      continue;
    }

    String key = trimString(line.substring(0, eq));
    String value = trimString(line.substring(eq + 1));

    if (key == "wifi_ssid")
    {
      WIFI_SSID = value;
    }
    else if (key == "wifi_pass")
    {
      WIFI_PASS = value;
    }
    else if (key == "ws_host")
    {
      WS_HOST = value;
    }
    else if (key == "ws_port")
    {
      WS_PORT = (uint16_t)value.toInt();
    }
    else if (key == "ws_path")
    {
      WS_PATH = value;
    }
    else if (key == "frame_interval_ms")
    {
      frameIntervalMs = (uint16_t)value.toInt();
    }
    else if (key == "jpeg_quality")
    {
      currentJpegQuality = value.toInt();
    }
  }

  file.close();

  currentJpegQuality = constrain(currentJpegQuality, 10, 30);
  if (frameIntervalMs < 50)
  {
    frameIntervalMs = 50;
  }
  if (WS_PORT == 0)
  {
    WS_PORT = 8000;
  }
  if (WS_PATH.length() == 0)
  {
    WS_PATH = "/ws/camera";
  }

  bool ok = WIFI_SSID.length() > 0 &&
            WIFI_PASS.length() > 0 &&
            WS_HOST.length() > 0;

  if (!ok)
  {
    Serial.println("[sd] missing required config values");
    return false;
  }

  Serial.println("[sd] config loaded");
  Serial.println("  wifi_ssid: " + WIFI_SSID);
  Serial.println("  ws_host: " + WS_HOST);
  Serial.println("  ws_port: " + String(WS_PORT));
  Serial.println("  ws_path: " + WS_PATH);
  Serial.println("  frame_interval_ms: " + String(frameIntervalMs));
  Serial.println("  jpeg_quality: " + String(currentJpegQuality));

  return true;
}

// ==========================
// CAMERA
// ==========================
bool initCamera()
{
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  if (psramFound())
  {
    config.frame_size = currentFrameSize;
    config.jpeg_quality = currentJpegQuality;
    config.fb_count = 2;
    config.grab_mode = CAMERA_GRAB_LATEST;
  }
  else
  {
    config.frame_size = FRAMESIZE_QQVGA;
    config.jpeg_quality = 14;
    config.fb_count = 1;
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  }

  esp_err_t error = esp_camera_init(&config);
  if (error != ESP_OK)
  {
    Serial.printf("[camera] init failed: 0x%x\n", error);
    return false;
  }

  sensor_t *sensor = esp_camera_sensor_get();
  if (sensor != nullptr)
  {
    sensor->set_quality(sensor, currentJpegQuality);
    sensor->set_framesize(sensor, currentFrameSize);
  }

  Serial.println("[camera] ready");
  return true;
}

void applyStreamSettings()
{
  sensor_t *sensor = esp_camera_sensor_get();
  if (sensor == nullptr)
  {
    return;
  }

  sensor->set_quality(sensor, currentJpegQuality);
  sensor->set_framesize(sensor, currentFrameSize);
}

void streamFrame()
{
  camera_fb_t *frame = esp_camera_fb_get();

  if (frame == nullptr)
  {
    Serial.println("[stream] capture failed");
    return;
  }

  bool sent = webSocket.sendBIN(frame->buf, frame->len);
  if (!sent)
  {
    Serial.println("[stream] send failed");
  }

  esp_camera_fb_return(frame);
}

// ==========================
// WS
// ==========================
void handleTextMessage(const String &payload)
{
  if (containsType(payload, "joined"))
  {
    deviceId = extractStringField(payload, "device-id");
    joined = !deviceId.isEmpty();

    if (joined)
    {
      Serial.print("[ws] joined as ");
      Serial.println(deviceId);
    }
    return;
  }

  if (!joined)
  {
    return;
  }

  if (containsType(payload, "start-stream"))
  {
    String frameSize = extractStringField(payload, "frame-size");
    if (frameSize.length() > 0)
    {
      currentFrameSize = parseFrameSize(frameSize);
    }

    applyStreamSettings();
    streamEnabled = true;
    Serial.println("[stream] started");
    return;
  }

  if (containsType(payload, "end-stream"))
  {
    streamEnabled = false;
    Serial.println("[stream] stopped");
  }
}

void webSocketEvent(WStype_t type, uint8_t *payload, size_t length)
{
  switch (type)
  {
  case WStype_CONNECTED:
    wsConnected = true;
    joined = false;
    deviceId = "";
    Serial.println("[ws] connected");
    sendJoin();
    break;

  case WStype_DISCONNECTED:
    wsConnected = false;
    joined = false;
    streamEnabled = false;
    deviceId = "";
    Serial.println("[ws] disconnected");
    break;

  case WStype_TEXT:
    handleTextMessage(String((char *)payload));
    break;

  case WStype_ERROR:
    Serial.println("[ws] error");
    break;

  default:
    break;
  }
}

// ==========================
// NETWORK
// ==========================
void connectWiFi()
{
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID.c_str(), WIFI_PASS.c_str());

  Serial.print("[wifi] connecting");
  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("[wifi] connected: ");
  Serial.println(WiFi.localIP());
}

void setupWebSocket()
{
  webSocket.begin(WS_HOST.c_str(), WS_PORT, WS_PATH.c_str());
  webSocket.onEvent(webSocketEvent);
  webSocket.setReconnectInterval(5000);
  webSocket.enableHeartbeat(15000, 3000, 2);
}

// ==========================
// SETUP / LOOP
// ==========================
void setup()
{
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("ESP32 AI Thinker camera");

  if (!loadConfigFromSD())
  {
    Serial.println("[fatal] config load failed");
    while (true)
    {
      delay(1000);
    }
  }

  connectWiFi();

  if (!initCamera())
  {
    Serial.println("[fatal] camera init failed");
    while (true)
    {
      delay(1000);
    }
  }

  setupWebSocket();
}

void loop()
{
  webSocket.loop();

  unsigned long now = millis();

  if (wsConnected && joined && now - lastHeartbeatMs >= 5000)
  {
    lastHeartbeatMs = now;
    sendHeartbeat();
  }

  if (wsConnected && joined && streamEnabled && now - lastFrameMs >= frameIntervalMs)
  {
    lastFrameMs = now;
    streamFrame();
  }

  delay(2);
}