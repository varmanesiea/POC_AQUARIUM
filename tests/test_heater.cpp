#include <Arduino.h>

void setup() {
  Serial.begin(115200);
  ledcSetup(0, 1000, 8);
  ledcAttachPin(25, 0);
}

void loop() {
  for (int d = 0; d <= 255; d += 5) {
    ledcWrite(0, d);
    delay(100);
  }
  for (int d = 255; d >= 0; d -= 5) {
    ledcWrite(0, d);
    delay(100);
  }
}
