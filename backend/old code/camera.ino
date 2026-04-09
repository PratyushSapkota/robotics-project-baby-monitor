#include <WiFi.h>
#include <WebSocketsClient.h>
#include "esp_camera.h"

// =========================
// USER CONFIG
// =========================
static const char *WIFI_SSID = "Pranjal_Home_2.4";
static const char *WIFI_PASS = "Pranjalbabu@123";

static const char *WS_HOST = "192.168.1.107"; // Python backend IP
static const uint16_t WS_PORT = 8000;
static const char *WS_PATH = "/ws/camera";

static const char *DEVICE_ID = "cam-01";

// =========================
// AI-THINKER ESP32-CAM PINS
// =========================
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

// Flash LED on many AI-Thinker boards
#define FLASH_LED_PIN 4

// =========================
// RUNTIME STATE
// =========================
WebSocketsClient webSocket;

bool wifiConnected = false;
bool wsConnected = false;
bool streamEnabled = false;

unsigned long lastHeartbeatMs = 0;
unsigned long lastFrameMs = 0;

uint16_t frameIntervalMs = 125; // ~8 FPS default
framesize_t currentFrameSize = FRAMESIZE_QVGA;
int currentJpegQuality = 12;

// =========================
// HELPERS
// =========================
void setFlash(bool on)
{
    pinMode(FLASH_LED_PIN, OUTPUT);
    digitalWrite(FLASH_LED_PIN, on ? HIGH : LOW);
}

void sendJson(String s)
{
    if (wsConnected)
    {
        webSocket.sendTXT(s.c_str());
    }
}

void sendHello()
{
    String msg =
        "{\"type\":\"hello\","
        "\"device_id\":\"" +
        String(DEVICE_ID) + "\","
                            "\"kind\":\"esp32cam\"}";
    sendJson(msg);
}

void sendHeartbeat()
{
    long rssi = WiFi.isConnected() ? WiFi.RSSI() : 0;
    uint32_t heap = ESP.getFreeHeap();

    String msg =
        "{\"type\":\"heartbeat\","
        "\"device_id\":\"" +
        String(DEVICE_ID) + "\","
                            "\"streaming\":" +
        String(streamEnabled ? "true" : "false") + ","
                                                   "\"rssi\":" +
        String(rssi) + ","
                       "\"free_heap\":" +
        String(heap) + "}";

    sendJson(msg);
}

void sendStreamState()
{
    String msg =
        "{\"type\":\"stream_state\","
        "\"device_id\":\"" +
        String(DEVICE_ID) + "\","
                            "\"enabled\":" +
        String(streamEnabled ? "true" : "false") + "}";

    sendJson(msg);
}

bool containsType(const String &payload, const char *typeName)
{
    String needle = String("\"type\":\"") + typeName + "\"";
    return payload.indexOf(needle) >= 0;
}

int extractIntField(const String &payload, const char *fieldName, int fallback)
{
    String needle = String("\"") + fieldName + "\":";
    int start = payload.indexOf(needle);
    if (start < 0)
        return fallback;
    start += needle.length();

    while (start < (int)payload.length() && payload[start] == ' ')
    {
        start++;
    }

    int end = start;
    while (end < (int)payload.length() && isDigit(payload[end]))
    {
        end++;
    }

    if (end == start)
        return fallback;
    return payload.substring(start, end).toInt();
}

String extractStringField(const String &payload, const char *fieldName, const char *fallback)
{
    String needle = String("\"") + fieldName + "\":\"";
    int start = payload.indexOf(needle);
    if (start < 0)
        return String(fallback);
    start += needle.length();

    int end = payload.indexOf("\"", start);
    if (end < 0)
        return String(fallback);

    return payload.substring(start, end);
}

framesize_t parseFrameSize(const String &s, framesize_t fallback)
{
    if (s == "QQVGA")
        return FRAMESIZE_QQVGA;
    if (s == "HQVGA")
        return FRAMESIZE_HQVGA;
    if (s == "QVGA")
        return FRAMESIZE_QVGA;
    if (s == "CIF")
        return FRAMESIZE_CIF;
    if (s == "VGA")
        return FRAMESIZE_VGA;
    return fallback;
}

void applyCameraSettings(int fps, int quality, const String &frameSizeStr)
{
    sensor_t *sensor = esp_camera_sensor_get();
    if (!sensor)
        return;

    fps = constrain(fps, 1, 15);
    quality = constrain(quality, 10, 30);

    currentFrameSize = parseFrameSize(frameSizeStr, currentFrameSize);
    currentJpegQuality = quality;
    frameIntervalMs = 1000 / fps;

    sensor->set_framesize(sensor, currentFrameSize);
    sensor->set_quality(sensor, currentJpegQuality);

    Serial.printf("[CAM] Applied settings: fps=%d quality=%d frame_size=%s\n",
                  fps, quality, frameSizeStr.c_str());
}

// =========================
// CAMERA
// =========================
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

    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK)
    {
        Serial.printf("[CAM] init failed: 0x%x\n", err);
        return false;
    }

    sensor_t *sensor = esp_camera_sensor_get();
    if (sensor)
    {
        sensor->set_brightness(sensor, 0);
        sensor->set_contrast(sensor, 0);
        sensor->set_saturation(sensor, 0);
        sensor->set_gainceiling(sensor, (gainceiling_t)0);
        sensor->set_quality(sensor, currentJpegQuality);
        sensor->set_framesize(sensor, currentFrameSize);
    }

    Serial.println("[CAM] init OK");
    return true;
}

void streamOneFrame()
{
    camera_fb_t *fb = esp_camera_fb_get();

    if (!fb)
    {
        sendJson("{\"type\":\"camera_error\",\"message\":\"capture_failed\"}");
        return;
    }

    String meta = "{\"type\":\"frame_meta\",\"size\":" + String(fb->len) + "}";
    sendJson(meta);

    bool ok = webSocket.sendBIN(fb->buf, fb->len);
    if (!ok)
    {
        sendJson("{\"type\":\"camera_error\",\"message\":\"send_failed\"}");
    }

    esp_camera_fb_return(fb);
}

// =========================
// WIFI
// =========================
void connectWiFi()
{
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    Serial.print("[WIFI] Connecting");
    unsigned long start = millis();

    while (WiFi.status() != WL_CONNECTED)
    {
        delay(500);
        Serial.print(".");
        if (millis() - start > 30000)
        {
            Serial.println("\n[WIFI] Initial connect timeout, continuing with retries");
            return;
        }
    }

    wifiConnected = true;
    Serial.println();
    Serial.println("[WIFI] Connected");
    Serial.print("[WIFI] IP: ");
    Serial.println(WiFi.localIP());
}

void ensureWiFi()
{
    wl_status_t status = WiFi.status();
    wifiConnected = (status == WL_CONNECTED);

    if (!wifiConnected)
    {
        streamEnabled = false;
    }
}

// =========================
// WEBSOCKET
// =========================
void handleTextMessage(const String &payload)
{
    Serial.print("[WS] Text: ");
    Serial.println(payload);

    if (containsType(payload, "start_stream"))
    {
        int fps = extractIntField(payload, "fps", 8);
        int quality = extractIntField(payload, "quality", 12);
        String frameSize = extractStringField(payload, "frame_size", "QVGA");

        applyCameraSettings(fps, quality, frameSize);
        streamEnabled = true;
        sendStreamState();
        Serial.println("[APP] Stream enabled");
        return;
    }

    if (containsType(payload, "stop_stream"))
    {
        streamEnabled = false;
        sendStreamState();
        Serial.println("[APP] Stream disabled");
        return;
    }

    if (containsType(payload, "ping"))
    {
        sendJson("{\"type\":\"pong\",\"device_id\":\"" + String(DEVICE_ID) + "\"}");
        return;
    }
}

void webSocketEvent(WStype_t type, uint8_t *payload, size_t length)
{
    switch (type)
    {
    case WStype_DISCONNECTED:
        wsConnected = false;
        streamEnabled = false;
        Serial.println("[WS] Disconnected");
        break;

    case WStype_CONNECTED:
        wsConnected = true;
        Serial.print("[WS] Connected to: ");
        Serial.println((char *)payload);
        sendHello();
        sendStreamState();
        break;

    case WStype_TEXT:
        handleTextMessage(String((char *)payload));
        break;

    case WStype_BIN:
        Serial.printf("[WS] Unexpected binary message: %u bytes\n", (unsigned int)length);
        break;

    case WStype_ERROR:
        Serial.println("[WS] Error");
        break;

    case WStype_PING:
        Serial.println("[WS] Ping");
        break;

    case WStype_PONG:
        Serial.println("[WS] Pong");
        break;

    default:
        break;
    }
}

void initWebSocket()
{
    webSocket.begin(WS_HOST, WS_PORT, WS_PATH);
    webSocket.onEvent(webSocketEvent);
    webSocket.setReconnectInterval(5000);
    webSocket.enableHeartbeat(15000, 3000, 2);
}

// =========================
// SETUP / LOOP
// =========================
void setup()
{
    Serial.begin(115200);
    delay(1000);

    setFlash(false);

    Serial.println();
    Serial.println("=== ESP32-CAM WebSocket Client ===");

    connectWiFi();

    if (!initCamera())
    {
        Serial.println("[APP] Camera failed to initialize");
    }

    initWebSocket();
    Serial.println("[APP] Ready");
}

void loop()
{
    ensureWiFi();
    webSocket.loop();

    unsigned long now = millis();

    if (wsConnected && now - lastHeartbeatMs >= 10000)
    {
        lastHeartbeatMs = now;
        sendHeartbeat();
    }

    if (wsConnected && streamEnabled && now - lastFrameMs >= frameIntervalMs)
    {
        lastFrameMs = now;
        streamOneFrame();
    }

    delay(2);
}