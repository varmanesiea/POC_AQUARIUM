#include <Arduino.h>
#include <WiFi.h>

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_AP);
  WiFi.softAP("Aquarium-ESIEA", "esiea2026");
  Serial.print("IP ");
  Serial.println(WiFi.softAPIP());
}

void loop() {
  Serial.printf("clients %d\n", WiFi.softAPgetStationNum());
  delay(2000);
}
