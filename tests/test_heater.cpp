// test LED chauffage PWM GPIO 25
// rampe 0% -> 100% -> 0% sur 10 secondes
#include <Arduino.h>

#define LED_HEAT 25
#define CH_H 0

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("=== TEST CHAUFFAGE PWM ===");
  ledcSetup(CH_H, 1000, 8);
  ledcAttachPin(LED_HEAT, CH_H);
}

void loop() {
  // montee
  for (int d = 0; d <= 255; d += 5) {
    ledcWrite(CH_H, d);
    Serial.printf("duty = %d (%.0f %%)\n", d, (d/255.0)*100);
    delay(100);
  }
  // descente
  for (int d = 255; d >= 0; d -= 5) {
    ledcWrite(CH_H, d);
    Serial.printf("duty = %d (%.0f %%)\n", d, (d/255.0)*100);
    delay(100);
  }
  Serial.println("--- cycle ---");
  delay(1000);
}
