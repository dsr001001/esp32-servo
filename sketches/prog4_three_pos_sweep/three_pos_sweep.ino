#include <ESP32Servo.h>

Servo myservo;

const int POS_A = 60;   // degrees
const int POS_B = 90;
const int POS_C = 120;
const int HOLD  = 800;  // ms at each position

void goTo(int deg) {
  myservo.write(deg);
  delay(HOLD);
}

void setup() {
  myservo.setPeriodHertz(50);
  myservo.attach(13, 500, 2400);
}

void loop() {
  goTo(POS_A);
  goTo(POS_B);
  goTo(POS_C);
  goTo(POS_B);
  goTo(POS_A);
}
