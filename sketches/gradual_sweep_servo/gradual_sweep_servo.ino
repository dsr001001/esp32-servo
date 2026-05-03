#include <ESP32Servo.h>
Servo myservo;

const int STEP = 10;        // degrees per step
const int STEP_DELAY = 30;  // ms between steps — lower = smoother/faster
const int HOLD = 5000;      // ms to wait at endpoints

void setup() {
  myservo.setPeriodHertz(50);
  myservo.attach(13, 500, 2400);
}

void loop() {
  // Sweep up: 0 → 90
  for (int pos = 0; pos <= 90; pos += STEP) {
    myservo.write(pos);
    delay(STEP_DELAY);
  }
  delay(HOLD);  // hold at 90

  // Sweep down: 90 → 0
  for (int pos = 90; pos >= 0; pos -= STEP) {
    myservo.write(pos);
    delay(STEP_DELAY);
  }
  delay(HOLD);  // hold at 0
}
