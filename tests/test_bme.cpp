// test 2x BME280 (0x76 eau, 0x77 air)
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_BME280.h>

Adafruit_BME280 bmeEau;
Adafruit_BME280 bmeAir;
bool okEau, okAir;

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("=== TEST BME280 x2 ===");
  Wire.begin(21, 22);
  okEau = bmeEau.begin(0x76, &Wire);
  okAir = bmeAir.begin(0x77, &Wire);
  Serial.printf("BME eau (0x76): %s\n", okEau ? "OK" : "FAIL");
  Serial.printf("BME air (0x77): %s\n", okAir ? "OK" : "FAIL");
}

void loop() {
  if (okEau) {
    Serial.printf("[EAU] T=%.2f C | P=%.1f hPa | H=%.1f %%\n",
      bmeEau.readTemperature(),
      bmeEau.readPressure() / 100.0,
      bmeEau.readHumidity());
  }
  if (okAir) {
    Serial.printf("[AIR] T=%.2f C | P=%.1f hPa | H=%.1f %%\n",
      bmeAir.readTemperature(),
      bmeAir.readPressure() / 100.0,
      bmeAir.readHumidity());
  }
  Serial.println("---");
  delay(1000);
}
