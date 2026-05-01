#include <WiFi.h>
#include <WebSocketsClient.h>
#include "esp_camera.h"
#include "FS.h"
#include "SD_MMC.h"

// ── Config (loaded from SD) ────────────────────────────────────────────────
static String   WIFI_SSID       = "";
static String   WIFI_PASS       = "";
static String   WS_HOST         = "100.64.213.192";
static uint16_t WS_PORT         = 8000;
static String   WS_PATH         = "/ws/camera";
static String   STREAMING_TYPE  = "low";   // "low" or "high"
static uint32_t HIGH_INTERVAL_S = 5;       // seconds between high-quality frames

// ── Pin map (AI Thinker) ───────────────────────────────────────────────────
#define PWDN_GPIO_NUM   32
#define RESET_GPIO_NUM  -1
#define XCLK_GPIO_NUM    0
#define SIOD_GPIO_NUM   26
#define SIOC_GPIO_NUM   27
#define Y9_GPIO_NUM     35
#define Y8_GPIO_NUM     34
#define Y7_GPIO_NUM     39
#define Y6_GPIO_NUM     36
#define Y5_GPIO_NUM     21
#define Y4_GPIO_NUM     19
#define Y3_GPIO_NUM     18
#define Y2_GPIO_NUM      5
#define VSYNC_GPIO_NUM  25
#define HREF_GPIO_NUM   23
#define PCLK_GPIO_NUM   22
#define FLASH_GPIO_NUM   4

// ── Runtime state ──────────────────────────────────────────────────────────
WebSocketsClient webSocket;

String   deviceId    = "";
bool     wsConnected = false;
bool     joined      = false;
bool     streamEnabled = false;

unsigned long lastHeartbeatMs = 0;
unsigned long lastFrameMs     = 0;
unsigned long lastHighFrameMs = 0;

static uint8_t FLASH_BRIGHTNESS = 20;

// Low-mode settings (set by start-stream message)
uint16_t    frameIntervalMs    = 125;
framesize_t currentFrameSize   = FRAMESIZE_QVGA;
int         currentJpegQuality = 12;

// ── Flash helpers ──────────────────────────────────────────────────────────
void flashOn()
{
    ledcWrite(FLASH_GPIO_NUM, FLASH_BRIGHTNESS);
}

void flashOff()
{
    ledcWrite(FLASH_GPIO_NUM, 0);
}

// ── SD config loader ───────────────────────────────────────────────────────
String trimStr(const String &s)
{
    int start = 0, end = (int)s.length() - 1;
    while (start <= end && (s[start] == ' ' || s[start] == '\r' || s[start] == '\n')) start++;
    while (end >= start && (s[end]   == ' ' || s[end]   == '\r' || s[end]   == '\n')) end--;
    return s.substring(start, end + 1);
}

void loadConfigFromSD()
{
    if (!SD_MMC.begin("/sdcard", true))
    {
        Serial.println("[sd] mount failed – using defaults");
        return;
    }

    File f = SD_MMC.open("/config.txt", FILE_READ);
    if (!f)
    {
        Serial.println("[sd] config.txt not found – using defaults");
        SD_MMC.end();
        return;
    }

    Serial.println("[sd] reading config.txt");
    while (f.available())
    {
        String line = trimStr(f.readStringUntil('\n'));
        if (line.length() == 0 || line.startsWith("#")) continue;

        int sep = line.indexOf('=');
        if (sep < 0) continue;

        String key = trimStr(line.substring(0, sep));
        String val = trimStr(line.substring(sep + 1));

        if      (key == "wifi_ssid")       WIFI_SSID       = val;
        else if (key == "wifi_pass")       WIFI_PASS       = val;
        else if (key == "ws_host")         WS_HOST         = val;
        else if (key == "ws_port")         WS_PORT         = (uint16_t)val.toInt();
        else if (key == "ws_path")         WS_PATH         = val;
        else if (key == "streaming_type")  STREAMING_TYPE  = val;
        else if (key == "high_interval")   HIGH_INTERVAL_S = (uint32_t)val.toInt();
        else if (key == "flash_brightness") FLASH_BRIGHTNESS = (uint8_t)val.toInt();

        Serial.printf("[sd] %s = %s\n", key.c_str(),
                      key == "wifi_pass" ? "***" : val.c_str());
    }

    f.close();
    SD_MMC.end();
    Serial.println("[sd] config loaded");
}

// ── JSON helpers ───────────────────────────────────────────────────────────
bool containsType(const String &payload, const char *typeName)
{
    return payload.indexOf(String("\"type\":\"") + typeName + "\"") >= 0;
}

String extractStringField(const String &payload, const char *fieldName)
{
    String needle = String("\"") + fieldName + "\":\"";
    int start = payload.indexOf(needle);
    if (start < 0) return "";
    start += needle.length();
    int end = payload.indexOf("\"", start);
    if (end < 0) return "";
    return payload.substring(start, end);
}

void sendJson(const String &msg)
{
    if (wsConnected) webSocket.sendTXT(msg.c_str());
}

void sendJoin()
{
    sendJson("{\"type\":\"join\",\"joined\":\"camera\"}");
}

void sendHeartbeat()
{
    if (!joined || deviceId.isEmpty()) return;
    sendJson(
        "{\"type\":\"heartbeat\",\"device-id\":\"" + deviceId +
        "\",\"memory-status\":" + String(ESP.getFreeHeap()) +
        ",\"is-connected\":true,\"is-streaming\":" +
        String(streamEnabled ? "true" : "false") +
        ",\"streaming-type\":\"" + STREAMING_TYPE + "\"}"
    );
}

framesize_t parseFrameSize(const String &name)
{
    if (name == "QQVGA") return FRAMESIZE_QQVGA;
    if (name == "HQVGA") return FRAMESIZE_HQVGA;
    if (name == "QVGA")  return FRAMESIZE_QVGA;
    if (name == "CIF")   return FRAMESIZE_CIF;
    if (name == "VGA")   return FRAMESIZE_VGA;
    return currentFrameSize;
}

// ── Camera init ────────────────────────────────────────────────────────────
bool initCamera()
{
    camera_config_t config;
    config.ledc_channel  = LEDC_CHANNEL_0;
    config.ledc_timer    = LEDC_TIMER_0;
    config.pin_d0        = Y2_GPIO_NUM;
    config.pin_d1        = Y3_GPIO_NUM;
    config.pin_d2        = Y4_GPIO_NUM;
    config.pin_d3        = Y5_GPIO_NUM;
    config.pin_d4        = Y6_GPIO_NUM;
    config.pin_d5        = Y7_GPIO_NUM;
    config.pin_d6        = Y8_GPIO_NUM;
    config.pin_d7        = Y9_GPIO_NUM;
    config.pin_xclk      = XCLK_GPIO_NUM;
    config.pin_pclk      = PCLK_GPIO_NUM;
    config.pin_vsync     = VSYNC_GPIO_NUM;
    config.pin_href      = HREF_GPIO_NUM;
    config.pin_sccb_sda  = SIOD_GPIO_NUM;
    config.pin_sccb_scl  = SIOC_GPIO_NUM;
    config.pin_pwdn      = PWDN_GPIO_NUM;
    config.pin_reset     = RESET_GPIO_NUM;
    config.xclk_freq_hz  = 20000000;
    config.pixel_format  = PIXFORMAT_JPEG;

    if (psramFound())
    {
        config.frame_size   = currentFrameSize;
        config.jpeg_quality = currentJpegQuality;
        config.fb_count     = 2;
        config.grab_mode    = CAMERA_GRAB_LATEST;
    }
    else
    {
        config.frame_size   = FRAMESIZE_QQVGA;
        config.jpeg_quality = 14;
        config.fb_count     = 1;
        config.grab_mode    = CAMERA_GRAB_WHEN_EMPTY;
    }

    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK)
    {
        Serial.printf("[camera] init failed: 0x%x\n", err);
        return false;
    }

    sensor_t *s = esp_camera_sensor_get();
    if (s) {
        s->set_quality(s, currentJpegQuality);
        s->set_framesize(s, currentFrameSize);
    }

    Serial.println("[camera] ready");
    return true;
}

void applySensorSettings(framesize_t fs, int quality)
{
    sensor_t *s = esp_camera_sensor_get();
    if (!s) return;
    s->set_framesize(s, fs);
    s->set_quality(s, quality);
}

// ── Frame streaming ────────────────────────────────────────────────────────

// Capture and send one frame at the given sensor settings.
// Flash is on for the duration of capture then turned off.
void captureAndSend(framesize_t fs, int quality)
{
    applySensorSettings(fs, quality);

    // Discard a stale frame after changing resolution
    camera_fb_t *stale = esp_camera_fb_get();
    if (stale) esp_camera_fb_return(stale);

    camera_fb_t *frame = esp_camera_fb_get();

    if (!frame)
    {
        Serial.println("[stream] capture failed");
        return;
    }

    if (!webSocket.sendBIN(frame->buf, frame->len))
        Serial.println("[stream] send failed");

    esp_camera_fb_return(frame);
}

void streamLowFrame()
{
    captureAndSend(currentFrameSize, currentJpegQuality);
}

void streamHighFrame()
{
    // Full UXGA, best JPEG quality
    captureAndSend(FRAMESIZE_UXGA, 1);

    // Restore low-mode sensor settings for next low frame (if ever switched)
    applySensorSettings(currentFrameSize, currentJpegQuality);
}

// ── WebSocket messages ─────────────────────────────────────────────────────
void handleTextMessage(const String &payload)
{
    if (containsType(payload, "joined"))
    {
        deviceId = extractStringField(payload, "device-id");
        joined   = !deviceId.isEmpty();
        if (joined) { Serial.print("[ws] joined as "); Serial.println(deviceId); }
        return;
    }

    if (!joined) return;

    if (containsType(payload, "start-stream"))
    {
        currentFrameSize = parseFrameSize(extractStringField(payload, "frame-size"));
        applySensorSettings(currentFrameSize, currentJpegQuality);
        streamEnabled   = true;
        flashOn();   
        lastHighFrameMs = 0;
        Serial.printf("[stream] started (mode: %s)\n", STREAMING_TYPE.c_str());
        return;
    }

    if (containsType(payload, "end-stream"))
    {
        streamEnabled = false;
        flashOff();
        Serial.println("[stream] stopped");
    }
}

void webSocketEvent(WStype_t type, uint8_t *payload, size_t length)
{
    switch (type)
    {
    case WStype_CONNECTED:
        wsConnected = true; joined = false; deviceId = "";
        Serial.println("[ws] connected");
        sendJoin();
        break;
    case WStype_DISCONNECTED:
        wsConnected = false; joined = false; streamEnabled = false; deviceId = "";
        flashOff();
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

// ── WiFi ───────────────────────────────────────────────────────────────────
void connectWiFi()
{
    if (WIFI_SSID.isEmpty())
    {
        Serial.println("[wifi] ERROR: no SSID in config.txt – halting");
        while (true) delay(5000);
    }

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID.c_str(), WIFI_PASS.c_str());

    Serial.printf("[wifi] connecting to '%s'", WIFI_SSID.c_str());
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED)
    {
        if (millis() - start > 30000) { Serial.println("\n[wifi] timeout – restarting"); ESP.restart(); }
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

// ── Main ───────────────────────────────────────────────────────────────────
void setup()
{
    Serial.begin(115200);
    delay(1000);
    Serial.println("\nESP32 AI Thinker camera");

    ledcAttach(FLASH_GPIO_NUM, 5000, 8);     // 5 kHz, 8-bit resolution (0–255)
    flashOff();

    loadConfigFromSD();
    connectWiFi();
    initCamera();
    setupWebSocket();
}

void loop()
{
    webSocket.loop();
    unsigned long now = millis();

    // Heartbeat
    if (wsConnected && joined && now - lastHeartbeatMs >= 5000)
    {
        lastHeartbeatMs = now;
        sendHeartbeat();
    }

    if (wsConnected && joined && streamEnabled)
    {
        bool isHigh = (STREAMING_TYPE == "high");
        uint32_t intervalMs = isHigh
            ? (HIGH_INTERVAL_S * 1000UL)
            : frameIntervalMs;

        unsigned long &lastMs = isHigh ? lastHighFrameMs : lastFrameMs;

        if (now - lastMs >= intervalMs)
        {
            lastMs = now;
            isHigh ? streamHighFrame() : streamLowFrame();
        }
    }

    delay(2);
}