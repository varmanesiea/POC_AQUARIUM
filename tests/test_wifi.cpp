// test WiFi AP : SSID Aquarium-ESIEA
#include <Arduino.h>
#include <WiFi.h>

const char* SSID = "Aquarium-ESIEA";
const char* PASS = "esiea2026";

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("=== TEST WIFI AP ===");
  WiFi.mode(WIFI_AP);
  WiFi.softAP(SSID, PASS);
  Serial.printf("SSID: %s\n", SSID);
  Serial.printf("PASS: %s\n", PASS);
  Serial.print("IP: ");
  Serial.println(WiFi.softAPIP());
}

void loop() {
  int n = WiFi.softAPgetStationNum();
  Serial.printf("Clients connectes: %d\n", n);
  delay(2000);
}
