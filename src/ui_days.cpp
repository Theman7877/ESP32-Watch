// "Days Until": a screen between the stopwatch and the calendar that counts down to the things you picked:
// Thanksgiving, Christmas, Valentine's Day, the 4th of July, your own birthday and family birthdays.
// The gear icon opens the picker; family birthdays have their own menu (add / edit / delete).
#include "ui.h"
#include "ui_common.h"
#include "hw.h"
#include "pet.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------- data
struct Fam { char name[13]; uint8_t mo, d; };
struct DaysCfg { uint8_t version, flags, myMo, myD, nFam; Fam fam[10]; };
enum { F_THANKS = 1, F_XMAS = 2, F_VAL = 4, F_JULY = 8, F_MINE = 16, F_FAM = 32 };
static DaysCfg cfg;
static bool loaded = false;

static void cfg_load() {
  if (loaded) return;
  loaded = true;
  DaysCfg c;
  if (hw_store_read("days", &c, sizeof c) && c.version == 1 && c.nFam <= 10) { cfg = c; return; }
  memset(&cfg, 0, sizeof cfg);
  cfg.version = 1; cfg.flags = F_THANKS | F_XMAS | F_VAL | F_JULY | F_FAM;
}
static void cfg_save() { hw_store_write("days", &cfg, sizeof cfg); }

// ---------------------------------------------------------------- date maths
static long dfc(int y, int m, int d) {                      // days since 1970-01-01
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  long yoe = y - era * 400;
  long doy = (153L * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
static bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
static int wday_of(long dn) { return (int)((((dn + 4) % 7) + 7) % 7); }     // 0 = Sunday
static int dim(int y, int m) { static const int t[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; return m == 2 && leap(y) ? 29 : t[m - 1]; }

static long today_dn(WTime* t) { *t = hw_now(); return dfc(t->y, t->mo, t->d); }

static int until_fixed(int mo, int d, const WTime& t, long today) {
  for (int yr = t.y; yr <= t.y + 1; yr++) {
    int dd = (mo == 2 && d == 29 && !leap(yr)) ? 28 : d;
    long c = dfc(yr, mo, dd) - today;
    if (c >= 0) return (int)c;
  }
  return 0;
}
static int until_thanksgiving(const WTime& t, long today) {   // 4th Thursday of November
  for (int yr = t.y; yr <= t.y + 1; yr++) {
    int wd = wday_of(dfc(yr, 11, 1));
    int day = 1 + ((4 - wd + 7) % 7) + 21;
    long c = dfc(yr, 11, day) - today;
    if (c >= 0) return (int)c;
  }
  return 0;
}

// ---------------------------------------------------------------- the main list
struct Item { char name[24]; int days; uint32_t col; };
static const char* MON[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static lv_obj_t *tileRef, *page, *listBox;
static void (*backFn)();
static long shownDn = -1;
static void rebuild();

static int collect(Item* out, int max) {
  WTime t; long today = today_dn(&t);
  int n = 0;
  auto add = [&](const char* name, int days, uint32_t col) {
    if (n < max) { snprintf(out[n].name, sizeof out[n].name, "%s", name); out[n].days = days; out[n].col = col; n++; }
  };
  if (cfg.flags & F_THANKS) add("Thanksgiving", until_thanksgiving(t, today), 0xE08A2E);
  if (cfg.flags & F_XMAS)   add("Christmas", until_fixed(12, 25, t, today), 0xD94A4A);
  if (cfg.flags & F_VAL)    add("Valentine's Day", until_fixed(2, 14, t, today), 0xFF6B8E);
  if (cfg.flags & F_JULY)   add("4th of July", until_fixed(7, 4, t, today), 0x4D8DFF);
  if ((cfg.flags & F_MINE) && cfg.myMo) add("My Birthday", until_fixed(cfg.myMo, cfg.myD, t, today), 0xFFD43B);
  if (cfg.flags & F_FAM) for (int i = 0; i < cfg.nFam; i++) {
    char b[24]; snprintf(b, sizeof b, "%s", cfg.fam[i].name);
    add(b, until_fixed(cfg.fam[i].mo, cfg.fam[i].d, t, today), 0x9B7BFF);
  }
  for (int i = 1; i < n; i++) { Item k = out[i]; int j = i - 1; while (j >= 0 && out[j].days > k.days) { out[j + 1] = out[j]; j--; } out[j + 1] = k; }
  return n;
}

static void on_gear(lv_event_t*);

static void rebuild() {
  lv_obj_clean(tileRef);
  page = NULL; backFn = NULL;
  WTime t; shownDn = today_dn(&t);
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

  static Item items[20];
  int n = collect(items, 20);
  if (!n) {
    lv_obj_t* e = ui_label(tileRef, "Nothing picked yet.\nTap the gear to choose.", &lv_font_montserrat_20, 0x8A91A0);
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
    lv_obj_t* nm = ui_label(c, items[i].name, strlen(items[i].name) > 13 ? &lv_font_montserrat_20 : &lv_font_montserrat_22, 0xFFFFFF);
    lv_obj_align(nm, LV_ALIGN_LEFT_MID, 32, 0);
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
  WTime t; if (today_dn(&t) != shownDn) rebuild();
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

// ---------------------------------------------------------------- date picker (month + day)
static lv_obj_t *monR, *dayR;
static void (*pickSave)(int mo, int d);
static void on_pick_save(lv_event_t*) {
  int mo = (int)lv_roller_get_selected(monR) + 1, d = (int)lv_roller_get_selected(dayR) + 1;
  int mx = dim(2024, mo);                                  // 2024: allows Feb 29 birthdays
  if (d > mx) d = mx;
  if (pickSave) pickSave(mo, d);
  on_back(NULL);
}
static void date_rollers(lv_obj_t* p, int mo, int d, int y) {
  static char ds[120];
  ds[0] = 0;
  for (int i = 1, n = 0; i <= 31; i++) n += snprintf(ds + n, sizeof ds - n, i > 1 ? "\n%d" : "%d", i);
  static char mo_opts[] = "Jan\nFeb\nMar\nApr\nMay\nJun\nJul\nAug\nSep\nOct\nNov\nDec";
  monR = roller(page, mo_opts, mo - 1, 130, true);
  dayR = roller(page, ds, d - 1, 110, true);
  lv_obj_align(monR, LV_ALIGN_TOP_MID, -80, y);
  lv_obj_align(dayR, LV_ALIGN_TOP_MID, 80, y);
  (void)p;
}

// ---------------------------------------------------------------- my birthday
static void mine_save(int mo, int d) { cfg.myMo = (uint8_t)mo; cfg.myD = (uint8_t)d; cfg.flags |= F_MINE; cfg_save(); }
static void page_config();
static void page_mydate() {
  lv_obj_t* p = open_page("My Birthday"); backFn = page_config;
  WTime t = hw_now();
  date_rollers(p, cfg.myMo ? cfg.myMo : t.mo, cfg.myMo ? cfg.myD : t.d, 112);
  pickSave = mine_save;
  lv_obj_t* s = ui_button(p, "Save", 260, 60, 0x2E9E5B, on_pick_save);
  lv_obj_align(s, LV_ALIGN_TOP_MID, 0, 300);
}

// ---------------------------------------------------------------- family birthdays
static int editIdx = -1;
static char draftName[13];
static lv_obj_t *nameBtn, *saveBtn;
static void page_family();
static void refresh_name_btn() {
  lv_label_set_text(lv_obj_get_child(nameBtn, 0), draftName[0] ? draftName : "Tap to enter a name");
  lv_obj_set_style_text_color(lv_obj_get_child(nameBtn, 0), lv_color_hex(draftName[0] ? 0xFFD43B : 0x9AA3B5), 0);
  lv_obj_set_style_bg_color(saveBtn, lv_color_hex(draftName[0] ? 0x2E9E5B : 0x3A3F4D), 0);
}
static void name_done(const char* n) {
  if (n) { snprintf(draftName, sizeof draftName, "%s", n); }
  refresh_name_btn();
}
static void on_name_btn(lv_event_t*) { ui_name_editor(page, "Whose birthday?", PET_COUNT, draftName, name_done); }
static void fam_save(int mo, int d) {
  if (!draftName[0]) return;
  if (editIdx >= 0) { snprintf(cfg.fam[editIdx].name, sizeof cfg.fam[editIdx].name, "%s", draftName); cfg.fam[editIdx].mo = (uint8_t)mo; cfg.fam[editIdx].d = (uint8_t)d; }
  else if (cfg.nFam < 10) { Fam& f = cfg.fam[cfg.nFam++]; snprintf(f.name, sizeof f.name, "%s", draftName); f.mo = (uint8_t)mo; f.d = (uint8_t)d; }
  cfg.flags |= F_FAM;
  cfg_save();
}
static void on_fam_save(lv_event_t* e) { if (draftName[0]) on_pick_save(e); }
static uint32_t delArmed;
static void on_fam_delete(lv_event_t* e) {
  lv_obj_t* b = (lv_obj_t*)lv_event_get_target(e);
  if (!delArmed || lv_tick_get() - delArmed > 3000) {
    delArmed = lv_tick_get();
    lv_label_set_text(lv_obj_get_child(b, 0), "Tap again to delete");
    return;
  }
  delArmed = 0;
  for (int i = editIdx; i < cfg.nFam - 1; i++) cfg.fam[i] = cfg.fam[i + 1];
  cfg.nFam--;
  cfg_save();
  on_back(NULL);
}
static void page_fam_edit(int idx) {
  editIdx = idx;
  lv_obj_t* p = open_page(idx >= 0 ? "Edit" : "Add birthday"); backFn = page_family;
  snprintf(draftName, sizeof draftName, "%s", idx >= 0 ? cfg.fam[idx].name : "");
  WTime t = hw_now();
  nameBtn = ui_button(p, "", 330, 56, 0x23262F, on_name_btn);
  lv_obj_align(nameBtn, LV_ALIGN_TOP_MID, 0, 92);
  date_rollers(p, idx >= 0 ? cfg.fam[idx].mo : t.mo, idx >= 0 ? cfg.fam[idx].d : t.d, 166);
  pickSave = fam_save;
  saveBtn = ui_button(p, "Save", 330, 56, 0x2E9E5B, on_fam_save);
  lv_obj_align(saveBtn, LV_ALIGN_TOP_MID, 0, 300);
  if (idx >= 0) {
    delArmed = 0;
    lv_obj_t* d = ui_button(p, "Delete", 330, 50, 0x8E2A2A, on_fam_delete);
    lv_obj_align(d, LV_ALIGN_TOP_MID, 0, 366);
  }
  refresh_name_btn();
}
static void on_fam_row(lv_event_t* e) { page_fam_edit((int)(intptr_t)lv_event_get_user_data(e)); }
static void on_fam_add(lv_event_t*) { if (cfg.nFam < 10) page_fam_edit(-1); }
static void page_family() {
  lv_obj_t* p = open_page("Family"); backFn = page_config;
  lv_obj_t* box = lv_obj_create(p);
  lv_obj_remove_style_all(box);
  lv_obj_set_size(box, 370, 366);
  lv_obj_set_pos(box, 20, 84);
  lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(box, 8, 0);
  lv_obj_set_scroll_dir(box, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_OFF);
  lv_obj_add_flag(box, LV_OBJ_FLAG_GESTURE_BUBBLE);
  for (int i = 0; i < cfg.nFam; i++) {
    lv_obj_t* r = lv_obj_create(box);
    ui_plain(r);
    lv_obj_set_size(r, 370, 58);
    lv_obj_set_style_radius(r, 16, 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(0x15171D), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(0x2B3040), LV_STATE_PRESSED);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(r, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(r, on_fam_row, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    lv_obj_t* n = ui_label(r, cfg.fam[i].name, &lv_font_montserrat_22, 0xFFFFFF);
    lv_obj_align(n, LV_ALIGN_LEFT_MID, 18, 0);
    char b[16]; snprintf(b, sizeof b, "%d %s", cfg.fam[i].d, MON[(cfg.fam[i].mo - 1) % 12]);
    lv_obj_t* v = ui_label(r, b, &lv_font_montserrat_18, 0x9AA3B5);
    lv_obj_align(v, LV_ALIGN_RIGHT_MID, -44, 0);
    lv_obj_t* ch = ui_label(r, LV_SYMBOL_RIGHT, &lv_font_montserrat_18, 0x6F7686);
    lv_obj_align(ch, LV_ALIGN_RIGHT_MID, -14, 0);
  }
  if (cfg.nFam < 10) {
    lv_obj_t* a = ui_button(box, "+  Add birthday", 370, 56, 0x2E5CB8, on_fam_add);
    (void)a;
  } else {
    ui_label(box, "That's the maximum (10).", &lv_font_montserrat_14, 0x8A91A0);
  }
}

// ---------------------------------------------------------------- the picker ("what do you want to see?")
typedef void (*PageFn)();
static void on_cfg_switch(lv_event_t* e) {
  int bit = (int)(intptr_t)lv_event_get_user_data(e);
  bool on = lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED);
  if (on) cfg.flags |= bit; else cfg.flags &= ~bit;
  cfg_save();
  if (on && bit == F_MINE && !cfg.myMo) page_mydate();     // needs a date first
}
static void on_cfg_row(lv_event_t* e) { ((PageFn)lv_event_get_user_data(e))(); }
static void cfg_row(lv_obj_t* p, int y, const char* name, const char* value, int bit, PageFn open) {
  lv_obj_t* r = lv_obj_create(p);
  ui_plain(r);
  lv_obj_set_size(r, 370, 56);
  lv_obj_set_pos(r, 20, y);
  lv_obj_set_style_radius(r, 18, 0);
  lv_obj_set_style_bg_color(r, lv_color_hex(0x15171D), 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
  lv_obj_add_flag(r, LV_OBJ_FLAG_GESTURE_BUBBLE);
  if (open) {
    lv_obj_set_style_bg_color(r, lv_color_hex(0x2B3040), LV_STATE_PRESSED);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r, on_cfg_row, LV_EVENT_CLICKED, (void*)open);
  }
  lv_obj_t* n = ui_label(r, name, &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_align(n, LV_ALIGN_LEFT_MID, 16, 0);
  if (value) {
    lv_obj_t* v = ui_label(r, value, &lv_font_montserrat_16, 0x9AA3B5);
    lv_obj_align(v, LV_ALIGN_RIGHT_MID, -86, 0);
  }
  lv_obj_t* sw = lv_switch_create(r);
  lv_obj_set_size(sw, 56, 30);
  lv_obj_align(sw, LV_ALIGN_RIGHT_MID, -14, 0);
  lv_obj_set_style_bg_color(sw, lv_color_hex(0x3A3F4D), 0);
  lv_obj_set_style_bg_color(sw, lv_color_hex(0x2E9E5B), (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
  if (cfg.flags & bit) lv_obj_add_state(sw, LV_STATE_CHECKED);
  lv_obj_add_flag(sw, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(sw, on_cfg_switch, LV_EVENT_VALUE_CHANGED, (void*)(intptr_t)bit);
}
static void page_config() {
  lv_obj_t* p = open_page("Show");
  char mine[16] = "Set date", fam[16];
  if (cfg.myMo) snprintf(mine, sizeof mine, "%d %s", cfg.myD, MON[(cfg.myMo - 1) % 12]);
  snprintf(fam, sizeof fam, "%d added", cfg.nFam);
  cfg_row(p, 84,  "Thanksgiving",     NULL, F_THANKS, NULL);
  cfg_row(p, 146, "Christmas",        NULL, F_XMAS, NULL);
  cfg_row(p, 208, "Valentine's Day",  NULL, F_VAL, NULL);
  cfg_row(p, 270, "4th of July",      NULL, F_JULY, NULL);
  cfg_row(p, 332, "My Birthday",      mine, F_MINE, page_mydate);
  cfg_row(p, 394, "Family Birthdays", fam,  F_FAM, page_family);
}
static void on_gear(lv_event_t*) { page_config(); }
void ui_days_config() { if (tileRef) page_config(); }
void ui_days_reset() { if (tileRef) rebuild(); }                 // close any open page, show the list

void ui_build_days(lv_obj_t* tile) {
  cfg_load();
  tileRef = tile; page = NULL; backFn = NULL; shownDn = -1;
  rebuild();
}
