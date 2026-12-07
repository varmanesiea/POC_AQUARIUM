// test 5 LEDs - chaque LED s'allume 1s a tour de role
#include <Arduino.h>

const int leds[] = {25, 26, 27, 32, 33};
const char* noms[] = {"CHAUFFAGE", "POMPE", "BULLEUR", "TEMP_OK", "ALERTE"};

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("=== TEST LEDS ===");
  for (int i = 0; i < 5; i++) pinMode(leds[i], OUTPUT);
}

void loop() {
  for (int i = 0; i < 5; i++) {
    Serial.printf("LED %d (%s) GPIO %d ON\n", i+1, noms[i], leds[i]);
    digitalWrite(leds[i], HIGH);
    delay(1000);
    digitalWrite(leds[i], LOW);
  }
  Serial.println("--- cycle ---");
  delay(500);
}
