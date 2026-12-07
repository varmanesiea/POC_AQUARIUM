#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_BME280.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>

// ====== WIFI ======
const char* SSID = "Aquarium-ESIEA";
const char* PASS = "esiea2026";

// ====== PINS ======
#define SDA_PIN 21
#define SCL_PIN 22
#define PIN_HEATER   25   // resistance de chauffe (PWM)
#define PIN_PUMP     26   // pompe centrifuge
#define PIN_BUBBLER  27   // bulleur O2
#define PIN_SERVO    18   // servo moteur
#define LED_SYS      13   // led 1 systeme
#define LED_HEAT     19   // led 2 chauffe
#define LED_PUMP     14   // led 3 pompe
#define LED_BUB      32   // led 4 bulleur
#define LED_ALARM    33   // led 5 alarme

// ====== PWM channels ======
#define CH_HEATER    0
#define CH_LEDHEAT   1

// ====== CAPTEURS ======
Adafruit_BME280 bmeEau;   // 0x76
Adafruit_BME280 bmeAir;   // 0x77
bool okEau = false;
bool okAir = false;

// ====== SERVO ======
Servo servo;

// ====== CONSIGNES ======
float consigneTemp = 25.0;
float seuilO2Bas = 6.5;
float seuilO2Haut = 7.8;
float tempMin = 21.0;
float tempMax = 29.0;
float o2Critique = 5.0;

// ====== PID ======
float Kp = 18.0;
float Ki = 0.45;
float Kd = 4.5;
float integral = 0;
float lastErr = 0;
float pidOut = 0;

// ====== ETATS ======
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

// perturbations pour demo jury
float pertO2 = 0;
float pertTemp = 0;

// ====== ENERGIE ======
float puissanceW = 0;
float energieWh = 0;
unsigned long pumpOffTime = 0;

// ====== WEB ======
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// ====== TIMING ======
unsigned long lastLoop = 0;
unsigned long lastWs = 0;
unsigned long lastBlink = 0;
bool blinkState = false;

// -------- calcul saturation O2 (Benson-Krause simplifie) --------
float calcO2Sat(float t, float p) {
  if (t < 0) t = 0;
  if (t > 40) t = 40;
  float sat = 14.652 - 0.41022*t + 0.007991*t*t - 0.000077774*t*t*t;
  return sat * (p / 1013.25);
}

// -------- PID --------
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

// -------- lecture capteurs --------
void lireCapteurs(float dt) {
  // BME air
  if (okAir) {
    tempAir = bmeAir.readTemperature();
    pressionAir = bmeAir.readPressure() / 100.0;
    humAir = bmeAir.readHumidity();
  }
  // BME eau
  if (okEau) {
    tempEau = bmeEau.readTemperature() + pertTemp;
  } else {
    // simu simple si capteur HS
    float gain = heaterOn ? (pidOut/100.0) * 0.18 * dt : 0;
    float perte = 0.015 * (tempEau - tempAir) * dt;
    tempEau += gain - perte;
    tempEau += pertTemp;
  }

  // decroissance perturbation
  if (pertTemp != 0) pertTemp *= 0.985;
  if (fabs(pertTemp) < 0.01) pertTemp = 0;

  // calcul O2
  o2Sat = calcO2Sat(tempEau, pressionAir);
  float conso = 0.025 * dt;
  float apport;
  if (bubblerOn) apport = 0.16 * (o2Sat - o2) * dt;
  else apport = 0.012 * (o2Sat - o2) * dt;
  o2 += apport - conso;
  if (o2 < 1.5) o2 = 1.5;
  if (o2 > o2Sat + 0.5) o2 = o2Sat + 0.5;

  if (pertO2 != 0) pertO2 *= 0.96;
  if (fabs(pertO2) < 0.01) pertO2 = 0;
}

// -------- regulation --------
void regule(float dt) {
  // temperature PID
  if (modeAuto) {
    pidOut = calcPID(consigneTemp, tempEau, dt);
    heaterOn = (pidOut > 2.0);
  } else {
    heaterOn = manHeat;
    pidOut = manHeat ? 100.0 : 0.0;
  }

  // chauffe PWM
  int duty = (int)((pidOut / 100.0) * 255);
  ledcWrite(CH_HEATER, heaterOn ? duty : 0);
  ledcWrite(CH_LEDHEAT, heaterOn ? duty : 0);

  // pompe = suit la chauffe + 8s d'inertie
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
  digitalWrite(PIN_PUMP, pumpOn ? HIGH : LOW);

  // bulleur hysteresis
  if (modeAuto) {
    float o2Reel = o2 + pertO2;
    if (o2Reel < seuilO2Bas) bubblerOn = true;
    else if (o2Reel >= seuilO2Haut) bubblerOn = false;
  } else {
    bubblerOn = manBub;
  }
  digitalWrite(PIN_BUBBLER, bubblerOn ? HIGH : LOW);

  // servo
  servo.write(servoAngle);

  // alarmes
  alarmOn = false;
  alarmMsg = "OK";
  if (tempEau < tempMin) { alarmOn = true; alarmMsg = "Temp basse"; }
  else if (tempEau > tempMax) { alarmOn = true; alarmMsg = "Temp haute"; }
  else if ((o2 + pertO2) < o2Critique) { alarmOn = true; alarmMsg = "O2 critique"; }
}

// -------- leds --------
void majLeds() {
  // led 1 systeme = fixe (allumee)
  digitalWrite(LED_SYS, HIGH);
  // led 3 pompe
  digitalWrite(LED_PUMP, pumpOn ? HIGH : LOW);
  // led 4 bulleur
  digitalWrite(LED_BUB, bubblerOn ? HIGH : LOW);
  // led 5 alarme clignotante
  if (millis() - lastBlink > 400) {
    lastBlink = millis();
    blinkState = !blinkState;
  }
  digitalWrite(LED_ALARM, (alarmOn && blinkState) ? HIGH : LOW);
}

// -------- bilan energie --------
void calcEnergie(float dt) {
  float p = 0.8; // base ESP32 + BME + wifi
  if (heaterOn) p += 25.0 * (pidOut / 100.0);
  if (pumpOn) p += 4.2;
  if (bubblerOn) p += 3.0;
  if (servoAngle > 0) p += 0.15;
  // leds
  int nLed = 1;
  if (heaterOn) nLed++;
  if (pumpOn) nLed++;
  if (bubblerOn) nLed++;
  if (alarmOn) nLed++;
  p += nLed * 0.06;
  puissanceW = p;
  energieWh += p * (dt / 3600.0);
}

// -------- json telemetrie --------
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

// -------- ws handler --------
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

// -------- setup --------
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== AQUARIUM ESIEA ===");

  // pins leds
  pinMode(LED_SYS, OUTPUT);
  pinMode(LED_PUMP, OUTPUT);
  pinMode(LED_BUB, OUTPUT);
  pinMode(LED_ALARM, OUTPUT);
  pinMode(PIN_PUMP, OUTPUT);
  pinMode(PIN_BUBBLER, OUTPUT);

  // PWM chauffe + led chauffe
  ledcSetup(CH_HEATER, 1000, 8);
  ledcAttachPin(PIN_HEATER, CH_HEATER);
  ledcSetup(CH_LEDHEAT, 1000, 8);
  ledcAttachPin(LED_HEAT, CH_LEDHEAT);

  // servo
  ESP32PWM::allocateTimer(2);
  servo.setPeriodHertz(50);
  servo.attach(PIN_SERVO, 500, 2400);
  servo.write(0);

  // I2C + BME
  Wire.begin(SDA_PIN, SCL_PIN);
  okEau = bmeEau.begin(0x76, &Wire);
  okAir = bmeAir.begin(0x77, &Wire);
  Serial.printf("BME eau (0x76): %s\n", okEau ? "OK" : "FAIL");
  Serial.printf("BME air (0x77): %s\n", okAir ? "OK" : "FAIL");

  // LittleFS
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS FAIL");
  }

  // WiFi AP
  WiFi.mode(WIFI_AP);
  WiFi.softAP(SSID, PASS);
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());

  // WebSocket + serveur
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

// -------- loop --------
void loop() {
  unsigned long now = millis();

  // regulation toutes les 250ms
  if (now - lastLoop >= 250) {
    float dt = (now - lastLoop) / 1000.0;
    lastLoop = now;
    lireCapteurs(dt);
    regule(dt);
    majLeds();
    calcEnergie(dt);
  }

  // websocket toutes les 500ms
  if (now - lastWs >= 500) {
    lastWs = now;
    ws.cleanupClients();
    if (ws.count() > 0) ws.textAll(jsonTele());
    // log serie CSV
    Serial.printf("DATA,%lu,%.2f,%.2f,%.2f,%.1f,%d,%d,%d,%.2f,%.4f\n",
                  now, tempEau, tempAir, o2, pidOut,
                  heaterOn?1:0, pumpOn?1:0, bubblerOn?1:0,
                  puissanceW, energieWh);
  }
}
