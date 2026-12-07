# Tests unitaires composants

Chaque fichier teste 1 composant en isolation. Pour lancer un test :

```bash
# copier le test choisi dans src/ (remplace main.cpp)
cp tests/test_leds.cpp src/main.cpp
pio run --target upload
pio device monitor
```

Ou utiliser les environnements PlatformIO :
```bash
pio run -e test_leds --target upload
pio run -e test_bme --target upload
pio run -e test_servo --target upload
pio run -e test_heater --target upload
pio run -e test_relais --target upload
pio run -e test_wifi --target upload
```

## Liste des tests

| Fichier | Composant | Résultat attendu |
|---|---|---|
| `test_leds.cpp` | 5 LEDs (GPIO 13,19,14,32,33) | chaque LED s'allume 1s à tour de rôle |
| `test_bme.cpp` | 2x BME280 (0x76, 0x77) | T/P/H affichés série toutes les 1s |
| `test_servo.cpp` | Servo GPIO 18 | balayage 0° → 90° → 180° → 0° |
| `test_heater.cpp` | Résistance chauffe PWM GPIO 25 | rampe 0%→100%→0% sur 10s |
| `test_relais.cpp` | Pompe GPIO 26 + Bulleur GPIO 27 | ON/OFF alternés 2s |
| `test_wifi.cpp` | AP WiFi | SSID `Aquarium-ESIEA` visible |
