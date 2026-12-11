// Hardware abstraction for the Waveshare ESP32-S3-Touch-AMOLED-2.06.
// The simulator (sim/) provides a second implementation of this header.
#pragma once
#include <stdint.h>
#include <stddef.h>

struct WTime { int y, mo, d, h, mi, s, wday; };   // wday: 0 = Sunday

void     hw_init();                 // display, touch, LVGL, RTC, IMU, PMU
void     hw_loop();                 // poll IMU / PMU / serial; call often
WTime    hw_now();
uint32_t hw_epoch();                // seconds, RTC-based (UTC math only)
void     hw_set_time(int y, int mo, int d, int h, int mi, int s);
int      hw_battery_pct();          // 0..100, -1 if unknown
bool     hw_charging();
void     hw_brightness(uint8_t v);  // 0..255
uint32_t hw_steps();                // steps today

bool     hw_store_read(const char* key, void* buf, size_t len);
void     hw_store_write(const char* key, const void* buf, size_t len);
