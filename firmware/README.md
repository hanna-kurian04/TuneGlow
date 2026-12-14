# Tune Glow firmware (ESP32-S3)

Listens to the analog mic and glows the LEDs to the music. No laptop needed.

| Part | GPIO | Notes |
|---|---|---|
| Analog mic OUT | 18 (ADC2_CH7) | 3V3 supply, 100 nF across VCC-GND at the mic. Wi-Fi must stay off (ADC2). |
| Eyes ring, 12x WS2812 | 36 | effect color for the whole ring |
| External strip, 10x WS2812 | 4 | 10-band spectrum, bass (red) -> treble (violet) |
| Status LED, 1x WS2812 | 46 | same color as the ring; strapping pin, DIN must not pull it at boot |

Wiring: 330 ohm in series on each data line, LEDs on 5 V with common GND. With 5 V LEDs use a 74AHCT125 level shifter on the data lines.

## Build / flash
```
. ~/esp/esp-idf-v5.2.5/export.sh
cd firmware
idf.py menuconfig        # "Tune Glow": effect (bands/beat/mood), max brightness, mic gain
idf.py -p /dev/ttyACM0 flash monitor
```

## Tuning
- LEDs stay dark -> raise "Software mic gain".
- LEDs stuck bright on silence/noise -> lower the gain, or raise `NOISE_GATE` in `components/glow_core/glow_internal.h`.

## Host tests (no board needed)
`make -C firmware/host_test`
