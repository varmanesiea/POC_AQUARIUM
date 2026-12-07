#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_BME680.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>

const char* ssid = "Aquarium-ESIEA";
const char* pass = "esiea2026";

// broches
#define SDA_PIN 21
#define SCL_PIN 22
#define LED_HEAT   25
#define LED_PUMP   26
#define LED_BUB    27
#define LED_TEMPOK 32
#define LED_ALARM  33
#define PIN_SERVO  18

Adafruit_BME680 bmeEau;
Adafruit_BME680 bmeAir;
bool okEau = false;
bool okAir = false;

Servo servo;

// consignes
float consigneTemp = 25.0;
float seuilO2Bas = 6.5;
float seuilO2Haut = 7.8;
float tempMin = 21.0;
float tempMax = 29.0;
float o2Critique = 5.0;

// PID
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
bool tempOk = true;
int servoAngle = 0;
bool modeAuto = true;
bool manHeat = false, manPump = false, manBub = false;
String alarmMsg = "OK";

float pertO2 = 0;
float pertTemp = 0;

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

void lireCapteurs(float dt) {
  if (okAir && bmeAir.performReading()) {
    tempAir = bmeAir.temperature;
    pressionAir = bmeAir.pressure / 100.0;
    humAir = bmeAir.humidity;
  }
  if (okEau && bmeEau.performReading()) {
    tempEau = bmeEau.temperature;
  } else if (!okEau) {
    float gain = heaterOn ? (pidOut/100.0) * 0.18 * dt : 0;
    float perte = 0.015 * (tempEau - tempAir) * dt;
    tempEau += gain - perte;
  }
  tempEau += pertTemp;

  if (pertTemp != 0) pertTemp *= 0.985;
  if (fabs(pertTemp) < 0.01) pertTemp = 0;

  o2Sat = calcO2Sat(tempEau, pressionAir);
  float conso = 0.025 * dt;
  float apport = bubblerOn ? 0.16 * (o2Sat - o2) * dt : 0.012 * (o2Sat - o2) * dt;
  o2 += apport - conso;
  if (o2 < 1.5) o2 = 1.5;
  if (o2 > o2Sat + 0.5) o2 = o2Sat + 0.5;

  if (pertO2 != 0) pertO2 *= 0.96;
  if (fabs(pertO2) < 0.01) pertO2 = 0;
}

void regule(float dt) {
  if (modeAuto) {
    pidOut = calcPID(consigneTemp, tempEau, dt);
    heaterOn = (pidOut > 2.0);
  } else {
    heaterOn = manHeat;
    pidOut = manHeat ? 100.0 : 0.0;
  }

  int duty = (int)((pidOut / 100.0) * 255);
  ledcWrite(0, heaterOn ? duty : 0);

  if (modeAuto) {
    if (heaterOn) {
      pumpOn = true;
      pumpOffTime = millis();
    } else {
      pumpOn = (millis() - pumpOffTime) < 8000;
    }
  } else {
    pumpOn = manPump;
  }
  digitalWrite(LED_PUMP, pumpOn ? HIGH : LOW);

  if (modeAuto) {
    float o2r = o2 + pertO2;
    if (o2r < seuilO2Bas) bubblerOn = true;
    else if (o2r >= seuilO2Haut) bubblerOn = false;
  } else {
    bubblerOn = manBub;
  }
  digitalWrite(LED_BUB, bubblerOn ? HIGH : LOW);

  servo.write(servoAngle);

  alarmOn = false;
  alarmMsg = "OK";
  tempOk = (tempEau >= tempMin && tempEau <= tempMax);
  if (tempEau < tempMin) { alarmOn = true; alarmMsg = "Temp basse"; }
  else if (tempEau > tempMax) { alarmOn = true; alarmMsg = "Temp haute"; }
  else if ((o2 + pertO2) < o2Critique) { alarmOn = true; alarmMsg = "O2 critique"; }
}

void majLeds() {
  digitalWrite(LED_TEMPOK, tempOk ? HIGH : LOW);
  if (millis() - lastBlink > 400) {
    lastBlink = millis();
    blinkState = !blinkState;
  }
  digitalWrite(LED_ALARM, (alarmOn && blinkState) ? HIGH : LOW);
}

void calcEnergie(float dt) {
  float p = 0.8;
  int nLed = 0;
  if (heaterOn) nLed++;
  if (pumpOn)   nLed++;
  if (bubblerOn) nLed++;
  if (tempOk)   nLed++;
  if (alarmOn)  nLed++;
  p += nLed * 0.066;
  if (servoAngle > 0) p += 0.15;
  puissanceW = p;
  energieWh += p * (dt / 3600.0);
}

String jsonTele() {
  JsonDocument doc;
  doc["tEau"] = tempEau;
  doc["tAir"] = tempAir;
  doc["o2"] = o2 + pertO2;
  doc["o2Sat"] = o2Sat;
  doc["pid"] = pidOut;
  doc["heater"] = heaterOn;
  doc["pump"] = pumpOn;
  doc["bubbler"] = bubblerOn;
  doc["tempOk"] = tempOk;
  doc["servo"] = servoAngle;
  doc["alarm"] = alarmOn;
  doc["alarmMsg"] = alarmMsg;
  doc["bme1"] = okEau;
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
    cli->text(jsonTele());
  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo* info = (AwsFrameInfo*)arg;
    if (info->final && info->opcode == WS_TEXT) {
      JsonDocument doc;
      if (deserializeJson(doc, data, len)) return;
      const char* cmd = doc["cmd"] | "";
      if (!strcmp(cmd, "set")) {
        if (doc["consigne"].is<float>())  consigneTemp = doc["consigne"];
        if (doc["o2Bas"].is<float>())     seuilO2Bas = doc["o2Bas"];
        if (doc["o2Haut"].is<float>())    seuilO2Haut = doc["o2Haut"];
        if (doc["kp"].is<float>())        Kp = doc["kp"];
        if (doc["ki"].is<float>())        Ki = doc["ki"];
        if (doc["kd"].is<float>())        Kd = doc["kd"];
        if (doc["servo"].is<int>())       servoAngle = doc["servo"];
        if (doc["autoMode"].is<bool>())   modeAuto = doc["autoMode"];
        if (doc["manHeat"].is<bool>())    manHeat = doc["manHeat"];
        if (doc["manPump"].is<bool>())    manPump = doc["manPump"];
        if (doc["manBub"].is<bool>())     manBub = doc["manBub"];
      } else if (!strcmp(cmd, "feed")) {
        servoAngle = 90;
      } else if (!strcmp(cmd, "simO2")) {
        pertO2 -= 2.2;
      } else if (!strcmp(cmd, "simTemp")) {
        pertTemp -= 3.0;
      } else if (!strcmp(cmd, "reset")) {
        pertO2 = 0;
        pertTemp = 0;
        integral = 0;
      } else if (!strcmp(cmd, "resetE")) {
        energieWh = 0;
      }
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("Aquarium start");

  pinMode(LED_PUMP, OUTPUT);
  pinMode(LED_BUB, OUTPUT);
  pinMode(LED_TEMPOK, OUTPUT);
  pinMode(LED_ALARM, OUTPUT);

  ledcSetup(0, 1000, 8);
  ledcAttachPin(LED_HEAT, 0);

  ESP32PWM::allocateTimer(2);
  servo.setPeriodHertz(50);
  servo.attach(PIN_SERVO, 500, 2400);
  servo.write(0);

  Wire.begin(SDA_PIN, SCL_PIN);
  okEau = bmeEau.begin(0x76, &Wire);
  okAir = bmeAir.begin(0x77, &Wire);
  Serial.printf("BME eau: %s\n", okEau ? "OK" : "FAIL");
  Serial.printf("BME air: %s\n", okAir ? "OK" : "FAIL");
  if (okEau) {
    bmeEau.setTemperatureOversampling(BME680_OS_8X);
    bmeEau.setHumidityOversampling(BME680_OS_2X);
    bmeEau.setPressureOversampling(BME680_OS_4X);
    bmeEau.setIIRFilterSize(BME680_FILTER_SIZE_3);
    bmeEau.setGasHeater(320, 150);
  }
  if (okAir) {
    bmeAir.setTemperatureOversampling(BME680_OS_8X);
    bmeAir.setHumidityOversampling(BME680_OS_2X);
    bmeAir.setPressureOversampling(BME680_OS_4X);
    bmeAir.setIIRFilterSize(BME680_FILTER_SIZE_3);
    bmeAir.setGasHeater(320, 150);
  }

  if (!LittleFS.begin(true)) Serial.println("LittleFS FAIL");

  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, pass);
  Serial.print("IP: ");
  Serial.println(WiFi.softAPIP());

  ws.onEvent(onWsEvent);
  server.addHandler(&ws);
  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  server.on("/api", HTTP_GET, [](AsyncWebServerRequest* r) {
    r->send(200, "application/json", jsonTele());
  });
  server.begin();

  lastLoop = millis();
  lastWs = millis();
}

void loop() {
  unsigned long now = millis();

  if (now - lastLoop >= 250) {
    float dt = (now - lastLoop) / 1000.0;
    lastLoop = now;
    lireCapteurs(dt);
    regule(dt);
    majLeds();
    calcEnergie(dt);
  }

  if (now - lastWs >= 500) {
    lastWs = now;
    ws.cleanupClients();
    if (ws.count() > 0) ws.textAll(jsonTele());
    Serial.printf("%.2f,%.2f,%.2f,%.1f,%d,%d,%d\n",
                  tempEau, tempAir, o2, pidOut,
                  heaterOn?1:0, pumpOn?1:0, bubblerOn?1:0);
  }
}
