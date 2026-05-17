#include <ESP32Servo.h>

Servo myservo;

void setup() {
  myservo.setPeriodHertz(50);
  myservo.attach(13, 500, 2400);
}

void loop() {
  // your code here
}
