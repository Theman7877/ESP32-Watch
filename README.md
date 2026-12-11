# ESP32 Pet Watch

A Tamagotchi-style smartwatch for the Waveshare ESP32-S3-Touch-AMOLED-2.06.
Pick an alien, elf, dog, cat or bunny, unwrap it from a present, then raise it
while it lives on your wrist next to a normal watch (analog + digital face,
stopwatch, timer, steps, battery, brightness, set-time).

Pets are currently drawn from LVGL shapes (`src/art.cpp`); real sprite art can be swapped in later.

## Build and flash
```
pip install platformio
pio run -t upload --upload-port /dev/ttyACM0
```
Set the clock over USB serial (115200): `T 2026-12-11 14:05:09`

## Desktop simulator (renders screenshots, no hardware needed)
```
sim/build.sh <path-to-lvgl-9.3.0> /tmp/petsim
/tmp/petsim/sim picker /tmp/shot      # or: unwrap, main
```

## Layout
- `src/hw.*` board drivers (display, touch, RTC, IMU, PMU), `src/pet.*` pet state, `src/art.*` artwork, `src/ui_*.cpp` screens
- `sim/` host simulator, `lib/Arduino_DriveBus` Waveshare touch driver
