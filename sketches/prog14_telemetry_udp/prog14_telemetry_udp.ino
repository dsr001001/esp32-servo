#include <ESP32Servo.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <WiFiUdp.h>

Servo myservo;
#define LED_PIN 2

#include "secrets.h"
const char* SSID     = WIFI_SSID;
const char* PASSWORD = WIFI_PASS;

const int  POS_LOW  = 45;
const int  POS_HIGH = 135;
const int  POS_MID  = 90;
const long SWEEP_MS = 2000;
const long REST_MS  = 4000;

const int  UDP_PORT    = 4210;
const long TELEM_EVERY = 100;  // ms between telemetry packets

WiFiUDP udp;
IPAddress broadcastIP;

enum State { SWEEP_UP, SWEEP_DOWN, HOLD };
State         state    = HOLD;
unsigned long stateAt  = 0;
unsigned long lastMs   = 0;
unsigned long lastTelem = 0;
float         ledPhase = 0.0f;
int           curPos   = POS_MID;

void setState(State s) {
  state    = s;
  stateAt  = millis();
  ledPhase = 0.0f;
}

bool tickLED(float freq, unsigned long dt_ms) {
  ledPhase += freq * (dt_ms * 0.001f);
  while (ledPhase >= 1.0f) ledPhase -= 1.0f;
  return ledPhase < 0.5f;
}

const char* stateName() {
  switch (state) {
    case SWEEP_UP:   return "SWEEP_UP";
    case SWEEP_DOWN: return "SWEEP_DOWN";
    case HOLD:       return "HOLD";
  }
  return "?";
}

void sendTelemetry(unsigned long elapsed, float progress) {
  char buf[80];
  snprintf(buf, sizeof(buf), "%s pos=%d progress=%d elapsed=%lu\n",
           stateName(), curPos, (int)(progress * 100), elapsed);
  udp.beginPacket(broadcastIP, UDP_PORT);
  udp.write((uint8_t*)buf, strlen(buf));
  udp.endPacket();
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

    // derive broadcast address from local IP + subnet
    IPAddress local  = WiFi.localIP();
    IPAddress subnet = WiFi.subnetMask();
    for (int i = 0; i < 4; i++)
      broadcastIP[i] = (local[i] & subnet[i]) | (~subnet[i] & 0xFF);
    Serial.print("Broadcast: "); Serial.println(broadcastIP);

    udp.begin(UDP_PORT);
    ArduinoOTA.setHostname("esp32-servo");
    ArduinoOTA.begin();
    Serial.println("OTA + UDP telemetry ready");
  } else {
    Serial.println("WiFi failed — running without OTA/telemetry");
  }

  lastMs = millis();
  setState(HOLD);
}

void loop() {
  ArduinoOTA.handle();

  unsigned long now     = millis();
  unsigned long dt      = now - lastMs;
  lastMs = now;

  unsigned long elapsed = now - stateAt;
  float progress = (float)elapsed / SWEEP_MS;
  if (progress > 1.0f) progress = 1.0f;

  switch (state) {

    case SWEEP_UP:
      curPos = POS_LOW + (int)((POS_HIGH - POS_LOW) * progress);
      myservo.write(curPos);
      digitalWrite(LED_PIN, tickLED(1.0f + progress * 9.0f, dt) ? HIGH : LOW);
      if (elapsed >= SWEEP_MS) {
        digitalWrite(LED_PIN, LOW);
        setState(SWEEP_DOWN);
      }
      break;

    case SWEEP_DOWN: {
      float p = (float)elapsed / SWEEP_MS;
      if (p > 1.0f) p = 1.0f;
      curPos = POS_HIGH - (int)((POS_HIGH - POS_LOW) * p);
      myservo.write(curPos);
      digitalWrite(LED_PIN, tickLED(10.0f - p * 9.0f, dt) ? HIGH : LOW);
      if (elapsed >= SWEEP_MS) {
        myservo.write(POS_MID);
        curPos = POS_MID;
        digitalWrite(LED_PIN, LOW);
        setState(HOLD);
      }
      break;
    }

    case HOLD: {
      curPos = POS_MID;
      const long B1_ON = 80, GAP = 100, B2_ON = 130, CYCLE = 900;
      long t = (long)(elapsed % CYCLE);
      bool on = (t < B1_ON) || (t >= B1_ON + GAP && t < B1_ON + GAP + B2_ON);
      digitalWrite(LED_PIN, on ? HIGH : LOW);
      if (elapsed >= REST_MS) {
        digitalWrite(LED_PIN, LOW);
        setState(SWEEP_UP);
      }
      break;
    }
  }

  if (now - lastTelem >= TELEM_EVERY) {
    sendTelemetry(elapsed, progress);
    lastTelem = now;
  }
}
