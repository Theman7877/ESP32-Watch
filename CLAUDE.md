# ESP32 Pet Watch (Waveshare ESP32-S3-Touch-AMOLED-2.06)

PlatformIO + Arduino + LVGL 9.3. Build/flash: `pio run -t upload --upload-port /dev/ttyACM0`.
Host simulator for UI work (no hardware): `sim/build.sh <lvgl-9.3.0 root>`, then `sim picker|unwrap|main`.

## Hardware gotchas (learned the hard way)
- Registry `GFX Library for Arduino` `Arduino_CO5300` ctor has an extra `bool ips` arg after rotation that
  Waveshare's fork lacks. Wrong arg order = display only updates a thin strip at the top (rest pink).
- FT3168 touch needs a pulse on TP_RESET (GPIO9) before `begin()`, and sleeps in monitor mode, so only read
  it after its INT fires (or while a finger is down).
- Everything I2C is on GPIO14/15: touch 0x38, AXP2101 0x34, PCF85063 0x51, QMI8658 0x6B.
- The simulator renders UI only; it does not exercise the real display/touch drivers. Verify on hardware.
- Set clock over USB serial: `T 2026-12-11 14:05:09`.

## Pet rules live in `src/pet.cpp` (+ `PetSettings`: sleep hours, grow days); UI: `ui_main.cpp` (tileview glue, dimming, buttons, back), `ui_watch.cpp`, `ui_pet.cpp`, `ui_tools.cpp` (shared decls in `ui_internal.h`),
`ui_calendar.cpp`, `ui_settings.cpp`; art/animations in `src/art.cpp`.
Saved pet: only append fields to `PetState` (use `spare`); older, shorter saves load with new fields zeroed. Change `magic` in pet.cpp only
for a non-append change (old saves are then ignored, not misread). Events/settings blobs carry their own `version`.
Simulator scenarios (`sim/main_sim.cpp`): present, hatch, pet, end, away, night, cal, settings. They fast-forward the pet's
clock with `ff()`; tap coordinates: Feed x=55, Play 154, Sleep 253, Clean 352 (y=466).
