# POC Aquarium Connecté — ESIEA

PoC aquarium connecté : régulation température (PID), oxygénation simulée (bulleur), suivi web temps réel. Les actionneurs sont représentés par des LEDs (PoC breadboard).

## Équipe
- Isham HANEEFA
- Maxime OSORIO
- Virgin RAVEENDRAN
- Sadek MADANI-FRIEDLANDER

## Matériel
- ESP32 DevKit v1
- 2x BME680 (I2C, 0x76 pour eau SDO=GND, 0x77 pour air SDO=3V3)
- 1x servo moteur SG90 (optionnel, pour nourrisseur)
- 5x LEDs + résistances 330 Ω
- Alim USB 5V

## Brochage BME680
| Broche | BME680 n°1 (eau) | BME680 n°2 (air) |
|---|---|---|
| VCC | 3V3 | 3V3 |
| GND | GND | GND |
| SDA | GPIO 21 | GPIO 21 |
| SCL | GPIO 22 | GPIO 22 |
| SDO | GND (→ 0x76) | 3V3 (→ 0x77) |
| CS  | 3V3 | 3V3 |

## Brochage LEDs
| LED | Fonction | GPIO | Résistance |
|---|---|---|---|
| LED 1 | Chauffage (PWM) | GPIO 25 | 330 Ω |
| LED 2 | Pompe centrifuge | GPIO 26 | 330 Ω |
| LED 3 | Bulleur d'oxygène | GPIO 27 | 330 Ω |
| LED 4 | Température correcte | GPIO 32 | 330 Ω |
| LED 5 | Alerte | GPIO 33 | 330 Ω |

## Servo (facultatif)
| Broche | GPIO |
|---|---|
| Signal servo | GPIO 18 |

Pour désactiver le servo, mettre `servoActif = false` dans `src/main.cpp`.

## Les 4 fonctions
1. Capteur température (BME680 eau) → PID → LED Chauffage PWM + LED Pompe
2. Modèle Benson-Krause (simulé) → calcul O2 dissous → LED Bulleur (hystérésis)
3. Envoi temps réel sur interface web (WebSocket)
4. Boucle PID pour la température + LED Température correcte (verte si T ∈ [21°C, 29°C])

## Build & flash (PlatformIO)
```bash
pio run --target uploadfs
pio run --target upload
pio device monitor
```

## Build & flash (Arduino IDE)
1. `Fichier → Préférences → URLs supplémentaires` : `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
2. `Gestionnaire de cartes` → installer `esp32`
3. Libs à installer : `Adafruit BME680 Library`, `Adafruit Unified Sensor`, `ESP32Servo`, `ArduinoJson`, `ESPAsyncWebServer` (par mathieucarbou), `AsyncTCP` (par mathieucarbou)
4. Copier `src/main.cpp` dans un dossier `main/main.ino`, ouvrir, sélectionner carte `ESP32 Dev Module`, port série, puis téléverser
5. LittleFS : installer le plugin `arduino-esp32fs-plugin` pour uploader `data/` (sinon utiliser PlatformIO pour `uploadfs`)

## Interface web
- WiFi AP : `Aquarium-ESIEA` / `esiea2026`
- URL : http://192.168.4.1

## Démo jury
- Bouton "Sim chute O2" → LED Bulleur s'allume
- Bouton "Sim froid" → LED Chauffage PWM + LED Pompe s'allument
- Bouton "Nourrir" → servo tourne à 90°

## Consommation (estimation LEDs seules)
| Mode | Puissance |
|---|---|
| Veille ESP32 + 2 BME680 + WiFi | ~0.8 W |
| + 1 LED | +0.07 W |
| Pic max (5 LEDs + servo) | ~1.3 W |
