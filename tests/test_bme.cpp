// test 2x BME680 (0x76 eau SDO=GND, 0x77 air SDO=3V3)
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_BME680.h>

Adafruit_BME680 bmeEau;
Adafruit_BME680 bmeAir;
bool okEau, okAir;

void cfg(Adafruit_BME680& b) {
  b.setTemperatureOversampling(BME680_OS_8X);
  b.setHumidityOversampling(BME680_OS_2X);
  b.setPressureOversampling(BME680_OS_4X);
  b.setIIRFilterSize(BME680_FILTER_SIZE_3);
  b.setGasHeater(320, 150);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("=== TEST BME680 x2 ===");
  Wire.begin(21, 22);
  okEau = bmeEau.begin(0x76, &Wire);
  okAir = bmeAir.begin(0x77, &Wire);
  Serial.printf("BME eau (0x76): %s\n", okEau ? "OK" : "FAIL");
  Serial.printf("BME air (0x77): %s\n", okAir ? "OK" : "FAIL");
  if (okEau) cfg(bmeEau);
  if (okAir) cfg(bmeAir);
}

void loop() {
  if (okEau && bmeEau.performReading()) {
    Serial.printf("[EAU] T=%.2f C | P=%.1f hPa | H=%.1f %% | Gaz=%.1f kOhm\n",
      bmeEau.temperature,
      bmeEau.pressure / 100.0,
      bmeEau.humidity,
      bmeEau.gas_resistance / 1000.0);
  }
  if (okAir && bmeAir.performReading()) {
    Serial.printf("[AIR] T=%.2f C | P=%.1f hPa | H=%.1f %% | Gaz=%.1f kOhm\n",
      bmeAir.temperature,
      bmeAir.pressure / 100.0,
      bmeAir.humidity,
      bmeAir.gas_resistance / 1000.0);
  }
  Serial.println("---");
  delay(1000);
}
