// Main UI: a tileview with  [Stopwatch/Timer] [Watch face] [Pet] [Settings].
#include "ui.h"
#include "ui_common.h"
#include "art.h"
#include "pet.h"
#include "hw.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static const char* DAYS[]   = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char* MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static lv_obj_t* tv;
static uint8_t userBright = 180;
static lv_timer_t* g_timers[8];
static int g_ntimers = 0;
static lv_timer_t* track(lv_timer_t* t) { if (g_ntimers < 8) g_timers[g_ntimers++] = t; return t; }
void ui_main_teardown() {                     // called before the main screen is thrown away
  for (int i = 0; i < g_ntimers; i++) lv_timer_delete(g_timers[i]);
  g_ntimers = 0;
}

// ======================================================================= WATCH FACE
static const int FD = 340;                      // face diameter
static lv_obj_t *face, *hHand, *mHand, *sHand, *sTail, *digital, *dateLbl, *batLbl, *stepLbl;
static lv_point_precise_t hP[2], mP[2], sP[2], tP[2];
static lv_point_precise_t tickP[60][2];
static PetArt* facePet;
static int lastSec = -1;

static void set_hand(lv_obj_t* line, lv_point_precise_t* p, float deg, float len, float tail = 0) {
  float a = deg * (float)M_PI / 180.0f, cx = FD / 2.0f, cy = FD / 2.0f;
  p[0].x = (int32_t)(cx - tail * sinf(a)); p[0].y = (int32_t)(cy + tail * cosf(a));
  p[1].x = (int32_t)(cx + len * sinf(a));  p[1].y = (int32_t)(cy - len * cosf(a));
  lv_line_set_points(line, p, 2);
}

static lv_obj_t* make_hand(lv_obj_t* parent, lv_point_precise_t* p, int w, uint32_t col) {
  lv_obj_t* l = lv_line_create(parent);
  lv_obj_set_style_line_width(l, w, 0);
  lv_obj_set_style_line_color(l, lv_color_hex(col), 0);
  lv_obj_set_style_line_rounded(l, true, 0);
  p[0].x = p[1].x = FD / 2; p[0].y = p[1].y = FD / 2;
  lv_line_set_points(l, p, 2);
  return l;
}

static void update_watch() {
  WTime t = hw_now();
  if (t.s != lastSec) {
    lastSec = t.s;
    set_hand(hHand, hP, ((t.h % 12) + t.mi / 60.0f) * 30.0f, 82);
    set_hand(mHand, mP, (t.mi + t.s / 60.0f) * 6.0f, 124);
    set_hand(sHand, sP, t.s * 6.0f, 138, 28);
    lv_label_set_text_fmt(digital, "%02d:%02d", t.h, t.mi);
    lv_label_set_text_fmt(dateLbl, "%s  %d %s", DAYS[t.wday % 7], t.d, MONTHS[(t.mo - 1) % 12]);
  }
  int b = hw_battery_pct();
  const char* sym = hw_charging() ? LV_SYMBOL_CHARGE : (b > 75 ? LV_SYMBOL_BATTERY_FULL : b > 50 ? LV_SYMBOL_BATTERY_3
                    : b > 25 ? LV_SYMBOL_BATTERY_2 : b > 10 ? LV_SYMBOL_BATTERY_1 : LV_SYMBOL_BATTERY_EMPTY);
  if (b >= 0) lv_label_set_text_fmt(batLbl, "%s %d%%", sym, b); else lv_label_set_text(batLbl, LV_SYMBOL_USB);
  lv_label_set_text_fmt(stepLbl, "%u steps", (unsigned)hw_steps());
}

static void build_watch(lv_obj_t* tile) {
  batLbl = ui_label(tile, "", &lv_font_montserrat_20, 0xBBBBBB);
  lv_obj_align(batLbl, LV_ALIGN_TOP_LEFT, 20, 14);
  stepLbl = ui_label(tile, "", &lv_font_montserrat_20, 0xBBBBBB);
  lv_obj_align(stepLbl, LV_ALIGN_TOP_RIGHT, -20, 14);

  face = lv_obj_create(tile);
  ui_plain(face);
  lv_obj_set_size(face, FD, FD);
  lv_obj_align(face, LV_ALIGN_TOP_MID, 0, 50);
  lv_obj_set_style_radius(face, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(face, lv_color_hex(0x0D0F14), 0);
  lv_obj_set_style_bg_opa(face, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(face, 3, 0);
  lv_obj_set_style_border_color(face, lv_color_hex(0x2A2F3A), 0);

  for (int i = 0; i < 60; i++) {
    float a = i * 6 * (float)M_PI / 180.0f;
    bool major = i % 5 == 0;
    float r1 = FD / 2.0f - 8, r0 = r1 - (major ? 16 : 6);
    tickP[i][0].x = (int32_t)(FD / 2 + r0 * sinf(a)); tickP[i][0].y = (int32_t)(FD / 2 - r0 * cosf(a));
    tickP[i][1].x = (int32_t)(FD / 2 + r1 * sinf(a)); tickP[i][1].y = (int32_t)(FD / 2 - r1 * cosf(a));
    lv_obj_t* l = lv_line_create(face);
    lv_obj_set_style_line_width(l, major ? 5 : 2, 0);
    lv_obj_set_style_line_color(l, lv_color_hex(major ? 0xFFFFFF : 0x666C78), 0);
    lv_obj_set_style_line_rounded(l, true, 0);
    lv_line_set_points(l, tickP[i], 2);
  }
  static const char* nums[4] = {"12", "3", "6", "9"};
  static const int nx[4] = {0, 118, 0, -118}, ny[4] = {-110, 0, 110, 0};
  for (int i = 0; i < 4; i++) {
    lv_obj_t* n = ui_label(face, nums[i], &lv_font_montserrat_28, 0xE8E8EE);
    lv_obj_align(n, LV_ALIGN_CENTER, nx[i], ny[i]);
  }

  // the pet lives on the watch face, behind the hands
  facePet = art_pet_create(face, pet.type, 0.38f);
  lv_obj_align(facePet->root, LV_ALIGN_CENTER, 0, -66);
  art_set_mood(facePet, pet_mood());
  art_idle_bob(facePet, 3);

  hHand = make_hand(face, hP, 10, 0xFFFFFF);
  mHand = make_hand(face, mP, 6, 0xDDE3F0);
  sHand = make_hand(face, sP, 2, 0xFF4D4D);
  lv_obj_t* hub = lv_obj_create(face);
  ui_plain(hub);
  lv_obj_set_size(hub, 16, 16);
  lv_obj_center(hub);
  lv_obj_set_style_radius(hub, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(hub, lv_color_hex(0xFF4D4D), 0);
  lv_obj_set_style_bg_opa(hub, LV_OPA_COVER, 0);

  digital = ui_label(tile, "", &lv_font_montserrat_48, 0xFFFFFF);
  lv_obj_align(digital, LV_ALIGN_TOP_MID, 0, 398);
  dateLbl = ui_label(tile, "", &lv_font_montserrat_24, 0x9AA3B5);
  lv_obj_align(dateLbl, LV_ALIGN_TOP_MID, 0, 458);
  lastSec = -1;
  update_watch();
}

// ======================================================================= PET
static lv_obj_t *petTile, *bars[4], *nameLbl, *toast;
static PetArt* petArt;
static Mood shownMood = (Mood)99;
static int blinkIn = 3;
static uint32_t lastStepsSeen = 0, lastSave = 0;

static void show_toast(const char* msg) {
  if (toast) lv_obj_delete(toast);
  toast = ui_label(petTile, msg, &lv_font_montserrat_20, 0xFFE27A);
  lv_obj_align(toast, LV_ALIGN_TOP_MID, 0, 108);
  art_float_up(toast, 30, 1400);
  toast = NULL;   // the animation deletes it
}

static void pet_refresh() {
  lv_bar_set_value(bars[0], (int)pet.full,   LV_ANIM_ON);
  lv_bar_set_value(bars[1], (int)pet.happy,  LV_ANIM_ON);
  lv_bar_set_value(bars[2], (int)pet.energy, LV_ANIM_ON);
  lv_bar_set_value(bars[3], (int)pet.clean,  LV_ANIM_ON);
  Mood m = pet_mood();
  if (m != shownMood) {
    shownMood = m;
    art_set_mood(petArt, m);
    if (facePet) art_set_mood(facePet, m);
    lv_obj_set_style_bg_color(petTile, lv_color_hex(m == MOOD_SLEEP ? 0x05071A : 0x000000), 0);
  }
}

static void spawn_hearts(int n) {
  for (int i = 0; i < n; i++) {
    lv_obj_t* h = art_heart(petTile, 30, 0xFF6B8B);
    lv_obj_set_pos(h, 120 + rand() % 160, 200 + rand() % 60);
    art_float_up(h, 90 + rand() % 40, 900 + i * 150);
  }
}

static void spawn_bubbles(int n) {
  for (int i = 0; i < n; i++) {
    int d = 16 + rand() % 22;
    lv_obj_t* b = lv_obj_create(petTile);
    ui_plain(b);
    lv_obj_set_size(b, d, d);
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x7FD8FF), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_30, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0xBFEFFF), 0);
    lv_obj_set_pos(b, 90 + rand() % 220, 190 + rand() % 120);
    art_float_up(b, 110 + rand() % 60, 900 + i * 120);
  }
}

static void spawn_food() {
  lv_obj_t* f = lv_obj_create(petTile);
  ui_plain(f);
  lv_obj_set_size(f, 34, 34);
  lv_obj_set_style_radius(f, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(f, lv_color_hex(0xE53935), 0);
  lv_obj_set_style_bg_opa(f, LV_OPA_COVER, 0);
  lv_obj_set_pos(f, 188, 130);
  art_float_up(f, -110, 600);          // negative = falls toward the pet's mouth
}

static void act_feed(lv_event_t*) {
  if (pet_feed()) { spawn_food(); art_jump(petArt, 20, 2); }
  else { art_wiggle(petArt); show_toast(pet.sleeping ? "Shh, sleeping..." : "Not hungry!"); }
  pet_refresh();
}
static void act_play(lv_event_t*) {
  if (pet_play()) { art_jump(petArt, 46, 3); spawn_hearts(4); }
  else { art_wiggle(petArt); show_toast(pet.sleeping ? "Shh, sleeping..." : "Too tired!"); }
  pet_refresh();
}
static void act_clean(lv_event_t*) { pet_clean(); spawn_bubbles(9); art_wiggle(petArt); pet_refresh(); }
static void act_sleep(lv_event_t*) { pet_toggle_sleep(); pet_refresh(); show_toast(pet.sleeping ? "Good night" : "Good morning!"); }
static void act_pet(lv_event_t*) {
  if (pet.sleeping) return;
  pet.happy = pet.happy > 99 ? 100 : pet.happy + 1;
  art_jump(petArt, 22, 1); spawn_hearts(1); pet_refresh();
}

static void pet_timer(lv_timer_t*) {
  pet_tick(hw_epoch());
  uint32_t st = hw_steps();
  if (st > lastStepsSeen) pet_walk(st - lastStepsSeen);
  lastStepsSeen = st;
  pet_refresh();
  if (--blinkIn <= 0) { art_blink(petArt); if (facePet) art_blink(facePet); blinkIn = 3 + rand() % 4; }
  if (lv_tick_get() - lastSave > 30000) { lastSave = lv_tick_get(); pet_save(); }
}

static void build_pet(lv_obj_t* tile) {
  petTile = tile;
  static const char* names[4] = {"Food", "Fun", "Energy", "Clean"};
  static const uint32_t cols[4] = {0xFF9F43, 0xFF6B8B, 0xFFD43B, 0x4CC9F0};
  for (int i = 0; i < 4; i++) {
    int x = 22 + (i % 2) * 198, y = 12 + (i / 2) * 42;
    lv_obj_t* l = ui_label(tile, names[i], &lv_font_montserrat_14, 0x9AA3B5);
    lv_obj_set_pos(l, x, y);
    bars[i] = lv_bar_create(tile);
    lv_obj_set_size(bars[i], 168, 10);
    lv_obj_set_pos(bars[i], x, y + 19);
    lv_obj_set_style_bg_color(bars[i], lv_color_hex(0x20232B), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bars[i], lv_color_hex(cols[i]), LV_PART_INDICATOR);
    lv_bar_set_range(bars[i], 0, 100);
  }
  char buf[40]; snprintf(buf, sizeof buf, "%s the %s", pet.name, pet_species(pet.type));
  nameLbl = ui_label(tile, buf, &lv_font_montserrat_24, 0xFFFFFF);
  lv_obj_align(nameLbl, LV_ALIGN_TOP_MID, 0, 94);

  lv_obj_t* sh = lv_obj_create(tile);
  ui_plain(sh);
  lv_obj_set_size(sh, 190, 24);
  lv_obj_set_style_radius(sh, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(sh, lv_color_hex(0x17181F), 0);
  lv_obj_set_style_bg_opa(sh, LV_OPA_COVER, 0);
  lv_obj_align(sh, LV_ALIGN_TOP_MID, 0, 384);

  petArt = art_pet_create(tile, pet.type, 1.4f);
  lv_obj_align(petArt->root, LV_ALIGN_TOP_MID, 0, 120);
  lv_obj_add_flag(petArt->root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(petArt->root, LV_OBJ_FLAG_EVENT_BUBBLE);
  lv_obj_add_flag(petArt->root, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(petArt->root, act_pet, LV_EVENT_CLICKED, NULL);
  art_idle_bob(petArt, 7);

  static const char* acts[4] = {"Feed", "Play", "Sleep", "Clean"};
  static lv_event_cb_t cbs[4] = {act_feed, act_play, act_sleep, act_clean};
  static const uint32_t bcol[4] = {0xE07B1F, 0xD6457A, 0x5B5BD6, 0x1E88C7};
  lv_obj_t* row = lv_obj_create(tile);
  ui_plain(row);
  lv_obj_set_size(row, 410, 64);
  lv_obj_align(row, LV_ALIGN_BOTTOM_MID, 0, -10);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  for (int i = 0; i < 4; i++) ui_button(row, acts[i], 88, 60, bcol[i], cbs[i]);

  shownMood = (Mood)99;
  lastStepsSeen = hw_steps();
  pet_refresh();
  track(lv_timer_create(pet_timer, 1000, NULL));
}

// ======================================================================= STOPWATCH / TIMER
static lv_obj_t *swLbl, *swStartLbl, *tmLbl, *tmStartLbl;
static bool swRun = false, tmRun = false;
static uint32_t swAccum = 0, swStart = 0;
static int32_t tmSet = 300000, tmLeft = 300000;   // ms
static uint32_t tmEnd = 0, tmDoneAt = 0;

static uint32_t sw_ms() { return swAccum + (swRun ? lv_tick_get() - swStart : 0); }

static void sw_refresh() {
  uint32_t ms = sw_ms();
  lv_label_set_text_fmt(swLbl, "%02u:%02u.%u", (unsigned)(ms / 60000), (unsigned)(ms / 1000 % 60), (unsigned)(ms / 100 % 10));
}
static void tm_refresh() {
  int32_t ms = tmRun ? (int32_t)(tmEnd - lv_tick_get()) : tmLeft;
  if (ms < 0) ms = 0;
  int s = (ms + 999) / 1000;
  lv_label_set_text_fmt(tmLbl, "%02d:%02d", s / 60, s % 60);
}

static void sw_toggle(lv_event_t*) {
  if (swRun) { swAccum += lv_tick_get() - swStart; swRun = false; }
  else { swStart = lv_tick_get(); swRun = true; }
  lv_label_set_text(swStartLbl, swRun ? "Stop" : "Start");
  sw_refresh();
}
static void sw_reset(lv_event_t*) { swAccum = 0; swStart = lv_tick_get(); sw_refresh(); }

static void tm_toggle(lv_event_t*) {
  if (tmRun) { tmLeft = (int32_t)(tmEnd - lv_tick_get()); tmRun = false; }
  else {
    if (tmLeft <= 0) tmLeft = tmSet;
    tmEnd = lv_tick_get() + tmLeft; tmRun = true; tmDoneAt = 0;
    lv_obj_set_style_text_color(tmLbl, lv_color_hex(0xFFFFFF), 0);
  }
  lv_label_set_text(tmStartLbl, tmRun ? "Pause" : "Start");
  tm_refresh();
}
static void tm_adjust(lv_event_t* e) {
  int delta = (int)(intptr_t)lv_event_get_user_data(e) * 60000;
  tmSet += delta; if (tmSet < 60000) tmSet = 60000; if (tmSet > 99 * 60000) tmSet = 99 * 60000;
  if (!tmRun) tmLeft = tmSet;
  tm_refresh();
}

static void clock_timer(lv_timer_t*) {
  if (swRun) sw_refresh();
  if (tmRun) {
    if ((int32_t)(tmEnd - lv_tick_get()) <= 0) {
      tmRun = false; tmLeft = 0; tmDoneAt = lv_tick_get();
      lv_label_set_text(tmStartLbl, "Start");
    }
    tm_refresh();
  }
  if (tmDoneAt) {                                   // "time's up": flash for 10 s and keep screen awake
    lv_display_trigger_activity(NULL);
    bool on = ((lv_tick_get() - tmDoneAt) / 400) % 2 == 0;
    lv_obj_set_style_text_color(tmLbl, lv_color_hex(on ? 0xFF4D4D : 0xFFFFFF), 0);
    if (lv_tick_get() - tmDoneAt > 10000) { tmDoneAt = 0; lv_obj_set_style_text_color(tmLbl, lv_color_hex(0xFFFFFF), 0); }
  }
}

static void build_tools(lv_obj_t* tile) {
  lv_obj_t* t1 = ui_label(tile, "Stopwatch", &lv_font_montserrat_20, 0x9AA3B5);
  lv_obj_align(t1, LV_ALIGN_TOP_MID, 0, 24);
  swLbl = ui_label(tile, "", &lv_font_montserrat_48, 0xFFFFFF);
  lv_obj_align(swLbl, LV_ALIGN_TOP_MID, 0, 60);
  lv_obj_t* b = ui_button(tile, "Start", 160, 60, 0x2E9E5B, sw_toggle);
  lv_obj_align(b, LV_ALIGN_TOP_MID, -90, 140);
  swStartLbl = lv_obj_get_child(b, 0);
  lv_obj_t* r = ui_button(tile, "Reset", 160, 60, 0x555B6B, sw_reset);
  lv_obj_align(r, LV_ALIGN_TOP_MID, 90, 140);

  lv_obj_t* line = lv_obj_create(tile);
  ui_plain(line);
  lv_obj_set_size(line, 340, 2);
  lv_obj_set_style_bg_color(line, lv_color_hex(0x2A2F3A), 0);
  lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
  lv_obj_align(line, LV_ALIGN_TOP_MID, 0, 236);

  lv_obj_t* t2 = ui_label(tile, "Timer", &lv_font_montserrat_20, 0x9AA3B5);
  lv_obj_align(t2, LV_ALIGN_TOP_MID, 0, 262);
  tmLbl = ui_label(tile, "", &lv_font_montserrat_48, 0xFFFFFF);
  lv_obj_align(tmLbl, LV_ALIGN_TOP_MID, 0, 298);
  lv_obj_t* m = ui_button(tile, "-1m", 100, 56, 0x555B6B, tm_adjust, (void*)(intptr_t)-1);
  lv_obj_align(m, LV_ALIGN_TOP_MID, -130, 380);
  lv_obj_t* p = ui_button(tile, "+1m", 100, 56, 0x555B6B, tm_adjust, (void*)(intptr_t)1);
  lv_obj_align(p, LV_ALIGN_TOP_MID, 130, 380);
  lv_obj_t* s = ui_button(tile, "Start", 130, 56, 0x2E9E5B, tm_toggle);
  lv_obj_align(s, LV_ALIGN_TOP_MID, 0, 380);
  tmStartLbl = lv_obj_get_child(s, 0);
  sw_refresh(); tm_refresh();
  track(lv_timer_create(clock_timer, 100, NULL));
}

// ======================================================================= SETTINGS
static lv_obj_t *hourRoller, *minRoller, *newPetBtn, *newPetLbl;
static uint32_t armedAt = 0;

static void on_bright(lv_event_t* e) {
  userBright = (uint8_t)lv_slider_get_value((lv_obj_t*)lv_event_get_target(e));
  hw_brightness(userBright);
  hw_store_write("bright", &userBright, 1);
}
static void on_set_time(lv_event_t*) {
  WTime t = hw_now();
  hw_set_time(t.y, t.mo, t.d, (int)lv_roller_get_selected(hourRoller), (int)lv_roller_get_selected(minRoller), 0);
  lastSec = -1; update_watch();
  lv_tileview_set_tile_by_index(tv, 1, 0, LV_ANIM_ON);
}
static void on_new_pet(lv_event_t*) {
  if (armedAt && lv_tick_get() - armedAt < 3000) { armedAt = 0; pet_release(); ui_show_picker(); return; }
  armedAt = lv_tick_get();
  lv_label_set_text(newPetLbl, "Tap again to confirm");
}
static void settings_timer(lv_timer_t*) {
  if (armedAt && lv_tick_get() - armedAt >= 3000) { armedAt = 0; lv_label_set_text(newPetLbl, "Get a new present"); }
}

static void build_settings(lv_obj_t* tile) {
  lv_obj_t* t = ui_label(tile, "Settings", &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 20);

  lv_obj_t* bl = ui_label(tile, "Brightness", &lv_font_montserrat_18, 0x9AA3B5);
  lv_obj_align(bl, LV_ALIGN_TOP_LEFT, 40, 78);
  lv_obj_t* sl = lv_slider_create(tile);
  lv_obj_set_size(sl, 330, 14);
  lv_obj_align(sl, LV_ALIGN_TOP_MID, 0, 116);
  lv_slider_set_range(sl, 20, 255);
  lv_slider_set_value(sl, userBright, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(sl, lv_color_hex(0xFFD43B), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sl, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
  lv_obj_set_style_pad_all(sl, 8, LV_PART_KNOB);
  lv_obj_add_event_cb(sl, on_bright, LV_EVENT_VALUE_CHANGED, NULL);

  lv_obj_t* tl = ui_label(tile, "Set time", &lv_font_montserrat_18, 0x9AA3B5);
  lv_obj_align(tl, LV_ALIGN_TOP_LEFT, 40, 164);
  char hs[200] = {0}, ms[400] = {0};
  for (int i = 0, p = 0; i < 24; i++) p += snprintf(hs + p, sizeof hs - p, i ? "\n%02d" : "%02d", i);
  for (int i = 0, p = 0; i < 60; i++) p += snprintf(ms + p, sizeof ms - p, i ? "\n%02d" : "%02d", i);
  WTime now = hw_now();
  hourRoller = lv_roller_create(tile);
  lv_roller_set_options(hourRoller, hs, LV_ROLLER_MODE_INFINITE);
  minRoller = lv_roller_create(tile);
  lv_roller_set_options(minRoller, ms, LV_ROLLER_MODE_INFINITE);
  lv_obj_t* rs[2] = {hourRoller, minRoller};
  for (int i = 0; i < 2; i++) {
    lv_roller_set_visible_row_count(rs[i], 3);
    lv_obj_set_width(rs[i], 100);
    lv_obj_set_style_text_font(rs[i], &lv_font_montserrat_28, 0);
    lv_obj_set_style_bg_color(rs[i], lv_color_hex(0x15171D), 0);
    lv_obj_set_style_text_color(rs[i], lv_color_hex(0x777D8C), 0);
    lv_obj_set_style_text_color(rs[i], lv_color_hex(0xFFFFFF), LV_PART_SELECTED);
    lv_obj_set_style_bg_color(rs[i], lv_color_hex(0x2B3040), LV_PART_SELECTED);
    lv_obj_set_style_border_width(rs[i], 0, 0);
  }
  lv_roller_set_selected(hourRoller, now.h, LV_ANIM_OFF);
  lv_roller_set_selected(minRoller, now.mi, LV_ANIM_OFF);
  lv_obj_align(hourRoller, LV_ALIGN_TOP_LEFT, 40, 198);
  lv_obj_align(minRoller, LV_ALIGN_TOP_LEFT, 150, 198);
  ui_button(tile, "Apply", 100, 60, 0x2E9E5B, on_set_time);
  lv_obj_align(lv_obj_get_child(tile, -1), LV_ALIGN_TOP_LEFT, 266, 218);

  newPetBtn = ui_button(tile, "", 330, 58, 0x8E2A2A, on_new_pet);
  newPetLbl = lv_obj_get_child(newPetBtn, 0);
  lv_label_set_text(newPetLbl, "Get a new present");
  lv_obj_align(newPetBtn, LV_ALIGN_BOTTOM_MID, 0, -24);
  lv_obj_t* note = ui_label(tile, "Your current pet will go home.", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(note, LV_ALIGN_BOTTOM_MID, 0, -88);
  track(lv_timer_create(settings_timer, 500, NULL));
}

// ======================================================================= glue
static void screen_timer(lv_timer_t*) {
  update_watch();
  // dim, then go to a very dim always-on face
  uint32_t idle = lv_display_get_inactive_time(NULL) / 1000;
  static int level = -1;
  int want = idle < 15 ? userBright : (idle < 45 ? (userBright / 4 > 12 ? userBright / 4 : 12) : 6);
  if (want != level) { level = want; hw_brightness((uint8_t)want); }
}

void ui_show_main() {
  hw_store_read("bright", &userBright, 1);
  hw_brightness(userBright);
  lv_obj_t* old = lv_screen_active();
  lv_obj_t* scr = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  tv = lv_tileview_create(scr);
  lv_obj_set_style_bg_color(tv, lv_color_hex(0x000000), 0);
  lv_obj_set_scrollbar_mode(tv, LV_SCROLLBAR_MODE_OFF);
  lv_obj_t* t0 = lv_tileview_add_tile(tv, 0, 0, LV_DIR_RIGHT);
  lv_obj_t* t1 = lv_tileview_add_tile(tv, 1, 0, (lv_dir_t)(LV_DIR_LEFT | LV_DIR_RIGHT));
  lv_obj_t* t2 = lv_tileview_add_tile(tv, 2, 0, (lv_dir_t)(LV_DIR_LEFT | LV_DIR_RIGHT));
  lv_obj_t* t3 = lv_tileview_add_tile(tv, 3, 0, LV_DIR_LEFT);
  lv_obj_t* tiles[4] = {t0, t1, t2, t3};
  for (int i = 0; i < 4; i++) {
    lv_obj_set_scrollbar_mode(tiles[i], LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_bg_color(tiles[i], lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(tiles[i], LV_OPA_COVER, 0);
  }
  build_tools(t0);
  build_watch(t1);
  build_pet(t2);
  build_settings(t3);
  lv_tileview_set_tile_by_index(tv, 1, 0, LV_ANIM_OFF);
  track(lv_timer_create(screen_timer, 250, NULL));
  lv_screen_load_anim(scr, LV_SCR_LOAD_ANIM_FADE_ON, 300, 0, old != NULL && old != scr);
}

void ui_start() {
  if (pet.adopted) ui_show_main(); else ui_show_picker();
}
