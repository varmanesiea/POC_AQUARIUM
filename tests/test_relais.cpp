// test pompe GPIO 26 + bulleur GPIO 27 (relais/mosfet)
#include <Arduino.h>

#define PIN_PUMP 26
#define PIN_BUB 27

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("=== TEST POMPE + BULLEUR ===");
  pinMode(PIN_PUMP, OUTPUT);
  pinMode(PIN_BUB, OUTPUT);
  digitalWrite(PIN_PUMP, LOW);
  digitalWrite(PIN_BUB, LOW);
}

void loop() {
  Serial.println("POMPE ON");
  digitalWrite(PIN_PUMP, HIGH);
  delay(2000);
  Serial.println("POMPE OFF");
  digitalWrite(PIN_PUMP, LOW);
  delay(1000);

  Serial.println("BULLEUR ON");
  digitalWrite(PIN_BUB, HIGH);
  delay(2000);
  Serial.println("BULLEUR OFF");
  digitalWrite(PIN_BUB, LOW);
  delay(1000);

  Serial.println("LES DEUX ON");
  digitalWrite(PIN_PUMP, HIGH);
  digitalWrite(PIN_BUB, HIGH);
  delay(2000);
  digitalWrite(PIN_PUMP, LOW);
  digitalWrite(PIN_BUB, LOW);
  Serial.println("--- cycle ---");
  delay(1500);
}
