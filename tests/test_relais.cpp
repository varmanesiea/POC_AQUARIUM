#include <Arduino.h>

#define PUMP 26
#define BUB  27

void setup() {
  Serial.begin(115200);
  pinMode(PUMP, OUTPUT);
  pinMode(BUB, OUTPUT);
}

void loop() {
  digitalWrite(PUMP, HIGH); delay(2000);
  digitalWrite(PUMP, LOW);  delay(1000);
  digitalWrite(BUB, HIGH);  delay(2000);
  digitalWrite(BUB, LOW);   delay(1000);
  digitalWrite(PUMP, HIGH); digitalWrite(BUB, HIGH); delay(2000);
  digitalWrite(PUMP, LOW);  digitalWrite(BUB, LOW);  delay(1500);
}
