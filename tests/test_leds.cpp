// test 5 LEDs - chaque LED s'allume 1s à tour de rôle
#include <Arduino.h>

const int leds[] = {13, 19, 14, 32, 33};
const char* noms[] = {"SYS", "CHAUFFE", "POMPE", "BULLEUR", "ALARME"};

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
