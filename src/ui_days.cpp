// "Days Until": a screen between the stopwatch and the calendar counting down to upcoming events
// (the same events that show on the calendar) plus a few ready-made holidays.
// The gear picks which event types and holidays to show and opens the full event list.
#include "ui.h"
#include "ui_common.h"
#include "events.h"
#include "hw.h"
#include "pet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char* MON[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static lv_obj_t *tileRef, *page, *listBox;
static void (*backFn)();
static long shownDn = -1;
static void rebuild();
static const uint8_t COUNT_OPTS[6] = {1, 2, 3, 5, 7, 10};
static uint8_t showN = 0;
static int days_count() {
  if (!showN) { showN = 3; hw_store_read("dayscount", &showN, 1); if (showN < 1 || showN > 10) showN = 3; }
  return showN;
}
static void page_config();
static void page_events();

// ---------------------------------------------------------------- the main list
struct Item { char name[24]; int days; uint32_t col; int type; };

static int collect(Item* out, int max) {
  WTime t = hw_now();
  int n = 0;
  auto add = [&](const char* name, int days, int type) {
    if (n < max) { snprintf(out[n].name, sizeof out[n].name, "%s", name); out[n].days = days; out[n].type = type; out[n].col = ev_type_color(type); n++; }
  };
  if (events_type_shown(EV_HOLIDAY))
    for (int p = 0; p < PRESET_COUNT; p++) if (events_preset_on(p)) add(preset_name(p), preset_days_until(p, t.y, t.mo, t.d), EV_HOLIDAY);
  for (int i = 0; i < events_count(); i++) {
    Event* e = events_at(i);
    if (!events_type_shown(e->type)) continue;
    int d = event_days_until(*e, t.y, t.mo, t.d);
    if (d >= 0) add(e->name, d, e->type);
  }
  for (int i = 1; i < n; i++) { Item k = out[i]; int j = i - 1; while (j >= 0 && out[j].days > k.days) { out[j + 1] = out[j]; j--; } out[j + 1] = k; }
  int cap = days_count();                                   // only the next few, but every chosen type gets its soonest first
  static Item tmp[EVENTS_MAX + PRESET_COUNT];
  bool take[EVENTS_MAX + PRESET_COUNT] = {false};
  uint8_t seen = 0; int taken = 0;
  for (int i = 0; i < n && taken < cap; i++) if (!(seen & (1 << out[i].type))) { seen |= (uint8_t)(1 << out[i].type); take[i] = true; taken++; }
  for (int i = 0; i < n && taken < cap; i++) if (!take[i]) { take[i] = true; taken++; }
  int m = 0;
  for (int i = 0; i < n; i++) if (take[i]) tmp[m++] = out[i];   // still soonest first
  memcpy(out, tmp, m * sizeof(Item));
  return m;
}

static void on_gear(lv_event_t*) { page_config(); }

static void rebuild() {
  lv_obj_clean(tileRef);
  page = NULL; backFn = NULL;
  WTime t = hw_now(); shownDn = ev_dn(t.y, t.mo, t.d);
  lv_obj_t* h = ui_label(tileRef, "Days Until", &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(h, LV_ALIGN_TOP_MID, 0, 24);
  lv_obj_t* g = ui_button(tileRef, LV_SYMBOL_SETTINGS, 48, 48, 0x23262F, on_gear);
  lv_obj_set_style_radius(g, LV_RADIUS_CIRCLE, 0);
  lv_obj_align(g, LV_ALIGN_TOP_RIGHT, -40, 14);

  listBox = lv_obj_create(tileRef);
  lv_obj_remove_style_all(listBox);
  lv_obj_set_size(listBox, 370, 380);
  lv_obj_set_pos(listBox, 20, 76);
  lv_obj_set_flex_flow(listBox, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(listBox, 8, 0);
  lv_obj_set_scroll_dir(listBox, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(listBox, LV_SCROLLBAR_MODE_OFF);
  lv_obj_add_flag(listBox, LV_OBJ_FLAG_GESTURE_BUBBLE);

  static Item items[EVENTS_MAX + PRESET_COUNT];
  int n = collect(items, EVENTS_MAX + PRESET_COUNT);
  if (!n) {
    lv_obj_t* e = ui_label(tileRef, "Nothing to count down to.\nTap the gear to choose\nwhat to show.", &lv_font_montserrat_20, 0x8A91A0);
    lv_obj_set_style_text_align(e, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(e, LV_ALIGN_CENTER, 0, 0);
    return;
  }
  for (int i = 0; i < n; i++) {
    lv_obj_t* c = lv_obj_create(listBox);
    ui_plain(c);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(c, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_size(c, 370, 66);
    lv_obj_set_style_radius(c, 18, 0);
    lv_obj_set_style_bg_color(c, lv_color_hex(0x15171D), 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    if (i == 0) { lv_obj_set_style_border_width(c, 2, 0); lv_obj_set_style_border_color(c, lv_color_hex(items[i].col), 0); }
    lv_obj_t* bar = lv_obj_create(c);
    ui_plain(bar);
    lv_obj_set_size(bar, 8, 34);
    lv_obj_align(bar, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_set_style_radius(bar, 4, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(items[i].col), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_t* nm = ui_label(c, items[i].name, strlen(items[i].name) > 11 ? &lv_font_montserrat_20 : &lv_font_montserrat_22, 0xFFFFFF);
    lv_obj_align(nm, LV_ALIGN_LEFT_MID, 32, -9);
    lv_obj_t* ty = ui_label(c, ev_type_name(items[i].type), &lv_font_montserrat_14, 0x8A91A0);
    lv_obj_align(ty, LV_ALIGN_LEFT_MID, 32, 14);
    char b[24];
    if (items[i].days == 0) { lv_obj_t* l = ui_label(c, "Today!", &lv_font_montserrat_28, 0xFFD43B); lv_obj_align(l, LV_ALIGN_RIGHT_MID, -18, 0); }
    else if (items[i].days == 1) { lv_obj_t* l = ui_label(c, "Tomorrow", &lv_font_montserrat_24, items[i].col); lv_obj_align(l, LV_ALIGN_RIGHT_MID, -18, 0); }
    else {
      lv_obj_t* u = ui_label(c, "days", &lv_font_montserrat_14, 0x8A91A0);
      lv_obj_align(u, LV_ALIGN_RIGHT_MID, -14, 6);
      snprintf(b, sizeof b, "%d", items[i].days);
      lv_obj_t* l = ui_label(c, b, &lv_font_montserrat_36, items[i].col);
      lv_obj_align_to(l, u, LV_ALIGN_OUT_LEFT_MID, -6, -4);
    }
  }
}

void ui_days_tick() {                                       // new day -> counts change
  if (!tileRef || page) return;
  WTime t = hw_now();
  if (ev_dn(t.y, t.mo, t.d) != shownDn) rebuild();
}

// ---------------------------------------------------------------- page scaffolding
static void on_back(lv_event_t*) {
  if (page) { lv_obj_delete(page); page = NULL; }
  if (backFn) { void (*f)() = backFn; backFn = NULL; f(); return; }
  rebuild();
}
static lv_obj_t* open_page(const char* title) {
  if (page) { lv_obj_delete(page); page = NULL; }
  backFn = NULL;
  page = lv_obj_create(tileRef);
  ui_plain(page);
  lv_obj_set_size(page, 410, 502);
  lv_obj_set_pos(page, 0, 0);
  lv_obj_set_style_bg_color(page, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(page, LV_OPA_COVER, 0);
  lv_obj_t* b = ui_button(page, LV_SYMBOL_LEFT "  Back", 130, 46, 0x23262F, on_back);
  lv_obj_align(b, LV_ALIGN_TOP_LEFT, 40, 24);
  lv_obj_t* t = ui_label(page, title, strlen(title) > 10 ? &lv_font_montserrat_24 : &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 62, 34);
  return page;
}
static lv_obj_t* scroller(lv_obj_t* p) {
  lv_obj_t* box = lv_obj_create(p);
  lv_obj_remove_style_all(box);
  lv_obj_set_size(box, 370, 382);
  lv_obj_set_pos(box, 20, 80);
  lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(box, 8, 0);
  lv_obj_set_scroll_dir(box, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_OFF);
  lv_obj_add_flag(box, LV_OBJ_FLAG_GESTURE_BUBBLE);
  return box;
}

// ---------------------------------------------------------------- all events
static void editor_done() { page_events(); }
static void on_event_row(lv_event_t* e) {
  WTime t = hw_now();
  ui_event_editor(tileRef, (int)(intptr_t)lv_event_get_user_data(e), t.y, t.mo, t.d, editor_done);
}
static void on_event_add(lv_event_t*) {
  WTime t = hw_now();
  ui_event_editor(tileRef, -1, t.y, t.mo, t.d, editor_done);
}
static void page_events() {
  lv_obj_t* p = open_page("Events"); backFn = page_config;
  lv_obj_t* box = scroller(p);
  WTime t = hw_now();
  int order[EVENTS_MAX], key[EVENTS_MAX], n = events_count();      // soonest first, finished one-offs last
  for (int i = 0; i < n; i++) { order[i] = i; int d = event_days_until(*events_at(i), t.y, t.mo, t.d); key[i] = d < 0 ? 99999 : d; }
  for (int i = 1; i < n; i++) { int o = order[i], k = key[o], j = i - 1; while (j >= 0 && key[order[j]] > k) { order[j + 1] = order[j]; j--; } order[j + 1] = o; }
  for (int q = 0; q < n; q++) {
    int i = order[q];
    Event* e = events_at(i);
    lv_obj_t* r = lv_obj_create(box);
    ui_plain(r);
    lv_obj_set_size(r, 370, 58);
    lv_obj_set_style_radius(r, 16, 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(0x15171D), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(0x2B3040), LV_STATE_PRESSED);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(r, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(r, on_event_row, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    lv_obj_t* bar = lv_obj_create(r);
    ui_plain(bar);
    lv_obj_set_size(bar, 8, 30);
    lv_obj_align(bar, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_set_style_radius(bar, 4, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(ev_type_color(e->type)), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_t* nm = ui_label(r, e->name, &lv_font_montserrat_20, key[i] == 99999 ? 0x6F7686 : 0xFFFFFF);
    lv_obj_align(nm, LV_ALIGN_LEFT_MID, 32, 0);
    char b[24];
    if (e->yearly) snprintf(b, sizeof b, "%d %s", e->d, MON[(e->mo - 1) % 12]);
    else snprintf(b, sizeof b, "%d %s %d", e->d, MON[(e->mo - 1) % 12], (int)e->year);
    lv_obj_t* v = ui_label(r, b, &lv_font_montserrat_16, 0x9AA3B5);
    lv_obj_align(v, LV_ALIGN_RIGHT_MID, -40, 0);
    lv_obj_t* ch = ui_label(r, LV_SYMBOL_RIGHT, &lv_font_montserrat_16, 0x6F7686);
    lv_obj_align(ch, LV_ALIGN_RIGHT_MID, -12, 0);
  }
  if (n < EVENTS_MAX) { ui_button(box, "+  Add event", 370, 56, 0x2E5CB8, on_event_add); }
  else ui_label(box, "That's the maximum (40).", &lv_font_montserrat_14, 0x8A91A0);
}

// ---------------------------------------------------------------- what to show
static void on_type_switch(lv_event_t* e) {
  events_set_type_shown((int)(intptr_t)lv_event_get_user_data(e), lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED));
}
static void on_preset_switch(lv_event_t* e) {
  events_set_preset((int)(intptr_t)lv_event_get_user_data(e), lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED));
}
static void sw_row(lv_obj_t* box, const char* name, uint32_t dot, bool on, lv_event_cb_t cb, int tag) {
  lv_obj_t* r = lv_obj_create(box);
  ui_plain(r);
  lv_obj_set_size(r, 370, 54);
  lv_obj_set_style_radius(r, 18, 0);
  lv_obj_set_style_bg_color(r, lv_color_hex(0x15171D), 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
  lv_obj_add_flag(r, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* bar = lv_obj_create(r);
  ui_plain(bar);
  lv_obj_set_size(bar, 8, 28);
  lv_obj_align(bar, LV_ALIGN_LEFT_MID, 12, 0);
  lv_obj_set_style_radius(bar, 4, 0);
  lv_obj_set_style_bg_color(bar, lv_color_hex(dot), 0);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
  lv_obj_t* n = ui_label(r, name, &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_align(n, LV_ALIGN_LEFT_MID, 32, 0);
  lv_obj_t* sw = lv_switch_create(r);
  lv_obj_set_size(sw, 56, 30);
  lv_obj_align(sw, LV_ALIGN_RIGHT_MID, -14, 0);
  lv_obj_set_style_bg_color(sw, lv_color_hex(0x3A3F4D), 0);
  lv_obj_set_style_bg_color(sw, lv_color_hex(0x2E9E5B), (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
  if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
  lv_obj_add_flag(sw, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, (void*)(intptr_t)tag);
}
static lv_obj_t* countBtn[6];
static void refresh_count() {
  for (int i = 0; i < 6; i++) {
    bool on = days_count() == COUNT_OPTS[i];
    lv_obj_set_style_bg_color(countBtn[i], lv_color_hex(on ? 0x2E5CB8 : 0x23262F), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(countBtn[i], 0), lv_color_hex(on ? 0xFFFFFF : 0x9AA3B5), 0);
  }
}
static void on_count(lv_event_t* e) {
  showN = COUNT_OPTS[(int)(intptr_t)lv_event_get_user_data(e)];
  hw_store_write("dayscount", &showN, 1);
  refresh_count();
}
static void page_config() {
  lv_obj_t* p = open_page("Show");
  lv_obj_t* box = scroller(p);
  ui_label(box, "How many upcoming events to show", &lv_font_montserrat_16, 0x9AA3B5);
  {
    lv_obj_t* row = lv_obj_create(box);
    ui_plain(row);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(row, 370, 54);
    lv_obj_add_flag(row, LV_OBJ_FLAG_GESTURE_BUBBLE);
    for (int i = 0; i < 6; i++) {
      char b[4]; snprintf(b, sizeof b, "%d", COUNT_OPTS[i]);
      countBtn[i] = ui_button(row, b, 56, 50, 0x23262F, on_count, (void*)(intptr_t)i);
      lv_obj_set_pos(countBtn[i], i * 62, 2);
    }
    refresh_count();
  }
  ui_label(box, "Types of events", &lv_font_montserrat_16, 0x9AA3B5);
  for (int t = 0; t < EV_TYPES; t++) {
    static const char* tn[EV_TYPES] = {"Birthdays", "School events", "Holidays", "Other events"};
    sw_row(box, tn[t], ev_type_color(t), events_type_shown(t), on_type_switch, t);
  }
  ui_label(box, "Count down to these holidays", &lv_font_montserrat_16, 0x9AA3B5);
  for (int q = 0; q < PRESET_COUNT; q++) sw_row(box, preset_name(q), ev_type_color(EV_HOLIDAY), events_preset_on(q), on_preset_switch, q);
  lv_obj_t* a = ui_button(box, "All events", 370, 56, 0x2E5CB8, [](lv_event_t*) { page_events(); });
  (void)a;
}

void ui_days_config() { if (tileRef) page_config(); }
void ui_days_reset() { if (tileRef) rebuild(); }

void ui_build_days(lv_obj_t* tile) {
  tileRef = tile; page = NULL; backFn = NULL; shownDn = -1;
  rebuild();
}
