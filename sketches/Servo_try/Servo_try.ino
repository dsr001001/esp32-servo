#include <ESP32Servo.h>

Servo myservo;

void setup() {
  myservo.setPeriodHertz(50);
  myservo.attach(13, 500, 2400);
}

void loop() {
  myservo.write(90);
  delay(1500);

  myservo.write(45);
  delay(1500);

  myservo.write(135);
  delay(1500);
}
