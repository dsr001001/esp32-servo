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
const long SWEEP_MS = 2000;   // slow sweep — less current spike
const long REST_MS  = 4000;   // long rest at centre — servo relaxed, low draw
const long LED_ON   = 80;     // brief single pulse during rest
const long LED_OFF  = REST_MS - LED_ON;

enum State { SWEEP_UP, SWEEP_DOWN, HOLD };
State        state   = HOLD;
unsigned long stateAt = 0;

void setState(State s) { state = s; stateAt = millis(); }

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

  unsigned long elapsed = millis() - stateAt;
  float t = (float)elapsed / SWEEP_MS;
  if (t > 1.0f) t = 1.0f;

  switch (state) {

    case SWEEP_UP:
      myservo.write(POS_LOW + (int)((POS_HIGH - POS_LOW) * t));
      if (elapsed >= SWEEP_MS) setState(SWEEP_DOWN);
      break;

    case SWEEP_DOWN:
      myservo.write(POS_HIGH - (int)((POS_HIGH - POS_LOW) * t));
      if (elapsed >= SWEEP_MS) {
        myservo.write(POS_MID);
        setState(HOLD);
      }
      break;

    case HOLD:
      // one brief LED blip near the start of the rest, then dark
      digitalWrite(LED_PIN, elapsed < LED_ON ? HIGH : LOW);
      if (elapsed >= REST_MS) setState(SWEEP_UP);
      break;
  }
}
