#include "events.h"
#include "hw.h"
#include <string.h>

struct EventsCfg { uint8_t version, presets, typeMask, n; Event ev[EVENTS_MAX]; };
static EventsCfg cfg;
static bool loaded = false;

const char* ev_type_name(int t) { static const char* n[] = {"Birthday", "School", "Holiday", "Other"}; return n[t < 0 || t >= EV_TYPES ? 3 : t]; }
uint32_t ev_type_color(int t) { static const uint32_t c[] = {0xFFD43B, 0x4DA3FF, 0xFF6B8E, 0x9B7BFF}; return c[t < 0 || t >= EV_TYPES ? 3 : t]; }

// ---------------------------------------------------------------- dates
long ev_dn(int y, int m, int d) {
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  long yoe = y - era * 400;
  long doy = (153L * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
bool ev_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
int  ev_dim(int y, int m) { static const int t[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; return m == 2 && ev_leap(y) ? 29 : t[m - 1]; }
static int wday_of(long dn) { return (int)((((dn + 4) % 7) + 7) % 7); }

// ---------------------------------------------------------------- storage (+ move over the old Days Until data)
struct OldFam { char name[13]; uint8_t mo, d; };
struct OldDays { uint8_t version, flags, myMo, myD, nFam; OldFam fam[10]; };

// The school calendar that ships on the watch (one-off events; name, month, day, year, extra days, no school?)
static void seed_school() {
  struct S { const char* n; uint8_t mo, d; uint16_t y; uint8_t span, off; };
  static const S s[] = {
    {"Half Day", 12, 17, 2026, 0, 0}, {"Winter Break", 12, 18, 2026, 17, 1}, {"Day Off", 1, 5, 2027, 0, 1},
    {"Back to School", 1, 6, 2027, 0, 0}, {"MLK Day", 1, 18, 2027, 0, 1}, {"Presidents Day", 2, 15, 2027, 0, 1},
    {"Spring Break", 3, 15, 2027, 4, 1}, {"Good Friday", 3, 26, 2027, 0, 1}, {"Last Half Day", 5, 26, 2027, 0, 0}};
  for (const S& x : s) {
    if (cfg.n >= EVENTS_MAX) break;
    Event& e = cfg.ev[cfg.n++];
    memset(&e, 0, sizeof e);
    strncpy(e.name, x.n, sizeof e.name - 1); e.type = EV_SCHOOL; e.mo = x.mo; e.d = x.d; e.year = x.y; e.span = x.span; e.noSchool = x.off;
  }
}

// Family birthdays added later: applied once to watches that already have a saved list (key "evseed" = revision done)
static void add_birthdays() {
  struct B { const char* n; uint8_t mo, d; };
  static const B b[] = {{"Dad", 9, 19}, {"Austin", 9, 22}, {"Gramma", 4, 30}, {"Grampa", 2, 9}};
  for (const B& x : b) {
    if (cfg.n >= EVENTS_MAX) break;
    Event& e = cfg.ev[cfg.n++];
    memset(&e, 0, sizeof e);
    strncpy(e.name, x.n, sizeof e.name - 1); e.type = EV_BIRTHDAY; e.mo = x.mo; e.d = x.d; e.yearly = 1;
  }
}

static void load() {
  if (loaded) return;
  loaded = true;
  EventsCfg c;
  if (hw_store_read("events", &c, sizeof c) && c.version == 2 && c.n <= EVENTS_MAX) {
    cfg = c;
    uint8_t rev = 0; hw_store_read("evseed", &rev, 1);
    if (rev < 2) { add_birthdays(); rev = 2; hw_store_write("evseed", &rev, 1); hw_store_write("events", &cfg, sizeof cfg); }
    return;
  }
  memset(&cfg, 0, sizeof cfg);
  cfg.version = 2; cfg.presets = 0x0F; cfg.typeMask = 0x0F;
  OldDays o;
  if (hw_store_read("days", &o, sizeof o) && o.version == 1 && o.nFam <= 10) {
    cfg.presets = o.flags & 0x0F;
    if (o.myMo && (o.flags & 16) && cfg.n < EVENTS_MAX) {
      Event& e = cfg.ev[cfg.n++];
      memset(&e, 0, sizeof e);
      strcpy(e.name, "My Birthday"); e.type = EV_BIRTHDAY; e.mo = o.myMo; e.d = o.myD; e.yearly = 1;
    }
    for (int i = 0; i < o.nFam && cfg.n < EVENTS_MAX; i++) {
      Event& e = cfg.ev[cfg.n++];
      memset(&e, 0, sizeof e);
      strncpy(e.name, o.fam[i].name, sizeof e.name - 1); e.type = EV_BIRTHDAY; e.mo = o.fam[i].mo; e.d = o.fam[i].d; e.yearly = 1;
    }
    if (!(o.flags & 32)) cfg.typeMask &= (uint8_t)~(1 << EV_BIRTHDAY);
  }
  seed_school();
  add_birthdays();
  { uint8_t rev = 2; hw_store_write("evseed", &rev, 1); }
  hw_store_write("events", &cfg, sizeof cfg);
}
void events_save() { load(); hw_store_write("events", &cfg, sizeof cfg); }
int events_count() { load(); return cfg.n; }
Event* events_at(int i) { load(); return i >= 0 && i < cfg.n ? &cfg.ev[i] : nullptr; }
bool events_add(const Event& e) { load(); if (cfg.n >= EVENTS_MAX) return false; cfg.ev[cfg.n++] = e; events_save(); return true; }
void events_remove(int i) {
  load();
  if (i < 0 || i >= cfg.n) return;
  for (int k = i; k < cfg.n - 1; k++) cfg.ev[k] = cfg.ev[k + 1];
  cfg.n--;
  events_save();
}

// ---------------------------------------------------------------- queries
static long start_dn(const Event& e, int yr) {          // first day of the event in year yr
  int dd = (e.yearly && e.mo == 2 && e.d == 29 && !ev_leap(yr)) ? 28 : e.d;
  return ev_dn(e.yearly ? yr : e.year, e.mo, dd);
}
bool event_on_date(const Event& e, int y, int m, int d) {
  long t = ev_dn(y, m, d);
  for (int yr = e.yearly ? y - 1 : e.year; yr <= (e.yearly ? y : e.year); yr++) {
    long s = start_dn(e, yr);
    if (t >= s && t <= s + e.span) return true;
  }
  return false;
}
int event_days_until(const Event& e, int y, int m, int d) {
  if (event_on_date(e, y, m, d)) return 0;               // inside the event right now
  long today = ev_dn(y, m, d);
  if (e.yearly) {
    for (int yr = y; yr <= y + 1; yr++) { long c = start_dn(e, yr) - today; if (c >= 0) return (int)c; }
    return 0;
  }
  long c = start_dn(e, 0) - today;
  return c >= 0 ? (int)c : -1;
}
int events_on_date(int y, int m, int d, int* idx, int max) {
  load();
  int n = 0;
  for (int i = 0; i < cfg.n && n < max; i++) if (event_on_date(cfg.ev[i], y, m, d)) idx[n++] = i;
  return n;
}
bool events_no_school_today() {
  load();
  WTime t = hw_now();
  for (int i = 0; i < cfg.n; i++)
    if (cfg.ev[i].type == EV_SCHOOL && cfg.ev[i].noSchool && event_on_date(cfg.ev[i], t.y, t.mo, t.d)) return true;
  return false;
}

// ---------------------------------------------------------------- presets / filters
const char* preset_name(int p) { static const char* n[] = {"Thanksgiving", "Christmas", "Valentine's Day", "4th of July"}; return n[p & 3]; }
int preset_days_until(int p, int y, int m, int d) {
  long today = ev_dn(y, m, d);
  for (int yr = y; yr <= y + 1; yr++) {
    long c;
    if (p == 0) { int wd = wday_of(ev_dn(yr, 11, 1)); c = ev_dn(yr, 11, 1 + ((4 - wd + 7) % 7) + 21) - today; }
    else if (p == 1) c = ev_dn(yr, 12, 25) - today;
    else if (p == 2) c = ev_dn(yr, 2, 14) - today;
    else c = ev_dn(yr, 7, 4) - today;
    if (c >= 0) return (int)c;
  }
  return 0;
}
bool events_preset_on(int p) { load(); return (cfg.presets >> p) & 1; }
void events_set_preset(int p, bool on) { load(); if (on) cfg.presets |= (uint8_t)(1 << p); else cfg.presets &= (uint8_t)~(1 << p); events_save(); }
bool events_type_shown(int t) { load(); return (cfg.typeMask >> t) & 1; }
void events_set_type_shown(int t, bool on) { load(); if (on) cfg.typeMask |= (uint8_t)(1 << t); else cfg.typeMask &= (uint8_t)~(1 << t); events_save(); }
