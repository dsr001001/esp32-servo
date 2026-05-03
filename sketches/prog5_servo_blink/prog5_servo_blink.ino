#include <ESP32Servo.h>

Servo myservo;

#define LED_PIN 2

const int POSITIONS[] = {60, 90, 120};
const int BLINKS[]    = { 1,  2,   2};   // LED pattern: 1-2-2 | 1-2-2 | ...
const int N_STEPS     = 3;

const int BLINK_ON  = 100;  // ms LED on
const int BLINK_GAP = 100;  // ms between blinks in a group
const int HOLD      = 300;  // ms servo settles before blinking
const int PAUSE     = 350;  // ms after blink group before next move
const int SNAP_BACK = 600;  // ms pause after snapping back to 60

void blink(int n) {
  for (int i = 0; i < n; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(BLINK_ON);
    digitalWrite(LED_PIN, LOW);
    if (i < n - 1) delay(BLINK_GAP);
  }
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  myservo.setPeriodHertz(50);
  myservo.attach(13, 500, 2400);
}

void loop() {
  for (int i = 0; i < N_STEPS; i++) {
    myservo.write(POSITIONS[i]);
    delay(HOLD);
    blink(BLINKS[i]);
    delay(PAUSE);
  }
  // snap back to start — the beat that resets the 1-2-2 cycle
  myservo.write(POSITIONS[0]);
  delay(SNAP_BACK);
}
