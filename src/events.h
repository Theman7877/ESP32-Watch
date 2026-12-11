// Calendar events: one list shared by the calendar and the Days Until screen.
#pragma once
#include <stdint.h>

enum EvType : uint8_t { EV_BIRTHDAY, EV_SCHOOL, EV_HOLIDAY, EV_OTHER, EV_TYPES };
#define EVENTS_MAX 40

struct Event {
  char     name[15];
  uint8_t  type;        // EvType
  uint8_t  mo, d;       // month 1..12, day 1..31
  uint8_t  yearly;      // 1 = every year, 0 = once (on `year`)
  uint8_t  noSchool;    // School events only: School Mode is paused that day
  uint16_t year;        // used when !yearly
  uint8_t  span;        // extra days after the start (a break running several days)
};

const char* ev_type_name(int t);
uint32_t    ev_type_color(int t);

// date maths shared by the UI
long ev_dn(int y, int m, int d);                // days since 1970-01-01
bool ev_leap(int y);
int  ev_dim(int y, int m);

// the list
int    events_count();
Event* events_at(int i);
bool   events_add(const Event& e);              // false when full
void   events_remove(int i);
void   events_save();

bool event_on_date(const Event& e, int y, int m, int d);
int  event_days_until(const Event& e, int y, int m, int d);     // -1 if a one-off already passed
int  events_on_date(int y, int m, int d, int* idx, int max);    // indices of user events on a date
bool events_no_school_today();                                  // a "no school" event falls on today

// ready-made holidays for Days Until (not stored as events)
#define PRESET_COUNT 4
const char* preset_name(int p);
int         preset_days_until(int p, int y, int m, int d);
bool        events_preset_on(int p);
void        events_set_preset(int p, bool on);
bool        events_type_shown(int t);           // Days Until filter
void        events_set_type_shown(int t, bool on);
