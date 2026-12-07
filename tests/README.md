# Tests unitaires composants

Chaque fichier teste 1 composant en isolation. Pour lancer un test :

```bash
# PlatformIO : un environnement par test
pio run -e test_leds --target upload
pio run -e test_bme --target upload
pio run -e test_servo --target upload
pio run -e test_heater --target upload
pio run -e test_relais --target upload
pio run -e test_wifi --target upload
```

Ou en Arduino IDE : créer un dossier `test_leds/` et renommer `test_leds.cpp` → `test_leds.ino`, idem pour chaque test.

## Liste des tests

| Fichier | Composant | Résultat attendu |
|---|---|---|
| `test_leds.cpp` | 5 LEDs (GPIO 25, 26, 27, 32, 33) | chaque LED s'allume 1s à tour de rôle |
| `test_bme.cpp` | 2x BME680 (0x76, 0x77) | T/P/H/Gaz affichés série toutes les 1s |
| `test_servo.cpp` | Servo GPIO 18 | balayage 0° → 90° → 180° → 0° |
| `test_heater.cpp` | LED Chauffage PWM GPIO 25 | rampe 0% → 100% → 0% sur 10s |
| `test_relais.cpp` | LED Pompe GPIO 26 + LED Bulleur GPIO 27 | ON/OFF alternés 2s |
| `test_wifi.cpp` | AP WiFi | SSID `Aquarium-ESIEA` visible |
