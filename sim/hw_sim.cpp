#include <stdlib.h>
// Host-side stand-in for hw.cpp so the UI can be rendered on a PC.
#include "../src/hw.h"
#include <map>
#include <string>
#include <vector>
#include <string.h>

#include <time.h>
static uint32_t E = 1796983710u;   // 2026-12-11 10:08:30 UTC
static WTime fromEpoch(uint32_t e) {
  time_t t = e; struct tm m; gmtime_r(&t, &m);
  return {m.tm_year + 1900, m.tm_mon + 1, m.tm_mday, m.tm_hour, m.tm_min, m.tm_sec, m.tm_wday};
}
static int batt = 82; static bool chg = false; static uint32_t stp = 4321;
static std::map<std::string, std::vector<uint8_t>> kv;

void sim_set_time(int h, int mi, int s) { E = E - E % 86400 + h * 3600 + mi * 60 + s; }
void sim_add_seconds(long s) { E += s; }
void sim_set_battery(int p, bool c) { batt = p; chg = c; }
void sim_set_steps(uint32_t s) { stp = s; }
void sim_clear_store() { kv.clear(); }

void hw_init() {}
void hw_loop() {}
WTime hw_now() { return fromEpoch(E); }
uint32_t hw_epoch() { return E; }
void hw_set_time(int y, int mo, int d, int h, int mi, int s) {
  struct tm m = {}; m.tm_year = y - 1900; m.tm_mon = mo - 1; m.tm_mday = d; m.tm_hour = h; m.tm_min = mi; m.tm_sec = s;
  E = (uint32_t)timegm(&m);
}
int hw_battery_pct() { return batt; }
bool hw_charging() { return chg; }
void hw_power(int) {}
void hw_wait(uint32_t) {}
int sim_bright = -1;
void hw_brightness(uint8_t v) { sim_bright = v; }
uint32_t hw_steps() { return stp; }
uint8_t sim_btn = 0;
uint8_t hw_buttons() { uint8_t b = sim_btn; sim_btn = 0; return b; }
bool hw_store_read(const char* k, void* b, size_t n) {
  auto it = kv.find(k); if (it == kv.end() || it->second.size() != n) return false;
  memcpy(b, it->second.data(), n); return true;
}
void hw_store_write(const char* k, const void* b, size_t n) { kv[k].assign((const uint8_t*)b, (const uint8_t*)b + n); }
size_t hw_store_read_prefix(const char* k, void* b, size_t n) {
  auto it = kv.find(k);
  if (it == kv.end()) return 0;
  memcpy(b, it->second.data(), it->second.size() < n ? it->second.size() : n);
  return it->second.size();
}

int sim_tones = 0;
void hw_tones(const uint16_t* f, const uint16_t* ms, int n, int vol) { sim_tones++; printf("SND first=%d n=%d vol=%d\n", n ? f[0] : 0, n, vol); }
float sim_tiltv = 0; float sim_tilt = 0;
float hw_tilt() { return sim_tiltv; }

bool hw_clock_lost() { return getenv("CLOCKLOST") != NULL; }

static bool jOn = false; uint16_t sim_jackbumps = 0; float sim_motion = 0;
void hw_jacks_begin(uint8_t) { jOn = true; sim_jackbumps = 0; }
void hw_jacks_end() { jOn = false; }
uint16_t hw_jacks() { return sim_jackbumps / 2; }
uint16_t hw_jack_bumps() { return sim_jackbumps; }
float hw_motion() { return sim_motion; }
