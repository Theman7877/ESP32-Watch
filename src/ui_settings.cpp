// Settings: a list (Time, Date, Brightness, Pets); each opens its own page with a Back button.
#include "ui.h"
#include "ui_common.h"
#include "hw.h"
#include "pet.h"
#include <stdio.h>
#include <string.h>

static lv_obj_t *tileRef, *page;
static void build_list();

// ---------------------------------------------------------------- page scaffolding
static void on_back(lv_event_t*) {
  if (page) { lv_obj_delete(page); page = NULL; }
  build_list();                                           // refresh the values shown in the list
}

static lv_obj_t* open_page(const char* title) {
  page = lv_obj_create(tileRef);
  ui_plain(page);
  lv_obj_set_size(page, 410, 502);
  lv_obj_set_pos(page, 0, 0);
  lv_obj_set_style_bg_color(page, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(page, LV_OPA_COVER, 0);
  lv_obj_t* b = ui_button(page, LV_SYMBOL_LEFT "  Back", 130, 46, 0x23262F, on_back);
  lv_obj_align(b, LV_ALIGN_TOP_LEFT, 16, 14);
  lv_obj_t* t = ui_label(page, title, &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 40, 22);
  return page;
}

static lv_obj_t* roller(lv_obj_t* p, const char* opts, int sel, int w, bool infinite) {
  lv_obj_t* r = lv_roller_create(p);
  lv_roller_set_options(r, opts, infinite ? LV_ROLLER_MODE_INFINITE : LV_ROLLER_MODE_NORMAL);
  lv_roller_set_visible_row_count(r, 3);
  lv_obj_set_width(r, w);
  lv_obj_set_style_text_font(r, &lv_font_montserrat_28, 0);
  lv_obj_set_style_bg_color(r, lv_color_hex(0x15171D), 0);
  lv_obj_set_style_text_color(r, lv_color_hex(0x777D8C), 0);
  lv_obj_set_style_text_color(r, lv_color_hex(0xFFFFFF), LV_PART_SELECTED);
  lv_obj_set_style_bg_color(r, lv_color_hex(0x2B3040), LV_PART_SELECTED);
  lv_obj_set_style_border_width(r, 0, 0);
  lv_roller_set_selected(r, sel, LV_ANIM_OFF);
  return r;
}

// ---------------------------------------------------------------- Time
static lv_obj_t *hourR, *minR;
static void on_apply_time(lv_event_t*) {
  WTime t = hw_now();
  hw_set_time(t.y, t.mo, t.d, (int)lv_roller_get_selected(hourR), (int)lv_roller_get_selected(minR), 0);
  ui_refresh_clock();
  on_back(NULL);
}
static void page_time() {
  lv_obj_t* p = open_page("Time");
  char hs[200] = {0}, ms[400] = {0};
  for (int i = 0, n = 0; i < 24; i++) n += snprintf(hs + n, sizeof hs - n, i ? "\n%02d" : "%02d", i);
  for (int i = 0, n = 0; i < 60; i++) n += snprintf(ms + n, sizeof ms - n, i ? "\n%02d" : "%02d", i);
  WTime now = hw_now();
  hourR = roller(p, hs, now.h, 120, true);
  minR  = roller(p, ms, now.mi, 120, true);
  lv_obj_align(hourR, LV_ALIGN_TOP_MID, -80, 120);
  lv_obj_align(minR, LV_ALIGN_TOP_MID, 80, 120);
  lv_obj_t* c = ui_label(p, ":", &lv_font_montserrat_48, 0xFFFFFF);
  lv_obj_align(c, LV_ALIGN_TOP_MID, 0, 160);
  lv_obj_t* a = ui_button(p, "Set time", 260, 60, 0x2E9E5B, on_apply_time);
  lv_obj_align(a, LV_ALIGN_TOP_MID, 0, 320);
}

// ---------------------------------------------------------------- Date
static lv_obj_t *monR, *dayR, *yearR;
static void on_apply_date(lv_event_t*) {
  WTime t = hw_now();
  int y = 2024 + (int)lv_roller_get_selected(yearR), m = (int)lv_roller_get_selected(monR) + 1;
  int d = (int)lv_roller_get_selected(dayR) + 1;
  static const int dm[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (d > dm[m - 1]) d = dm[m - 1];
  if (m == 2 && d == 29 && !((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) d = 28;
  hw_set_time(y, m, d, t.h, t.mi, t.s);
  ui_refresh_clock();
  on_back(NULL);
}
static void page_date() {
  lv_obj_t* p = open_page("Date");
  static char mo[] = "Jan\nFeb\nMar\nApr\nMay\nJun\nJul\nAug\nSep\nOct\nNov\nDec";
  char ds[120] = {0}, ys[200] = {0};
  for (int i = 1, n = 0; i <= 31; i++) n += snprintf(ds + n, sizeof ds - n, i > 1 ? "\n%d" : "%d", i);
  for (int y = 2024, n = 0; y <= 2044; y++) n += snprintf(ys + n, sizeof ys - n, y > 2024 ? "\n%d" : "%d", y);
  WTime now = hw_now();
  monR  = roller(p, mo, now.mo - 1, 110, true);
  dayR  = roller(p, ds, now.d - 1, 90, true);
  yearR = roller(p, ys, now.y - 2024 < 0 ? 0 : now.y - 2024, 130, false);
  lv_obj_align(monR, LV_ALIGN_TOP_LEFT, 24, 120);
  lv_obj_align(dayR, LV_ALIGN_TOP_LEFT, 150, 120);
  lv_obj_align(yearR, LV_ALIGN_TOP_LEFT, 256, 120);
  lv_obj_t* a = ui_button(p, "Set date", 260, 60, 0x2E9E5B, on_apply_date);
  lv_obj_align(a, LV_ALIGN_TOP_MID, 0, 320);
}

// ---------------------------------------------------------------- Brightness
static lv_obj_t* brightLbl;
static void on_bright(lv_event_t* e) {
  int v = lv_slider_get_value((lv_obj_t*)lv_event_get_target(e));
  ui_set_brightness((uint8_t)v);
  lv_label_set_text_fmt(brightLbl, "%d%%", v * 100 / 255);
}
static void page_brightness() {
  lv_obj_t* p = open_page("Brightness");
  int v = ui_brightness();
  brightLbl = ui_label(p, "", &lv_font_montserrat_48, 0xFFD43B);
  lv_label_set_text_fmt(brightLbl, "%d%%", v * 100 / 255);
  lv_obj_align(brightLbl, LV_ALIGN_TOP_MID, 0, 130);
  lv_obj_t* sl = lv_slider_create(p);
  lv_obj_set_size(sl, 320, 16);
  lv_obj_align(sl, LV_ALIGN_TOP_MID, 0, 240);
  lv_slider_set_range(sl, 20, 255);
  lv_slider_set_value(sl, v, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(sl, lv_color_hex(0xFFD43B), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sl, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
  lv_obj_set_style_pad_all(sl, 10, LV_PART_KNOB);
  lv_obj_add_event_cb(sl, on_bright, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_t* note = ui_label(p, "The screen dims by itself when idle.", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(note, LV_ALIGN_TOP_MID, 0, 300);
}

// ---------------------------------------------------------------- Pets
static lv_obj_t *sleepVal, *sleepNote, *growBtn[3];
static lv_obj_t* newPetLbl;
static uint32_t armedAt = 0;

static void fmt_hour(char* out, size_t n, int h) {
  int hh = h % 24;
  snprintf(out, n, "%d %s", hh % 12 == 0 ? 12 : hh % 12, hh < 12 ? "AM" : "PM");
}
static void refresh_sleep() {
  char a[12], b[12], buf[64];
  fmt_hour(a, sizeof a, PET_BED_HOUR);
  fmt_hour(b, sizeof b, PET_BED_HOUR + psettings.sleepHours);
  lv_label_set_text_fmt(sleepVal, "%d h", psettings.sleepHours);
  snprintf(buf, sizeof buf, "Sleeps %s to %s", a, b);
  lv_label_set_text(sleepNote, buf);
}
static void on_sleep_adj(lv_event_t* e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e);
  int v = psettings.sleepHours + d;
  if (v < 1) v = 1;
  if (v > 12) v = 12;
  psettings.sleepHours = (uint8_t)v;
  pet_settings_save();
  refresh_sleep();
}
static const int GROW_OPTS[3] = {3, 5, 0};
static void refresh_grow() {
  for (int i = 0; i < 3; i++) {
    bool on = psettings.growDays == GROW_OPTS[i];
    lv_obj_set_style_bg_color(growBtn[i], lv_color_hex(on ? 0x2E9E5B : 0x23262F), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(growBtn[i], 0), lv_color_hex(on ? 0xFFFFFF : 0x9AA3B5), 0);
  }
}
static void on_grow(lv_event_t* e) {
  psettings.growDays = (uint8_t)GROW_OPTS[(int)(intptr_t)lv_event_get_user_data(e)];
  pet_settings_save();
  refresh_grow();
}
static void on_new_pet(lv_event_t*) {
  if (armedAt && lv_tick_get() - armedAt < 3000) { armedAt = 0; pet_release(); ui_show_picker(); return; }
  armedAt = lv_tick_get();
  lv_label_set_text(newPetLbl, "Tap again to confirm");
  lv_timer_t* t = lv_timer_create([](lv_timer_t*) { if (page && armedAt) { armedAt = 0; lv_label_set_text(newPetLbl, "Get a new present"); } }, 3000, NULL);
  lv_timer_set_repeat_count(t, 1);
}

static void page_pets() {
  lv_obj_t* p = open_page("Pets");
  // --- sleep hours
  lv_obj_t* l1 = ui_label(p, "Sleep hours", &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_align(l1, LV_ALIGN_TOP_LEFT, 28, 90);
  lv_obj_t* m = ui_button(p, "-", 70, 60, 0x23262F, on_sleep_adj, (void*)(intptr_t)-1);
  lv_obj_align(m, LV_ALIGN_TOP_LEFT, 28, 124);
  sleepVal = ui_label(p, "", &lv_font_montserrat_36, 0xFFD43B);
  lv_obj_align(sleepVal, LV_ALIGN_TOP_MID, 0, 134);
  lv_obj_t* pl = ui_button(p, "+", 70, 60, 0x23262F, on_sleep_adj, (void*)(intptr_t)1);
  lv_obj_align(pl, LV_ALIGN_TOP_RIGHT, -28, 124);
  sleepNote = ui_label(p, "", &lv_font_montserrat_14, 0x9AA3B5);
  lv_obj_align(sleepNote, LV_ALIGN_TOP_MID, 0, 192);
  lv_obj_t* mx = ui_label(p, "Up to 12 hours", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(mx, LV_ALIGN_TOP_MID, 0, 214);
  refresh_sleep();
  // --- time to grow
  lv_obj_t* l2 = ui_label(p, "Time to grow", &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_align(l2, LV_ALIGN_TOP_LEFT, 28, 256);
  static const char* names[3] = {"3 days", "5 days", "Never"};
  for (int i = 0; i < 3; i++) {
    growBtn[i] = ui_button(p, names[i], 112, 56, 0x23262F, on_grow, (void*)(intptr_t)i);
    lv_obj_align(growBtn[i], LV_ALIGN_TOP_LEFT, 28 + i * 122, 292);
  }
  refresh_grow();
  lv_obj_t* gn = ui_label(p, "After this long your pet grows up and moves on.", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(gn, LV_ALIGN_TOP_MID, 0, 358);
  // --- new pet
  lv_obj_t* nb = ui_button(p, "", 354, 54, 0x8E2A2A, on_new_pet);
  newPetLbl = lv_obj_get_child(nb, 0);
  lv_label_set_text(newPetLbl, "Get a new present");
  lv_obj_align(nb, LV_ALIGN_BOTTOM_MID, 0, -24);
  lv_obj_t* nt = ui_label(p, "Your current pet will go home.", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(nt, LV_ALIGN_BOTTOM_MID, 0, -84);
}

// ---------------------------------------------------------------- the list
typedef void (*PageFn)();
static void on_row(lv_event_t* e) { ((PageFn)lv_event_get_user_data(e))(); }

static void row(int y, const char* name, const char* value, PageFn fn) {
  lv_obj_t* r = lv_obj_create(tileRef);
  ui_plain(r);
  lv_obj_set_size(r, 370, 68);
  lv_obj_set_pos(r, 20, y);
  lv_obj_set_style_radius(r, 18, 0);
  lv_obj_set_style_bg_color(r, lv_color_hex(0x15171D), 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(r, lv_color_hex(0x2B3040), LV_STATE_PRESSED);
  lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(r, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(r, on_row, LV_EVENT_CLICKED, (void*)fn);
  lv_obj_t* n = ui_label(r, name, &lv_font_montserrat_24, 0xFFFFFF);
  lv_obj_align(n, LV_ALIGN_LEFT_MID, 18, 0);
  lv_obj_t* ch = ui_label(r, LV_SYMBOL_RIGHT, &lv_font_montserrat_20, 0x6F7686);
  lv_obj_align(ch, LV_ALIGN_RIGHT_MID, -16, 0);
  lv_obj_t* v = ui_label(r, value, &lv_font_montserrat_18, 0x9AA3B5);
  lv_obj_align(v, LV_ALIGN_RIGHT_MID, -46, 0);
}

static void build_list() {
  lv_obj_clean(tileRef);
  page = NULL;
  lv_obj_t* t = ui_label(tileRef, "Settings", &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 22);
  WTime now = hw_now();
  static const char* mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  char a[24], b[24], c[24], d[32];
  snprintf(a, sizeof a, "%02d:%02d", now.h, now.mi);
  snprintf(b, sizeof b, "%d %s %d", now.d, mon[(now.mo - 1) % 12], now.y);
  snprintf(c, sizeof c, "%d%%", ui_brightness() * 100 / 255);
  if (psettings.growDays) snprintf(d, sizeof d, "%dh sleep, %dd", psettings.sleepHours, psettings.growDays);
  else snprintf(d, sizeof d, "%dh sleep, no growing", psettings.sleepHours);
  row(82,  "Time",       a, page_time);
  row(162, "Date",       b, page_date);
  row(242, "Brightness", c, page_brightness);
  row(322, "Pets",       d, page_pets);
}

void ui_build_settings(lv_obj_t* tile) {
  tileRef = tile; page = NULL;
  build_list();
}
