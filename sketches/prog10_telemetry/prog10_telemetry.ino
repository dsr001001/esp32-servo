#include <ESP32Servo.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <HTTPClient.h>

Servo myservo;
#define LED_PIN 2

#include "secrets.h"
const char* SSID      = WIFI_SSID;
const char* PASSWORD  = WIFI_PASS;
const char* SERVER    = TELEMETRY_URL;

const int  POS_LOW  = 45;
const int  POS_HIGH = 135;
const int  POS_MID  = 90;
const long SWEEP_MS = 2000;
const long REST_MS  = 4000;
const long LED_ON   = 80;
const long POST_EVERY = 10000;  // send telemetry every 10 s

enum State { SWEEP_UP, SWEEP_DOWN, HOLD };
State         state    = HOLD;
unsigned long stateAt  = 0;
unsigned long lastPost = 0;
int           cycle    = 0;
int           curPos   = POS_MID;

void setState(State s) { state = s; stateAt = millis(); }

void postTelemetry() {
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  http.begin(SERVER);
  http.addHeader("Content-Type", "application/json");
  String body = "{\"cycle\":" + String(cycle) +
                ",\"pos\":"   + String(curPos) +
                ",\"uptime_s\":" + String(millis() / 1000) +
                ",\"rssi\":"  + String(WiFi.RSSI()) +
                ",\"heap\":"  + String(ESP.getFreeHeap()) + "}";
  http.POST(body);
  http.end();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);

  myservo.setPeriodHertz(50);
  myservo.attach(13, 500, 2400);
  myservo.write(POS_MID);

  WiFi.begin(SSID, PASSWORD);
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 15000)
    delay(500);

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("IP: "); Serial.println(WiFi.localIP());
    ArduinoOTA.setHostname("esp32-servo");
    ArduinoOTA.begin();
    Serial.println("OTA ready");
  }

  setState(HOLD);
}

void loop() {
  ArduinoOTA.handle();

  // periodic telemetry POST
  if (millis() - lastPost >= POST_EVERY) {
    lastPost = millis();
    postTelemetry();
  }

  unsigned long elapsed = millis() - stateAt;
  float t = (float)elapsed / SWEEP_MS;
  if (t > 1.0f) t = 1.0f;

  switch (state) {

    case SWEEP_UP:
      curPos = POS_LOW + (int)((POS_HIGH - POS_LOW) * t);
      myservo.write(curPos);
      if (elapsed >= SWEEP_MS) setState(SWEEP_DOWN);
      break;

    case SWEEP_DOWN:
      curPos = POS_HIGH - (int)((POS_HIGH - POS_LOW) * t);
      myservo.write(curPos);
      if (elapsed >= SWEEP_MS) {
        curPos = POS_MID;
        myservo.write(POS_MID);
        cycle++;
        setState(HOLD);
      }
      break;

    case HOLD:
      digitalWrite(LED_PIN, elapsed < LED_ON ? HIGH : LOW);
      if (elapsed >= REST_MS) setState(SWEEP_UP);
      break;
  }
}
