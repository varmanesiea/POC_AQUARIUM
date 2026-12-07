// test resistance chauffe GPIO 25 (PWM) + LED chauffe GPIO 19
// rampe 0% -> 100% -> 0% sur 10 secondes
#include <Arduino.h>

#define PIN_HEATER 25
#define LED_HEAT 19
#define CH_H 0
#define CH_L 1

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("=== TEST CHAUFFE PWM ===");
  ledcSetup(CH_H, 1000, 8);
  ledcAttachPin(PIN_HEATER, CH_H);
  ledcSetup(CH_L, 1000, 8);
  ledcAttachPin(LED_HEAT, CH_L);
}

void loop() {
  // montée
  for (int d = 0; d <= 255; d += 5) {
    ledcWrite(CH_H, d);
    ledcWrite(CH_L, d);
    Serial.printf("duty = %d (%.0f %%)\n", d, (d/255.0)*100);
    delay(100);
  }
  // descente
  for (int d = 255; d >= 0; d -= 5) {
    ledcWrite(CH_H, d);
    ledcWrite(CH_L, d);
    Serial.printf("duty = %d (%.0f %%)\n", d, (d/255.0)*100);
    delay(100);
  }
  Serial.println("--- cycle ---");
  delay(1000);
}
