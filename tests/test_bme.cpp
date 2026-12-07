#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_BME680.h>

Adafruit_BME680 bmeEau;
Adafruit_BME680 bmeAir;
bool okEau, okAir;

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  okEau = bmeEau.begin(0x76, &Wire);
  okAir = bmeAir.begin(0x77, &Wire);
  Serial.printf("eau 0x76: %d air 0x77: %d\n", okEau, okAir);
  if (okEau) {
    bmeEau.setTemperatureOversampling(BME680_OS_8X);
    bmeEau.setHumidityOversampling(BME680_OS_2X);
    bmeEau.setPressureOversampling(BME680_OS_4X);
    bmeEau.setGasHeater(320, 150);
  }
  if (okAir) {
    bmeAir.setTemperatureOversampling(BME680_OS_8X);
    bmeAir.setHumidityOversampling(BME680_OS_2X);
    bmeAir.setPressureOversampling(BME680_OS_4X);
    bmeAir.setGasHeater(320, 150);
  }
}

void loop() {
  if (okEau && bmeEau.performReading()) {
    Serial.printf("eau T=%.2f P=%.1f H=%.1f\n",
      bmeEau.temperature, bmeEau.pressure/100.0, bmeEau.humidity);
  }
  if (okAir && bmeAir.performReading()) {
    Serial.printf("air T=%.2f P=%.1f H=%.1f\n",
      bmeAir.temperature, bmeAir.pressure/100.0, bmeAir.humidity);
  }
  delay(1000);
}
