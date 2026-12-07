#include <Arduino.h>

const int leds[] = {25, 26, 27, 32, 33};
const char* noms[] = {"chauffage", "pompe", "bulleur", "temp_ok", "alerte"};

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 5; i++) pinMode(leds[i], OUTPUT);
}

void loop() {
  for (int i = 0; i < 5; i++) {
    Serial.printf("LED %d %s GPIO%d\n", i+1, noms[i], leds[i]);
    digitalWrite(leds[i], HIGH);
    delay(1000);
    digitalWrite(leds[i], LOW);
  }
  delay(500);
}
