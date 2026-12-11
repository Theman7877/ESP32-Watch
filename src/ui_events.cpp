// Event editor: name, type, yearly/once, "no school" (School events) and the date. Used from the calendar and Days Until.
#include "ui.h"
#include "ui_common.h"
#include "events.h"
#include "hw.h"
#include <stdio.h>
#include <string.h>

static struct {
  lv_obj_t *root, *parent, *title, *nameBtn, *chip[EV_TYPES], *rep[2], *schoolBtn, *monR, *dayR, *yearR, *delBtn;
  int idx;
  Event ev;
  uint32_t delArmed;
  void (*done)(void);
} E;

static void finish() {
  void (*cb)(void) = E.done;
  lv_obj_delete(E.root);
  memset(&E, 0, sizeof E);
  if (cb) cb();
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

static void relayout() {
  bool school = E.ev.type == EV_SCHOOL;
  if (school) lv_obj_remove_flag(E.schoolBtn, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(E.schoolBtn, LV_OBJ_FLAG_HIDDEN);
  int ry = school ? 330 : 276;
  if (E.ev.yearly) {
    lv_obj_add_flag(E.yearR, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(E.monR, 90, ry); lv_obj_set_pos(E.dayR, 220, ry);
  } else {
    lv_obj_remove_flag(E.yearR, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(E.monR, 24, ry); lv_obj_set_pos(E.dayR, 150, ry); lv_obj_set_pos(E.yearR, 256, ry);
  }
  if (E.delBtn) lv_obj_set_pos(E.delBtn, 40, ry + 128);
}
static void refresh() {
  for (int t = 0; t < EV_TYPES; t++) {
    bool on = E.ev.type == t;
    lv_obj_set_style_bg_color(E.chip[t], lv_color_hex(on ? ev_type_color(t) : 0x23262F), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(E.chip[t], 0), lv_color_hex(on ? 0x000000 : 0x9AA3B5), 0);
  }
  for (int r = 0; r < 2; r++) {
    bool on = (E.ev.yearly ? 0 : 1) == r;
    lv_obj_set_style_bg_color(E.rep[r], lv_color_hex(on ? 0x2E9E5B : 0x23262F), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(E.rep[r], 0), lv_color_hex(on ? 0xFFFFFF : 0x9AA3B5), 0);
  }
  char b[40]; snprintf(b, sizeof b, "No school this day: %s", E.ev.noSchool ? "Yes" : "No");
  lv_label_set_text(lv_obj_get_child(E.schoolBtn, 0), b);
  lv_obj_set_style_bg_color(E.schoolBtn, lv_color_hex(E.ev.noSchool ? 0x2E9E5B : 0x3A3F4D), 0);
  lv_label_set_text(lv_obj_get_child(E.nameBtn, 0), E.ev.name[0] ? E.ev.name : "Tap to enter a name");
  lv_obj_set_style_text_color(lv_obj_get_child(E.nameBtn, 0), lv_color_hex(E.ev.name[0] ? 0xFFD43B : 0x9AA3B5), 0);
  relayout();
}

static void name_done(const char* n) { if (n) snprintf(E.ev.name, sizeof E.ev.name, "%s", n); refresh(); }
static void on_name(lv_event_t*) { ui_name_editor(E.parent, "Event name", PET_COUNT, E.ev.name, name_done); }
static void on_type(lv_event_t* e) { E.ev.type = (uint8_t)(intptr_t)lv_event_get_user_data(e); if (E.ev.type != EV_SCHOOL) E.ev.noSchool = 0; refresh(); }
static void on_rep(lv_event_t* e) { E.ev.yearly = (uint8_t)((intptr_t)lv_event_get_user_data(e) == 0); refresh(); }
static void on_school(lv_event_t*) { E.ev.noSchool = !E.ev.noSchool; refresh(); }
static void on_back(lv_event_t*) { finish(); }

static void on_save(lv_event_t*) {
  if (!E.ev.name[0]) { lv_obj_set_style_text_color(lv_obj_get_child(E.nameBtn, 0), lv_color_hex(0xFF6B6B), 0); lv_label_set_text(lv_obj_get_child(E.nameBtn, 0), "Please enter a name"); return; }
  Event ev = E.ev;
  ev.mo = (uint8_t)(lv_roller_get_selected(E.monR) + 1);
  int y = 2024 + (int)lv_roller_get_selected(E.yearR);
  ev.year = (uint16_t)(ev.yearly ? 0 : y);
  int d = (int)lv_roller_get_selected(E.dayR) + 1, mx = ev_dim(ev.yearly ? 2024 : y, ev.mo);
  ev.d = (uint8_t)(d > mx ? mx : d);
  if (E.idx >= 0) { Event* p = events_at(E.idx); if (p) { *p = ev; events_save(); } }
  else events_add(ev);
  finish();
}
static void on_delete(lv_event_t* e) {
  lv_obj_t* b = (lv_obj_t*)lv_event_get_target(e);
  if (!E.delArmed || lv_tick_get() - E.delArmed > 3000) { E.delArmed = lv_tick_get(); lv_label_set_text(lv_obj_get_child(b, 0), "Tap again to delete"); return; }
  events_remove(E.idx);
  finish();
}

void ui_event_editor(lv_obj_t* parent, int idx, int y, int mo, int d, void (*done)(void)) {
  memset(&E, 0, sizeof E);
  E.parent = parent; E.idx = idx; E.done = done;
  if (idx >= 0 && events_at(idx)) E.ev = *events_at(idx);
  else { E.ev.type = EV_BIRTHDAY; E.ev.yearly = 1; E.ev.mo = (uint8_t)mo; E.ev.d = (uint8_t)d; E.ev.year = (uint16_t)y; }
  if (E.ev.year < 2024) E.ev.year = (uint16_t)y;

  E.root = lv_obj_create(parent);
  ui_plain(E.root);
  lv_obj_add_flag(E.root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(E.root, LV_OBJ_FLAG_SCROLL_CHAIN);
  lv_obj_set_scroll_dir(E.root, LV_DIR_VER);
  lv_obj_add_flag(E.root, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scrollbar_mode(E.root, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_size(E.root, 410, 502);
  lv_obj_set_pos(E.root, 0, 0);
  lv_obj_set_style_bg_color(E.root, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(E.root, LV_OPA_COVER, 0);

  lv_obj_t* b = ui_button(E.root, "Back", 112, 58, 0x23262F, on_back);
  lv_obj_set_pos(b, 30, 18);
  ui_back_register(E.root, [] { finish(); });
  lv_obj_t* s = ui_button(E.root, "Save", 112, 58, 0x2E9E5B, on_save);
  lv_obj_set_pos(s, 268, 18);
  E.title = ui_label(E.root, idx >= 0 ? "Edit event" : "New event", &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_align(E.title, LV_ALIGN_TOP_MID, 0, 38);

  E.nameBtn = ui_button(E.root, "", 330, 56, 0x23262F, on_name);
  lv_obj_set_pos(E.nameBtn, 40, 90);
  for (int t = 0; t < EV_TYPES; t++) {
    E.chip[t] = ui_button(E.root, ev_type_name(t), 80, 46, 0x23262F, on_type, (void*)(intptr_t)t);
    lv_obj_set_pos(E.chip[t], 40 + t * 83, 156);
    lv_obj_set_style_text_font(lv_obj_get_child(E.chip[t], 0), &lv_font_montserrat_14, 0);
  }
  static const char* rn[2] = {"Every year", "Just once"};
  for (int r = 0; r < 2; r++) {
    E.rep[r] = ui_button(E.root, rn[r], 162, 46, 0x23262F, on_rep, (void*)(intptr_t)r);
    lv_obj_set_pos(E.rep[r], 40 + r * 168, 212);
    lv_obj_set_style_text_font(lv_obj_get_child(E.rep[r], 0), &lv_font_montserrat_16, 0);
  }
  E.schoolBtn = ui_button(E.root, "", 330, 46, 0x3A3F4D, on_school);
  lv_obj_set_pos(E.schoolBtn, 40, 268);
  lv_obj_set_style_text_font(lv_obj_get_child(E.schoolBtn, 0), &lv_font_montserrat_16, 0);

  static char mo_opts[] = "Jan\nFeb\nMar\nApr\nMay\nJun\nJul\nAug\nSep\nOct\nNov\nDec";
  static char ds[120], ys[200];
  ds[0] = ys[0] = 0;
  for (int i = 1, n = 0; i <= 31; i++) n += snprintf(ds + n, sizeof ds - n, i > 1 ? "\n%d" : "%d", i);
  for (int yy = 2024, n = 0; yy <= 2044; yy++) n += snprintf(ys + n, sizeof ys - n, yy > 2024 ? "\n%d" : "%d", yy);
  E.monR = roller(E.root, mo_opts, E.ev.mo - 1, 110, true);
  E.dayR = roller(E.root, ds, E.ev.d - 1, 90, true);
  int yi = (E.ev.year >= 2024 ? E.ev.year : y) - 2024; if (yi < 0) yi = 0; if (yi > 20) yi = 20;
  E.yearR = roller(E.root, ys, yi, 130, false);
  if (idx >= 0) {
    E.delBtn = ui_button(E.root, "Delete", 330, 50, 0x8E2A2A, on_delete);
  }
  lv_obj_t* sp = lv_obj_create(E.root);                    // gives the page room to scroll to the Delete button
  ui_plain(sp); lv_obj_set_size(sp, 4, 4); lv_obj_set_pos(sp, 0, 600);
  refresh();
}
