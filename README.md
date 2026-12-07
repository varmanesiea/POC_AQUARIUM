# PoC Aquarium connecté - ESIEA

Projet groupe : régulation température d'un aquarium avec un ESP32, interface web.

Membres : Isham HANEEFA, Maxime OSORIO, Virgin RAVEENDRAN, Sadek MADANI-FRIEDLANDER.

## Matériel
- ESP32 DevKit v1
- 2 x BME680 (I2C)
- 5 LEDs + résistances 330 Ω (représentent les actionneurs sur la breadboard)
- 1 servo SG90 (nourrisseur)

## Brochage BME680
Les 2 capteurs partagent le bus I2C sur SDA=21, SCL=22. L'adresse se choisit avec la broche SDO :
- BME680 n°1 (eau) : SDO = GND -> 0x76
- BME680 n°2 (air) : SDO = 3V3 -> 0x77

CS des deux est à 3V3 (force le mode I2C).

## Brochage LEDs
| LED | Fonction | GPIO |
|---|---|---|
| 1 | Chauffage (PWM) | 25 |
| 2 | Pompe | 26 |
| 3 | Bulleur | 27 |
| 4 | Température correcte | 32 |
| 5 | Alerte | 33 |

Servo sur GPIO 18.

## Build
PlatformIO :
```
pio run -t uploadfs
pio run -t upload
pio device monitor
```

Arduino IDE : copier `src/main.cpp` dans un dossier `main/main.ino`, installer les libs (BME680, Unified Sensor, ESP32Servo, ArduinoJson, ESPAsyncWebServer de mathieucarbou, AsyncTCP de mathieucarbou), carte "ESP32 Dev Module". Pour les fichiers web il faut le plugin LittleFS, sinon passer par PlatformIO.

## Interface
Le PC/tel se connecte au WiFi `Aquarium-ESIEA` (mdp `esiea2026`) et ouvre http://192.168.4.1

## Demo
Boutons dans l'UI :
- Nourrir : le servo tourne à 90°
- Sim chute O2 : force l'O2 à descendre, le bulleur s'allume
- Sim froid : baisse la température, le PID remet la chauffe

## Tests
Un fichier par composant dans `tests/`. Voir `tests/README.md`.
