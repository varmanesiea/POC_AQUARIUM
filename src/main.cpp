#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_BME680.h>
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
// LEDs = actionneurs (pas de resistance chauffe/pompe/bulleur reels sur ce PoC)
#define LED_HEAT     25   // LED1 Chauffage (PWM)
#define LED_PUMP     26   // LED2 Pompe
#define LED_BUB      27   // LED3 Bulleur
#define LED_TEMPOK   32   // LED4 Temperature correcte
#define LED_ALARM    33   // LED5 Alerte
// Servo (si monte - sinon ignore)
#define PIN_SERVO    18

// ====== PWM channel LED chauffe ======
#define CH_HEAT      0

// ====== CAPTEURS BME680 ======
Adafruit_BME680 bmeEau;   // SDO=GND -> 0x76
Adafruit_BME680 bmeAir;   // SDO=3V3 -> 0x77
bool okEau = false;
bool okAir = false;

// ====== SERVO (optionnel) ======
Servo servo;
bool servoActif = true;   // false = pas de servo monte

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
float gazAir = 0;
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

// perturbations demo jury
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

// -------- saturation O2 Benson-Krause --------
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
  if (okAir && bmeAir.performReading()) {
    tempAir = bmeAir.temperature;
    pressionAir = bmeAir.pressure / 100.0;
    humAir = bmeAir.humidity;
    gazAir = bmeAir.gas_resistance / 1000.0; // kOhm
  }
  // BME eau
  if (okEau && bmeEau.performReading()) {
    tempEau = bmeEau.temperature;
  } else if (!okEau) {
    // simu si capteur HS
    float gain = heaterOn ? (pidOut/100.0) * 0.18 * dt : 0;
    float perte = 0.015 * (tempEau - tempAir) * dt;
    tempEau += gain - perte;
  }
  tempEau += pertTemp;

  if (pertTemp != 0) pertTemp *= 0.985;
  if (fabs(pertTemp) < 0.01) pertTemp = 0;

  // O2 (simule - pas de sonde physique)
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

  // chauffe PWM sur LED1 (GPIO 25)
  int duty = (int)((pidOut / 100.0) * 255);
  ledcWrite(CH_HEAT, heaterOn ? duty : 0);

  // pompe suit chauffe + 8s inertie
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

  // bulleur hysteresis
  if (modeAuto) {
    float o2Reel = o2 + pertO2;
    if (o2Reel < seuilO2Bas) bubblerOn = true;
    else if (o2Reel >= seuilO2Haut) bubblerOn = false;
  } else {
    bubblerOn = manBub;
  }
  digitalWrite(LED_BUB, bubblerOn ? HIGH : LOW);

  // servo
  if (servoActif) servo.write(servoAngle);

  // alarmes + temp ok
  alarmOn = false;
  alarmMsg = "OK";
  tempOk = (tempEau >= tempMin && tempEau <= tempMax);
  if (tempEau < tempMin) { alarmOn = true; alarmMsg = "Temp basse"; }
  else if (tempEau > tempMax) { alarmOn = true; alarmMsg = "Temp haute"; }
  else if ((o2 + pertO2) < o2Critique) { alarmOn = true; alarmMsg = "O2 critique"; }
}

// -------- leds --------
void majLeds() {
  // LED4 temperature correcte (fixe)
  digitalWrite(LED_TEMPOK, tempOk ? HIGH : LOW);
  // LED5 alerte clignotante
  if (millis() - lastBlink > 400) {
    lastBlink = millis();
    blinkState = !blinkState;
  }
  digitalWrite(LED_ALARM, (alarmOn && blinkState) ? HIGH : LOW);
}

// -------- bilan energie (estimation - LEDs seules sur le PoC) --------
void calcEnergie(float dt) {
  float p = 0.8; // base ESP32 + BME + wifi
  // LEDs 20mA chacune sous 3.3V ~ 0.066W
  int nLed = 0;
  if (heaterOn) nLed++;
  if (pumpOn)   nLed++;
  if (bubblerOn) nLed++;
  if (tempOk)   nLed++;
  if (alarmOn)  nLed++;
  p += nLed * 0.066;
  if (servoActif && servoAngle > 0) p += 0.15;
  puissanceW = p;
  energieWh += p * (dt / 3600.0);
}

// -------- json telemetrie --------
String jsonTele() {
  JsonDocument doc;
  doc["tEau"] = tempEau;
  doc["tAir"] = tempAir;
  doc["pAir"] = pressionAir;
  doc["hAir"] = humAir;
  doc["gaz"]  = gazAir;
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

// -------- ws handler --------
void onWsEvent(AsyncWebSocket* srv, AsyncWebSocketClient* cli,
               AwsEventType type, void* arg, uint8_t* data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    cli->text(jsonTele());
  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo* info = (AwsFrameInfo*)arg;
    if (info->final && info->opcode == WS_TEXT) {
      if (len > 512) return; // garde-fou payload
      JsonDocument doc;
      if (deserializeJson(doc, data, len)) return;
      const char* cmd = doc["cmd"] | "";
      if (!strcmp(cmd, "set")) {
        if (doc["consigne"].is<float>())  consigneTemp = constrain((float)doc["consigne"], 15.0f, 32.0f);
        if (doc["o2Bas"].is<float>())     seuilO2Bas   = constrain((float)doc["o2Bas"], 3.0f, 10.0f);
        if (doc["o2Haut"].is<float>())    seuilO2Haut  = constrain((float)doc["o2Haut"], 4.0f, 11.0f);
        if (doc["kp"].is<float>())        Kp = constrain((float)doc["kp"], 0.0f, 100.0f);
        if (doc["ki"].is<float>())        Ki = constrain((float)doc["ki"], 0.0f, 10.0f);
        if (doc["kd"].is<float>())        Kd = constrain((float)doc["kd"], 0.0f, 50.0f);
        if (doc["servo"].is<int>())       servoAngle = constrain((int)doc["servo"], 0, 180);
        if (doc["autoMode"].is<bool>())   modeAuto = doc["autoMode"];
        if (doc["manHeat"].is<bool>())    manHeat  = doc["manHeat"];
        if (doc["manPump"].is<bool>())    manPump  = doc["manPump"];
        if (doc["manBub"].is<bool>())     manBub   = doc["manBub"];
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

  // pins LEDs digitales
  pinMode(LED_PUMP, OUTPUT);
  pinMode(LED_BUB, OUTPUT);
  pinMode(LED_TEMPOK, OUTPUT);
  pinMode(LED_ALARM, OUTPUT);

  // PWM LED chauffage
  ledcSetup(CH_HEAT, 1000, 8);
  ledcAttachPin(LED_HEAT, CH_HEAT);

  // servo (facultatif)
  if (servoActif) {
    ESP32PWM::allocateTimer(2);
    servo.setPeriodHertz(50);
    servo.attach(PIN_SERVO, 500, 2400);
    servo.write(0);
  }

  // I2C + BME680
  Wire.begin(SDA_PIN, SCL_PIN);
  okEau = bmeEau.begin(0x76, &Wire);
  okAir = bmeAir.begin(0x77, &Wire);
  Serial.printf("BME eau (0x76): %s\n", okEau ? "OK" : "FAIL");
  Serial.printf("BME air (0x77): %s\n", okAir ? "OK" : "FAIL");
  auto cfg = [](Adafruit_BME680& b) {
    b.setTemperatureOversampling(BME680_OS_8X);
    b.setHumidityOversampling(BME680_OS_2X);
    b.setPressureOversampling(BME680_OS_4X);
    b.setIIRFilterSize(BME680_FILTER_SIZE_3);
    b.setGasHeater(320, 150);
  };
  if (okEau) cfg(bmeEau);
  if (okAir) cfg(bmeAir);

  // LittleFS
  if (!LittleFS.begin(true)) Serial.println("LittleFS FAIL");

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
    Serial.printf("DATA,%lu,%.2f,%.2f,%.2f,%.1f,%d,%d,%d,%.2f,%.4f\n",
                  now, tempEau, tempAir, o2, pidOut,
                  heaterOn?1:0, pumpOn?1:0, bubblerOn?1:0,
                  puissanceW, energieWh);
  }
}
