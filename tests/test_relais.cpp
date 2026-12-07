// test LED pompe GPIO 26 + LED bulleur GPIO 27
#include <Arduino.h>

#define LED_PUMP 26
#define LED_BUB  27

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("=== TEST POMPE + BULLEUR ===");
  pinMode(LED_PUMP, OUTPUT);
  pinMode(LED_BUB, OUTPUT);
  digitalWrite(LED_PUMP, LOW);
  digitalWrite(LED_BUB, LOW);
}

void loop() {
  Serial.println("POMPE ON");
  digitalWrite(LED_PUMP, HIGH);
  delay(2000);
  Serial.println("POMPE OFF");
  digitalWrite(LED_PUMP, LOW);
  delay(1000);

  Serial.println("BULLEUR ON");
  digitalWrite(LED_BUB, HIGH);
  delay(2000);
  Serial.println("BULLEUR OFF");
  digitalWrite(LED_BUB, LOW);
  delay(1000);

  Serial.println("LES DEUX ON");
  digitalWrite(LED_PUMP, HIGH);
  digitalWrite(LED_BUB, HIGH);
  delay(2000);
  digitalWrite(LED_PUMP, LOW);
  digitalWrite(LED_BUB, LOW);
  Serial.println("--- cycle ---");
  delay(1500);
}
