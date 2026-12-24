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
bool     hw_clock_lost();   // the clock chip lost power (battery went flat): time is only a guess until the user sets it
int      hw_battery_pct();          // 0..100, -1 if unknown
bool     hw_charging();
void     hw_brightness(uint8_t v);  // 0..255
uint32_t hw_steps();                // steps today
#define HW_BTN_PWR  1
#define HW_BTN_BOOT 2
// Power: ACTIVE = full speed; IDLE = slower clock (nothing happening); OFF = screen off, slower clock and light sleep between
// polls (skipped while USB power is connected or a sound is playing). The step counter keeps sampling in every mode.
enum { HW_POWER_ACTIVE, HW_POWER_IDLE, HW_POWER_OFF };
void     hw_power(int mode);
void     hw_wait(uint32_t ms);      // the main loop's pause: delay(), or a light-sleep nap in HW_POWER_OFF
uint8_t  hw_buttons();              // side-button presses since the last call (bit mask); PWR long press still powers off

bool     hw_store_read(const char* key, void* buf, size_t len);
void     hw_store_write(const char* key, const void* buf, size_t len);
// Reads up to `len` bytes of whatever is stored (an older, shorter save is fine); returns how many bytes the stored blob had, 0 if none.
// The caller zeroes `buf` first, so fields added since that save come back as 0.
size_t   hw_store_read_prefix(const char* key, void* buf, size_t len);

// Audio: play a short melody (freq Hz, 0 = rest; duration ms) through the speaker. Non-blocking; a new call replaces
// whatever is playing. volume 0..100. Mute/quiet rules live in sound.cpp, not here.
#define HW_TONES_MAX 16
void     hw_tones(const uint16_t* freq, const uint16_t* ms, int n, int volume);
// Jumping jacks: sensitivity 0 low / 1 medium / 2 high. A "bump" is one landing; two bumps = one jack. Steps are paused meanwhile.
void     hw_jacks_begin(uint8_t sensitivity);
void     hw_jacks_end();
uint16_t hw_jacks();
uint16_t hw_jack_bumps();
float    hw_motion();             // recent peak of movement strength (about 0..2), for a live meter
float    hw_tilt();               // wrist roll: -1 (left) .. +1 (right), smoothed; 0 when flat
