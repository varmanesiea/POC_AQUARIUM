#include <Arduino.h>
#include <ESP32Servo.h>

Servo s;

void setup() {
  Serial.begin(115200);
  ESP32PWM::allocateTimer(2);
  s.setPeriodHertz(50);
  s.attach(18, 500, 2400);
  s.write(0);
}

void loop() {
  int pos[] = {0, 45, 90, 135, 180, 90, 0};
  for (int i = 0; i < 7; i++) {
    Serial.printf("angle %d\n", pos[i]);
    s.write(pos[i]);
    delay(800);
  }
}
