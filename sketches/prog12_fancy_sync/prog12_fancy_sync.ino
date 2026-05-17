#include <ESP32Servo.h>
#include <WiFi.h>
#include <ArduinoOTA.h>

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

enum State { SWEEP_UP, SWEEP_DOWN, HOLD };
State         state    = HOLD;
unsigned long stateAt  = 0;
unsigned long lastMs   = 0;
float         ledPhase = 0.0f;  // 0–1, one full blink cycle

void setState(State s) {
  state    = s;
  stateAt  = millis();
  ledPhase = 0.0f;
}

// Phase-accumulator blink: advances at `freq` Hz, returns true when LED should be on.
// 50% duty cycle — LED on for first half of each cycle.
bool tickLED(float freq, unsigned long dt_ms) {
  ledPhase += freq * (dt_ms * 0.001f);
  while (ledPhase >= 1.0f) ledPhase -= 1.0f;
  return ledPhase < 0.5f;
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
  } else {
    Serial.println("WiFi failed — running without OTA");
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
      // Servo sweeps 45° → 135°; LED accelerates 1 Hz → 10 Hz in sync
      myservo.write(POS_LOW + (int)((POS_HIGH - POS_LOW) * progress));
      digitalWrite(LED_PIN, tickLED(1.0f + progress * 9.0f, dt) ? HIGH : LOW);
      if (elapsed >= SWEEP_MS) {
        digitalWrite(LED_PIN, LOW);
        setState(SWEEP_DOWN);
      }
      break;

    case SWEEP_DOWN: {
      // Servo returns 135° → 45°; LED decelerates 10 Hz → 1 Hz in sync
      float p = (float)elapsed / SWEEP_MS;
      if (p > 1.0f) p = 1.0f;
      myservo.write(POS_HIGH - (int)((POS_HIGH - POS_LOW) * p));
      digitalWrite(LED_PIN, tickLED(10.0f - p * 9.0f, dt) ? HIGH : LOW);
      if (elapsed >= SWEEP_MS) {
        myservo.write(POS_MID);
        digitalWrite(LED_PIN, LOW);
        setState(HOLD);
      }
      break;
    }

    case HOLD: {
      // Heartbeat: du-DUM every 900 ms while servo rests at centre
      const long B1_ON  = 80;
      const long GAP    = 100;
      const long B2_ON  = 130;
      const long CYCLE  = 900;
      long t = (long)(elapsed % CYCLE);
      bool on = (t < B1_ON) ||
                (t >= B1_ON + GAP && t < B1_ON + GAP + B2_ON);
      digitalWrite(LED_PIN, on ? HIGH : LOW);
      if (elapsed >= REST_MS) {
        digitalWrite(LED_PIN, LOW);
        setState(SWEEP_UP);
      }
      break;
    }
  }
}
