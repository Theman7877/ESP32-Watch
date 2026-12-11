// Host-side stand-in for hw.cpp so the UI can be rendered on a PC.
#include "../src/hw.h"
#include <map>
#include <string>
#include <vector>
#include <string.h>

static WTime T = {2026, 12, 11, 10, 8, 30, 5};
static int batt = 82; static bool chg = false; static uint32_t stp = 4321;
static std::map<std::string, std::vector<uint8_t>> kv;

void sim_set_time(int h, int mi, int s) { T.h = h; T.mi = mi; T.s = s; }
void sim_set_battery(int p, bool c) { batt = p; chg = c; }
void sim_set_steps(uint32_t s) { stp = s; }
void sim_clear_store() { kv.clear(); }

void hw_init() {}
void hw_loop() {}
WTime hw_now() { return T; }
uint32_t hw_epoch() { return (uint32_t)T.h * 3600 + T.mi * 60 + T.s + 1700000000u; }
void hw_set_time(int y, int mo, int d, int h, int mi, int s) { T = {y, mo, d, h, mi, s, T.wday}; }
int hw_battery_pct() { return batt; }
bool hw_charging() { return chg; }
void hw_brightness(uint8_t) {}
uint32_t hw_steps() { return stp; }
bool hw_store_read(const char* k, void* b, size_t n) {
  auto it = kv.find(k); if (it == kv.end() || it->second.size() != n) return false;
  memcpy(b, it->second.data(), n); return true;
}
void hw_store_write(const char* k, const void* b, size_t n) { kv[k].assign((const uint8_t*)b, (const uint8_t*)b + n); }
