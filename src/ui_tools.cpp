// Stopwatch and countdown timer tile.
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

static uint32_t alarmAt;
static void clock_timer(lv_timer_t*) {
  if (swRun) sw_refresh();
  if (tmRun) {
    if ((int32_t)(tmEnd - lv_tick_get()) <= 0) {
      tmRun = false; tmLeft = 0; tmDoneAt = lv_tick_get(); alarmAt = tmDoneAt; snd_play(SND_ALARM);
      lv_label_set_text(tmStartLbl, "Start");
    }
    tm_refresh();
  }
  if (tmDoneAt && lv_tick_get() - alarmAt > 5000 && lv_tick_get() - tmDoneAt < 9000) { alarmAt = lv_tick_get(); snd_play(SND_ALARM); }
  if (tmDoneAt) {                                   // "time's up": flash for 10 s and keep screen awake
    lv_display_trigger_activity(NULL);
    bool on = ((lv_tick_get() - tmDoneAt) / 400) % 2 == 0;
    lv_obj_set_style_text_color(tmLbl, lv_color_hex(on ? 0xFF4D4D : 0xFFFFFF), 0);
    if (lv_tick_get() - tmDoneAt > 10000) { tmDoneAt = 0; lv_obj_set_style_text_color(tmLbl, lv_color_hex(0xFFFFFF), 0); }
  }
}

void tools_build(lv_obj_t* tile) {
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
  lv_obj_t* m = ui_button(tile, "-1m", 92, 56, 0x555B6B, tm_adjust, (void*)(intptr_t)-1);
  lv_obj_align(m, LV_ALIGN_TOP_MID, -118, 376);
  lv_obj_t* p = ui_button(tile, "+1m", 92, 56, 0x555B6B, tm_adjust, (void*)(intptr_t)1);
  lv_obj_align(p, LV_ALIGN_TOP_MID, 118, 376);
  lv_obj_t* s = ui_button(tile, "Start", 124, 56, 0x2E9E5B, tm_toggle);
  lv_obj_align(s, LV_ALIGN_TOP_MID, 0, 376);
  tmStartLbl = lv_obj_get_child(s, 0);
  sw_refresh(); tm_refresh();
  ui_track(lv_timer_create(clock_timer, 100, NULL));
}

