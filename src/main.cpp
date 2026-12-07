#include <Arduino.h>
#include <initializer_list>
#include <Wire.h>
#include <Adafruit_BME680.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>

const char* SSID = "Aquarium-ESIEA";
const char* PASS = "esiea2026";

#define SDA_PIN 21
#define SCL_PIN 22
#define PIN_HEATER   25
#define PIN_PUMP     26
#define PIN_BUBBLER  27
#define PIN_SERVO    18
constexpr int LED_TEMP_OK = 32;
constexpr int LED_ALARM = 33;
SemaphoreHandle_t verrou;
float temperature1 = NAN;
float humidite1 = NAN, pression1 = NAN, gaz1 = NAN, gaz2 = NAN;
bool present1, present2;
uint32_t derniereLecture;
int angleManuel = 30;
bool ouvertureDemandee = false;

Adafruit_BME680 bmeAmbiant;
Adafruit_BME680 bmeAir;
bool okAmbiant = false;
bool okAir = false;

Servo servo;

float consigneTemp = 25.0;
float seuilO2Bas = 6.5;
float seuilO2Haut = 7.8;
float tempMin = 21.0;
float tempMax = 29.0;
float o2Critique = 5.0;

float Kp = 18.0;
float Ki = 0.45;
float Kd = 4.5;
float integral = 0;
float lastErr = 0;
float pidOut = 0;

float tempEau = 25.0;
float tempAir = 21.0;
float pressionAir = 1013.0;
float humAir = 50.0;
float o2 = 7.0;
float o2Sat = 8.2;
bool heaterOn = false;
bool pumpOn = false;
bool bubblerOn = false;
bool alarmOn = false;
int servoAngle = 0;
bool modeAuto = true;
bool manHeat = false, manPump = false, manBub = false;
String alarmMsg = "OK";

float puissanceW = 0;
float energieWh = 0;
unsigned long pumpOffTime = 0;

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

unsigned long lastLoop = 0;
unsigned long lastWs = 0;
unsigned long lastBlink = 0;
bool blinkState = false;

float calcO2Sat(float t, float p) {
  if (t < 0) t = 0;
  if (t > 40) t = 40;
  float sat = 14.652 - 0.41022*t + 0.007991*t*t - 0.000077774*t*t*t;
  return sat * (p / 1013.25);
}

float calcPID(float setpoint, float mesure, float dt) {
  float err = setpoint - mesure;
  integral += err * dt;
  if (integral > 100) integral = 100;
  if (integral < 0) integral = 0;
  float deriv = (err - lastErr) / dt;
  lastErr = err;
  float out = Kp*err + Ki*integral + Kd*deriv;
  if (out > 100) out = 100;
  if (out < 0) out = 0;
  return out;
}

void lireAmbiance() {
  okAmbiant = present1 && bmeAmbiant.performReading();
  okAir = present2 && bmeAir.performReading();
  if (okAmbiant) {
    temperature1 = bmeAmbiant.temperature;
    humidite1 = bmeAmbiant.humidity;
    pression1 = bmeAmbiant.pressure / 100.0f;
    gaz1 = bmeAmbiant.gas_resistance;
  }
  if (okAir) {
    tempAir = bmeAir.temperature;
    pressionAir = bmeAir.pressure / 100.0f;
    humAir = bmeAir.humidity;
    gaz2 = bmeAir.gas_resistance;
  }
}

void simulerAquarium(float dt) {
  float ambiance = okAir ? tempAir : (okAmbiant ? temperature1 : 21.0f);
  tempEau += (0.18f * pidOut / 100.0f - 0.015f * (tempEau - ambiance)) * dt;
  o2Sat = calcO2Sat(tempEau, okAir ? pressionAir : 1013.25f);
  float conso = 0.025 * dt;
  float apport;
  if (bubblerOn) apport = 0.16 * (o2Sat - o2) * dt;
  else apport = 0.012 * (o2Sat - o2) * dt;
  o2 += apport - conso;
  if (o2 < 1.5) o2 = 1.5;
  if (o2 > o2Sat + 0.5) o2 = o2Sat + 0.5;
}

void regule(float dt) {
  if (modeAuto) {
    pidOut = calcPID(consigneTemp, tempEau, dt);
    heaterOn = (pidOut > 0.5);
  } else {
    heaterOn = manHeat;
    pidOut = manHeat ? 100.0 : 0.0;
  }

  digitalWrite(PIN_HEATER, heaterOn);
  if (modeAuto) {
    if (heaterOn) {
      pumpOn = true;
      pumpOffTime = millis();
    } else {
      pumpOn = pumpOn && (millis() - pumpOffTime) < 8000;
    }
  } else {
    pumpOn = manPump;
  }
  digitalWrite(PIN_PUMP, pumpOn ? HIGH : LOW);

  if (modeAuto) {
    if (o2 < seuilO2Bas) bubblerOn = true;
    else if (o2 >= seuilO2Haut) bubblerOn = false;
  } else {
    bubblerOn = manBub;
  }
  digitalWrite(PIN_BUBBLER, bubblerOn ? HIGH : LOW);

  servoAngle = ouvertureDemandee ? 90 : (modeAuto ? (pumpOn ? 90 : 30) : angleManuel);
  servo.write(servoAngle);

  alarmOn = !okAmbiant || !okAir;
  alarmMsg = alarmOn ? "BME indisponible" : "OK";
  if (tempEau < tempMin) { alarmOn = true; alarmMsg = "Temp basse"; }
  else if (tempEau > tempMax) { alarmOn = true; alarmMsg = "Temp haute"; }
  else if (o2 < o2Critique) { alarmOn = true; alarmMsg = "O2 critique"; }
}

void majLeds() {
  digitalWrite(LED_TEMP_OK, tempEau >= tempMin && tempEau <= tempMax);
  if (millis() - lastBlink > 400) {
    lastBlink = millis();
    blinkState = !blinkState;
  }
  digitalWrite(LED_ALARM, (alarmOn && blinkState) ? HIGH : LOW);
}

void calcEnergie(float dt) {
  unsigned leds = int(heaterOn) + int(pumpOn) + int(bubblerOn)
                + int(tempEau >= tempMin && tempEau <= tempMax) + int(alarmOn && blinkState);
  float p = 0.8f + leds * 0.012f + 0.15f;
  puissanceW = p;
  energieWh += p * (dt / 3600.0);
}

String jsonTele() {
  JsonDocument doc;
  doc["tEau"] = tempEau;
  doc["tAir"] = okAir ? tempAir : NAN;
  doc["tAir1"] = okAmbiant ? temperature1 : NAN;
  doc["hum1"] = okAmbiant ? humidite1 : NAN;
  doc["hum2"] = okAir ? humAir : NAN;
  doc["pression1"] = okAmbiant ? pression1 : NAN;
  doc["pression2"] = okAir ? pressionAir : NAN;
  doc["gaz1"] = okAmbiant ? gaz1 : NAN;
  doc["gaz2"] = okAir ? gaz2 : NAN;
  doc["eauSimulee"] = true;
  doc["o2Simule"] = true;
  doc["energieEstimee"] = true;
  doc["o2"] = o2;
  doc["o2Sat"] = o2Sat;
  doc["pid"] = pidOut;
  doc["heater"] = heaterOn;
  doc["pump"] = pumpOn;
  doc["bubbler"] = bubblerOn;
  doc["servo"] = servoAngle;
  doc["alarm"] = alarmOn;
  doc["alarmMsg"] = alarmMsg;
  doc["bme1"] = okAmbiant;
  doc["bme2"] = okAir;
  doc["power"] = puissanceW;
  doc["energy"] = energieWh;
  doc["consigne"] = consigneTemp;
  doc["o2Bas"] = seuilO2Bas;
  doc["o2Haut"] = seuilO2Haut;
  doc["kp"] = Kp;
  doc["ki"] = Ki;
  doc["kd"] = Kd;
  doc["autoMode"] = modeAuto;
  String s;
  serializeJson(doc, s);
  return s;
}

void onWsEvent(AsyncWebSocket* srv, AsyncWebSocketClient* cli,
               AwsEventType type, void* arg, uint8_t* data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    xSemaphoreTake(verrou, portMAX_DELAY);
    String message = jsonTele();
    xSemaphoreGive(verrou);
    cli->text(message);
  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo* info = (AwsFrameInfo*)arg;
    if (info->final && info->index == 0 && info->len == len && len <= 1024 && info->opcode == WS_TEXT) {
      JsonDocument doc;
      if (deserializeJson(doc, data, len)) return;
      xSemaphoreTake(verrou, portMAX_DELAY);
      const char* cmd = doc["cmd"] | "";
      if (!strcmp(cmd, "set")) {
        ouvertureDemandee = false;
        float bas = doc["o2Bas"] | seuilO2Bas;
        float haut = doc["o2Haut"] | seuilO2Haut;
        if (bas >= 0 && haut <= 20 && bas < haut) {
          seuilO2Bas = bas;
          seuilO2Haut = haut;
        }
        if (doc["consigne"].is<float>())  consigneTemp = constrain(doc["consigne"].as<float>(), 21.0f, 29.0f);
        if (doc["kp"].is<float>())        Kp = constrain(doc["kp"].as<float>(), 0.0f, 200.0f);
        if (doc["ki"].is<float>())        Ki = constrain(doc["ki"].as<float>(), 0.0f, 20.0f);
        if (doc["kd"].is<float>())        Kd = constrain(doc["kd"].as<float>(), 0.0f, 100.0f);
        if (doc["servo"].is<int>())       angleManuel = constrain(doc["servo"].as<int>(), 0, 180);
        if (doc["autoMode"].is<bool>())   modeAuto = doc["autoMode"];
        if (doc["manHeat"].is<bool>())    manHeat = doc["manHeat"];
        if (doc["manPump"].is<bool>())    manPump = doc["manPump"];
        if (doc["manBub"].is<bool>())     manBub = doc["manBub"];
      } else if (!strcmp(cmd, "feed")) {
        ouvertureDemandee = true;
      } else if (!strcmp(cmd, "simO2")) {
        o2 = max(0.0f, o2 - 2.2f);
      } else if (!strcmp(cmd, "simTemp")) {
        tempEau = max(0.0f, tempEau - 3.0f);
      } else if (!strcmp(cmd, "reset")) {
        tempEau = consigneTemp;
        o2 = 7;
        lastErr = 0;
        ouvertureDemandee = false;
        integral = 0;
      } else if (!strcmp(cmd, "resetE")) {
        energieWh = 0;
      }
      xSemaphoreGive(verrou);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== AQUARIUM ESIEA ===");

  verrou = xSemaphoreCreateMutex();
  if (!verrou) ESP.restart();
  for (int pin : {PIN_HEATER, PIN_PUMP, PIN_BUBBLER, LED_TEMP_OK, LED_ALARM}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
  servo.setPeriodHertz(50);
  servo.attach(PIN_SERVO, 1000, 2000);
  servo.write(30);

  Wire.begin(SDA_PIN, SCL_PIN);
  present1 = bmeAmbiant.begin(0x76);
  present2 = bmeAir.begin(0x77);
  lireAmbiance();
  Serial.printf("BME air (0x76): %s\n", okAmbiant ? "OK" : "FAIL");
  Serial.printf("BME air (0x77): %s\n", okAir ? "OK" : "FAIL");

  if (!LittleFS.begin(false)) {
    Serial.println("LittleFS FAIL");
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAP(SSID, PASS);
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());

  ws.onEvent(onWsEvent);
  server.addHandler(&ws);
  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  server.on("/api", HTTP_GET, [](AsyncWebServerRequest* r) {
    xSemaphoreTake(verrou, portMAX_DELAY);
    String message = jsonTele();
    xSemaphoreGive(verrou);
    r->send(200, "application/json", message);
  });
  server.begin();

  lastLoop = millis();
  lastWs = millis();
}

void loop() {
  String message;
  xSemaphoreTake(verrou, portMAX_DELAY);
  unsigned long now = millis();
  if (now - derniereLecture >= 2000) {
    derniereLecture = now;
    lireAmbiance();
  }

  if (now - lastLoop >= 250) {
    float dt = (now - lastLoop) / 1000.0;
    lastLoop = now;
    simulerAquarium(dt);
    regule(dt);
    majLeds();
    calcEnergie(dt);
  }

  if (now - lastWs >= 500) {
    lastWs = now;
    message = jsonTele();

    Serial.printf("DATA,%lu,%.2f,%.2f,%.2f,%.1f,%d,%d,%d,%.2f,%.4f\n",
                  now, tempEau, tempAir, o2, pidOut,
                  heaterOn?1:0, pumpOn?1:0, bubblerOn?1:0,
                  puissanceW, energieWh);
  }
  xSemaphoreGive(verrou);
  if (message.length()) {
    ws.cleanupClients();
    ws.textAll(message);
  }
  delay(1);
}
