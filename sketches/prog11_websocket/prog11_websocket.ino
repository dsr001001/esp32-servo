#include <ESP32Servo.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>

Servo myservo;
#define LED_PIN   2
#define BOOT_PIN  0   // BOOT button — hold to simulate obstacle

#include "secrets.h"
const char* SSID      = WIFI_SSID;
const char* PASSWORD  = WIFI_PASS;
const char* WS_SERVER = WS_HOST;
const int   WS_PORT   = 8765;

const int  POS_MIN   = 0;
const int  POS_MAX   = 180;
const long SWEEP_MS  = 3000;  // full sweep one way
const long REST_MS   = 500;
const long REPORT_MS = 100;   // stream at 10 Hz

enum State { SWEEP_UP, SWEEP_DOWN, HOLD, PAUSED };
State        state    = SWEEP_UP;
unsigned long stateAt  = 0;
unsigned long lastReport = 0;
unsigned long pauseUntil = 0;
int           cycle   = 0;
int           curPos  = POS_MIN;

WebSocketsClient ws;
bool wsReady = false;

void setState(State s) { state = s; stateAt = millis(); }

const char* stateName() {
  switch (state) {
    case SWEEP_UP:   return "sweep_up";
    case SWEEP_DOWN: return "sweep_down";
    case HOLD:       return "hold";
    case PAUSED:     return "paused";
  }
  return "unknown";
}

void sendTelemetry() {
  if (!wsReady) return;
  String msg = "{\"pos\":"     + String(curPos)         +
               ",\"state\":\"" + stateName()             + "\"" +
               ",\"cycle\":"   + String(cycle)           +
               ",\"uptime_ms\":" + String(millis())      + "}";
  ws.sendTXT(msg);
}

void onWsEvent(WStype_t type, uint8_t* payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      wsReady = true;
      break;
    case WStype_DISCONNECTED:
      wsReady = false;
      break;
    case WStype_TEXT: {
      StaticJsonDocument<128> doc;
      if (deserializeJson(doc, payload) == DeserializationError::Ok) {
        const char* cmd = doc["cmd"];
        if (cmd && strcmp(cmd, "pause") == 0) {
          long ms = doc["ms"] | 4000;
          pauseUntil = millis() + ms;
          myservo.write(curPos);   // hold current position
          setState(PAUSED);
          digitalWrite(LED_PIN, LOW);
        }
      }
      break;
    }
    default: break;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN,  OUTPUT);
  pinMode(BOOT_PIN, INPUT_PULLUP);

  myservo.setPeriodHertz(50);
  myservo.attach(13, 500, 2400);
  myservo.write(POS_MIN);

  WiFi.begin(SSID, PASSWORD);
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 15000)
    delay(500);

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("IP: "); Serial.println(WiFi.localIP());
    ArduinoOTA.setHostname("esp32-servo");
    ArduinoOTA.begin();
    ws.begin(WS_SERVER, WS_PORT, "/");
    ws.onEvent(onWsEvent);
    ws.setReconnectInterval(3000);
    Serial.println("OTA + WS ready");
  }

  setState(SWEEP_UP);
}

void loop() {
  ArduinoOTA.handle();
  ws.loop();

  unsigned long now     = millis();
  unsigned long elapsed = now - stateAt;
  float t = min(1.0f, (float)elapsed / SWEEP_MS);

  // BOOT button held = simulate obstacle (floods jitter into the stream)
  bool obstacle = (digitalRead(BOOT_PIN) == LOW);
  if (obstacle && state != PAUSED) delay(250);  // obvious jitter — simulates rubbing

  switch (state) {

    case SWEEP_UP:
      curPos = POS_MIN + (int)((POS_MAX - POS_MIN) * t);
      myservo.write(curPos);
      digitalWrite(LED_PIN, HIGH);
      if (elapsed >= SWEEP_MS) setState(SWEEP_DOWN);
      break;

    case SWEEP_DOWN:
      curPos = POS_MAX - (int)((POS_MAX - POS_MIN) * t);
      myservo.write(curPos);
      digitalWrite(LED_PIN, HIGH);
      if (elapsed >= SWEEP_MS) {
        cycle++;
        myservo.write(POS_MIN);
        curPos = POS_MIN;
        setState(HOLD);
      }
      break;

    case HOLD:
      digitalWrite(LED_PIN, LOW);
      if (elapsed >= REST_MS) setState(SWEEP_UP);
      break;

    case PAUSED:
      digitalWrite(LED_PIN, (now / 300) % 2);   // slow blink while paused
      if (now >= pauseUntil) setState(SWEEP_UP);
      break;
  }

  if (now - lastReport >= REPORT_MS) {
    lastReport = now;
    sendTelemetry();
  }
}
