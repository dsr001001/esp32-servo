#include <ESP32Servo.h>
#include <WiFi.h>
#include <ArduinoOTA.h>

Servo myservo;

#define LED_PIN 2

#include "secrets.h"
const char* SSID     = WIFI_SSID;
const char* PASSWORD = WIFI_PASS;

const int POSITIONS[] = {60, 90, 120};
const int BLINKS[]    = { 1,  2,   2};
const int N_STEPS     = 3;

const int BLINK_ON  = 60;
const int BLINK_GAP = 60;
const int HOLD      = 300;
const int PAUSE     = 350;
const int SNAP_BACK = 150;

// State machine
enum State { MOVING, BLINKING, PAUSING, SNAPPING };
State state      = MOVING;
int   step       = 0;
int   blinksDone = 0;
bool  ledOn      = false;
unsigned long stateAt = 0;

void setState(State s) {
  state   = s;
  stateAt = millis();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);

  myservo.setPeriodHertz(50);
  myservo.attach(13, 500, 2400);

  WiFi.begin(SSID, PASSWORD);
  Serial.print("Connecting to WiFi");
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
    ArduinoOTA.setHostname("esp32-servo");
    ArduinoOTA.begin();
    Serial.println("OTA ready");
  } else {
    Serial.println("WiFi failed — running without OTA");
  }

  myservo.write(POSITIONS[0]);
  setState(MOVING);
}

void loop() {
  ArduinoOTA.handle();

  unsigned long now = millis();

  switch (state) {

    case MOVING:
      if (now - stateAt >= HOLD) {
        blinksDone = 0;
        ledOn      = false;
        setState(BLINKING);
      }
      break;

    case BLINKING: {
      int needed = BLINKS[step];
      unsigned long period = BLINK_ON + BLINK_GAP;
      int tick = (now - stateAt) / (BLINK_ON + BLINK_GAP);

      if (tick >= needed) {
        digitalWrite(LED_PIN, LOW);
        setState(PAUSING);
        break;
      }
      int phase = (now - stateAt) % period;
      bool shouldBeOn = (phase < BLINK_ON) && (tick < needed);
      if (shouldBeOn != ledOn) {
        ledOn = shouldBeOn;
        digitalWrite(LED_PIN, ledOn ? HIGH : LOW);
      }
      break;
    }

    case PAUSING:
      if (now - stateAt >= PAUSE) {
        step++;
        if (step >= N_STEPS) {
          // snap back
          step = 0;
          myservo.write(POSITIONS[0]);
          setState(SNAPPING);
        } else {
          myservo.write(POSITIONS[step]);
          setState(MOVING);
        }
      }
      break;

    case SNAPPING:
      if (now - stateAt >= SNAP_BACK) {
        setState(MOVING);
      }
      break;
  }
}
