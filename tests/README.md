# Tests par composant

Un fichier `.cpp` par bloc matériel, à flasher seul à la place de `main.cpp`.

Avec PlatformIO :
```
pio run -e test_leds -t upload
pio run -e test_bme -t upload
pio run -e test_servo -t upload
pio run -e test_heater -t upload
pio run -e test_relais -t upload
pio run -e test_wifi -t upload
```

Résumé :
- `test_leds` : allume chaque LED 1 s à tour de rôle (GPIO 25, 26, 27, 32, 33)
- `test_bme` : affiche T/P/H des 2 BME680 toutes les secondes
- `test_servo` : balaye 0° -> 90° -> 180° -> 0°
- `test_heater` : rampe PWM sur la LED chauffage (GPIO 25)
- `test_relais` : alterne LED pompe (26) et LED bulleur (27)
- `test_wifi` : monte l'AP `Aquarium-ESIEA`, vérifier avec un téléphone
