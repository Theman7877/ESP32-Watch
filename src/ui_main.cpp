// Main UI glue: the tileview of six tiles [Stopwatch/Timer] [Days Until] [Calendar] [Watch face] [Pet] [Settings],
// screen dimming/off, brightness, the side buttons and swipe/BOOT "back". The tiles live in ui_tools / ui_watch / ui_pet.
#include "ui.h"
#include "ui_common.h"
#include "ui_internal.h"
#include "art.h"
#include "pet.h"
#include "sound.h"
#include "hw.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static lv_obj_t* tv;
static uint8_t userBright = 180;
static lv_timer_t* g_timers[8];
static int g_ntimers = 0;
lv_timer_t* ui_track(lv_timer_t* t) { if (g_ntimers < 8) g_timers[g_ntimers++] = t; return t; }
void ui_main_teardown() {                     // called before the main screen is thrown away
  for (int i = 0; i < g_ntimers; i++) lv_timer_delete(g_timers[i]);
  g_ntimers = 0;
}


void ui_goto_tile(int tile) {
  lv_display_trigger_activity(NULL);
  if (tv) lv_tileview_set_tile_by_index(tv, tile, 0, LV_ANIM_ON);
}
void ui_goto_days() {                                      // used by Settings > Days Until > "Take me there"
  ui_days_reset();                                         // never land on a half-open config page
  ui_goto_tile(TILE_DAYS);
}

uint8_t ui_brightness() { return userBright; }
void ui_set_brightness(uint8_t v) {
  userBright = v;
  hw_brightness(v);
  hw_store_write("bright", &userBright, 1);
}

static bool screenOff = false;                 // PWR button
static uint32_t offAt = 0;
static const uint32_t AUTO_OFF_S = 60;         // idle this long -> screen off
static lv_obj_t* shield;                       // invisible full-screen cover while off: the first touch only wakes the watch
static void shield_show(bool on) {
  if (!shield) {
    shield = lv_obj_create(lv_layer_top());
    ui_plain(shield);
    lv_obj_set_size(shield, 410, 502);
    lv_obj_add_flag(shield, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(shield, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(shield, LV_OBJ_FLAG_HIDDEN);
  }
  if (on) lv_obj_remove_flag(shield, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(shield, LV_OBJ_FLAG_HIDDEN);
}
static void screen_timer(lv_timer_t*) {
  watch_update();
  static int level = -1;
  uint8_t btn = hw_buttons();
  if (btn & HW_BTN_PWR) {                                  // PWR short press: screen off / on
    screenOff = !screenOff; offAt = lv_tick_get();
    if (!screenOff) lv_display_trigger_activity(NULL);
  }
  if (btn & HW_BTN_BOOT) {                                 // BOOT press: wake, or jump to the pet
    bool wasOff = screenOff;
    screenOff = false;
    lv_display_trigger_activity(NULL);
    if (!wasOff && !ui_back() && !pet_tile_busy()) ui_goto_tile(TILE_PET);
  }
  if (screenOff && lv_display_get_inactive_time(NULL) < lv_tick_elaps(offAt)) screenOff = false;   // a touch or an alert wakes it
  // dim, then go to a very dim always-on face
  uint32_t idle = lv_display_get_inactive_time(NULL) / 1000;
  bool off = screenOff || idle >= AUTO_OFF_S;
  int want = off ? 0 : (idle < 15 ? userBright : (idle < 45 ? (userBright / 4 > 12 ? userBright / 4 : 12) : 6));
  if (want != level) { level = want; hw_brightness((uint8_t)want); shield_show(off); }
  hw_power(off ? HW_POWER_OFF : (idle >= 15 ? HW_POWER_IDLE : HW_POWER_ACTIVE));
}

void ui_show_main() {
  hw_store_read("bright", &userBright, 1);
  watch_load_style();
  hw_brightness(userBright);
  lv_obj_t* old = lv_screen_active();
  lv_obj_t* scr = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  tv = lv_tileview_create(scr);
  lv_obj_set_style_bg_color(tv, lv_color_hex(0x000000), 0);
  lv_obj_set_scrollbar_mode(tv, LV_SCROLLBAR_MODE_OFF);
  lv_obj_t* tiles[TILE_COUNT];
  for (int i = 0; i < TILE_COUNT; i++) {
    lv_dir_t dir = (lv_dir_t)((i > 0 ? LV_DIR_LEFT : 0) | (i < TILE_COUNT - 1 ? LV_DIR_RIGHT : 0));
    tiles[i] = lv_tileview_add_tile(tv, i, 0, dir);
    lv_obj_set_scrollbar_mode(tiles[i], LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_bg_color(tiles[i], lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(tiles[i], LV_OPA_COVER, 0);
  }
  tools_build(tiles[TILE_TOOLS]);
  ui_build_days(tiles[TILE_DAYS]);
  ui_build_calendar(tiles[TILE_CAL]);
  watch_build(tiles[TILE_WATCH]);
  pet_tile_build(tiles[TILE_PET]);
  ui_build_settings(tiles[TILE_SET]);
  pet_tile_reset();
  ui_track(lv_timer_create(pet_tile_timer, 1000, NULL));
  pet_tile_intro();
  lv_tileview_set_tile_by_index(tv, TILE_WATCH, 0, LV_ANIM_OFF);
  ui_track(lv_timer_create(screen_timer, 250, NULL));
  lv_screen_load_anim(scr, LV_SCR_LOAD_ANIM_FADE_ON, 300, 0, old != NULL && old != scr);
}

// ---- back navigation: a small stack of (overlay object, handler); the newest live one wins
static struct { lv_obj_t* o; void (*fn)(void); } backStack[8];
void ui_back_register(lv_obj_t* page, void (*fn)(void)) {
  lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
  int n = 0;
  for (int i = 0; i < 8; i++) if (backStack[i].o && lv_obj_is_valid(backStack[i].o) && backStack[i].o != page) backStack[n++] = backStack[i];
  if (n >= 8) n = 7;
  backStack[n].o = page; backStack[n].fn = fn;
  for (int i = n + 1; i < 8; i++) backStack[i].o = NULL;
}
bool ui_back() {
  for (int i = 7; i >= 0; i--) {
    if (!backStack[i].o) continue;
    if (!lv_obj_is_valid(backStack[i].o)) { backStack[i].o = NULL; continue; }
    void (*f)(void) = backStack[i].fn;
    backStack[i].o = NULL;
    f();
    return true;
  }
  return false;
}
static lv_point_t swipeFrom; static uint32_t swipeAt; static bool swipeOk;
static void on_indev(lv_event_t* e) {
  lv_indev_t* in = (lv_indev_t*)lv_event_get_target(e);
  lv_point_t p; lv_indev_get_point(in, &p);
  if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
    hw_power(HW_POWER_ACTIVE);                           // a touch: back to full speed right away
    swipeFrom = p; swipeAt = lv_tick_get();
    lv_obj_t* o = lv_indev_get_active_obj();
    const lv_obj_class_t* c = o ? lv_obj_get_class(o) : NULL;
    swipeOk = p.x < 150 && !(c == &lv_slider_class || c == &lv_roller_class || c == &lv_keyboard_class || c == &lv_textarea_class);
  } else if (swipeOk) {                                  // released: a quick, mostly horizontal drag to the right
    swipeOk = false;
    int dx = p.x - swipeFrom.x, dy = p.y - swipeFrom.y;
    if (dy < 0) dy = -dy;
    if (dx > 90 && dy < dx / 2 && lv_tick_get() - swipeAt < 700) ui_back();
  }
}

void ui_start() {
  static bool hooked = false;
  if (!hooked) {
    hooked = true;
    lv_indev_t* in = lv_indev_get_next(NULL);
    if (in) { lv_indev_add_event_cb(in, on_indev, LV_EVENT_PRESSED, NULL); lv_indev_add_event_cb(in, on_indev, LV_EVENT_RELEASED, NULL); }
  }
  if (pet.stage != STAGE_NONE) ui_show_main(); else ui_show_picker();
}
