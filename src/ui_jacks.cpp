// Jumping Jacks: hold the watch in one hand and do jumping jacks. The motion sensor counts them (see hw_jacks in hw.cpp);
// the pet hops along with you. Every 2 jacks add 1 Fun, up to +30.
#include "ui.h"
#include "ui_common.h"
#include "hw.h"
#include "pet.h"
#include "art.h"
#include "sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------- settings
static uint8_t sens = 1;                                   // 0 low, 1 medium, 2 high
static uint16_t best = 0;
static bool loaded = false;
static void load() {
  if (loaded) return;
  loaded = true;
  hw_store_read("jacksens", &sens, 1); if (sens > 2) sens = 1;
  hw_store_read("jackbest", &best, 2);
}

// ---------------------------------------------------------------- state
enum Phase { PH_START, PH_COUNT, PH_RUN, PH_DONE };
static struct {
  lv_obj_t *root, *card, *big, *cap, *bar, *meter, *finish, *sensBtn[3], *bubble;
  PetArt* pet;
  Phase ph;
  int count, countdown;
  bool applied;
  uint32_t lastJackMs, startMs;
  lv_timer_t* timer;
  void (*onExit)(bool);
} j;

static void on_root_delete(lv_event_t*) {
  hw_jacks_end();
  if (j.timer) lv_timer_delete(j.timer);
  memset(&j, 0, sizeof j);
}
static void leave() {
  void (*cb)(bool) = j.onExit;
  if (!j.applied) { j.applied = true; pet_jacks_end(j.count); }
  lv_obj_delete(j.root);
  if (cb) cb(false);
}
static void on_quit(lv_event_t*) { leave(); }
static void back_fn() { leave(); }

static void show_count() {
  char b[16]; snprintf(b, sizeof b, "%d", j.count);
  lv_label_set_text(j.big, b);
  lv_obj_align(j.big, LV_ALIGN_TOP_MID, 0, 196);
  lv_bar_set_value(j.bar, (j.count % 10) * 10 + (j.count && j.count % 10 == 0 ? 100 : 0), LV_ANIM_ON);
}

static lv_obj_t* make_card(const char* title, uint32_t border) {
  lv_obj_t* c = lv_obj_create(j.root);
  ui_plain(c);
  lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(c, 340, 262);
  lv_obj_align(c, LV_ALIGN_BOTTOM_MID, 0, -30);
  lv_obj_set_style_bg_color(c, lv_color_hex(0x14161D), 0);
  lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(c, 26, 0);
  lv_obj_set_style_border_width(c, 2, 0);
  lv_obj_set_style_border_color(c, lv_color_hex(border), 0);
  lv_obj_t* t = ui_label(c, title, &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 14);
  return c;
}

// ---------------------------------------------------------------- result
static void show_result() {
  j.ph = PH_DONE;
  hw_jacks_end();
  lv_obj_add_flag(j.finish, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(j.meter, LV_OBJ_FLAG_HIDDEN);
  bool isBest = j.count > best;
  if (isBest) { best = (uint16_t)j.count; hw_store_write("jackbest", &best, 2); }
  int fun = j.count / 2; if (fun > 30) fun = 30;
  j.applied = true; pet_jacks_end(j.count);
  const char* who = kid_name()[0] ? kid_name() : "You";
  j.card = make_card(j.count >= 30 ? "Superstar!" : (j.count >= 10 ? "Great workout!" : "Nice start!"), 0x2E9E5B);
  char b[120];
  if (j.count == 0) snprintf(b, sizeof b, "No jacks counted.\nTry High sensitivity\nand hold on tight.");
  else snprintf(b, sizeof b, "%s did %d jumping jack%s!\n%s\nFun +%d", who, j.count, j.count == 1 ? "" : "s",
                isBest ? "New best!" : "", fun);
  lv_obj_t* l = ui_label(j.card, b, &lv_font_montserrat_20, 0xB4BAC8);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_line_space(l, 6, 0);
  lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 62);
  if (!isBest && best) {
    char bb[32]; snprintf(bb, sizeof bb, "Best: %d", best);
    lv_obj_t* bl = ui_label(j.card, bb, &lv_font_montserrat_16, 0x7C8396);
    lv_obj_align(bl, LV_ALIGN_TOP_MID, 0, 172);
  }
  lv_obj_t* d = ui_button(j.card, "Done", 220, 54, 0x2E9E5B, on_quit);
  lv_obj_align(d, LV_ALIGN_BOTTOM_MID, 0, -16);
  art_set_mood(j.pet, MOOD_HAPPY);
  if (j.count >= 10) { art_jump(j.pet, 30, 3); art_confetti(j.root, 205, 120, 24); snd_play(SND_LEARN); }
}
static void on_finish(lv_event_t*) { if (j.ph == PH_RUN) show_result(); }

// ---------------------------------------------------------------- running
static void frame(lv_timer_t*) {
  lv_display_trigger_activity(NULL);                       // exercising is not idle
  if (j.ph == PH_COUNT) {
    int left = 3 - (int)((lv_tick_get() - j.startMs) / 1000);
    if (left == j.countdown) return;
    j.countdown = left;
    if (left > 0) {
      char b[4]; snprintf(b, sizeof b, "%d", j.countdown);
      lv_label_set_text(j.big, b);
      lv_obj_align(j.big, LV_ALIGN_TOP_MID, 0, 196);
      snd_play(SND_TREAT);
    } else {
      j.ph = PH_RUN; j.count = 0;
      j.lastJackMs = j.startMs = lv_tick_get();
      hw_jacks_begin(sens);
      show_count();
      lv_label_set_text(j.cap, "jumping jacks");
      lv_obj_clear_flag(j.finish, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(j.meter, LV_OBJ_FLAG_HIDDEN);
      snd_play(SND_LEARN);
    }
    return;
  }
  if (j.ph != PH_RUN) return;
  int n = hw_jacks();
  lv_bar_set_value(j.meter, (int)(hw_motion() * 60.0f), LV_ANIM_OFF);
  if (n > j.count) {
    j.count = n; j.lastJackMs = lv_tick_get();
    show_count();
    art_jump(j.pet, 22, 1);
    if (j.count % 10 == 0) { art_confetti(j.root, 205, 150, 22); snd_play(SND_LEARN); art_sparkle(j.root, 260, 120, 34); }
    else snd_play(SND_TREAT);
  }
  uint32_t now = lv_tick_get();
  if ((j.count > 0 && now - j.lastJackMs > 15000) || now - j.startMs > 10 * 60000) show_result();   // stopped moving
}

// ---------------------------------------------------------------- start card
static void refresh_sens() {
  static const uint32_t col[3] = {0x23262F, 0x23262F, 0x23262F};
  for (int i = 0; i < 3; i++) {
    bool on = sens == i;
    lv_obj_set_style_bg_color(j.sensBtn[i], lv_color_hex(on ? 0x2E9E5B : col[i]), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(j.sensBtn[i], 0), lv_color_hex(on ? 0xFFFFFF : 0x9AA3B5), 0);
  }
}
static void on_sens(lv_event_t* e) {
  sens = (uint8_t)(intptr_t)lv_event_get_user_data(e);
  hw_store_write("jacksens", &sens, 1);
  refresh_sens();
}
static void on_start(lv_event_t*) {
  lv_obj_delete(j.card); j.card = NULL;
  j.ph = PH_COUNT; j.countdown = 3; j.startMs = lv_tick_get();   // 3, 2, 1 then go
  lv_label_set_text(j.big, "3");
  lv_obj_align(j.big, LV_ALIGN_TOP_MID, 0, 196);
  lv_label_set_text(j.cap, "get ready!");
  snd_play(SND_TREAT);
}

void ui_jacks_open(lv_obj_t* parent, void (*on_exit)(bool)) {
  load();
  memset(&j, 0, sizeof j);
  j.onExit = on_exit;
  j.root = lv_obj_create(parent);
  ui_plain(j.root);
  lv_obj_remove_flag(j.root, LV_OBJ_FLAG_SCROLL_CHAIN);
  lv_obj_add_flag(j.root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(j.root, 410, 502);
  lv_obj_set_pos(j.root, 0, 0);
  lv_obj_set_style_bg_color(j.root, lv_color_hex(0x07140F), 0);
  lv_obj_set_style_bg_opa(j.root, LV_OPA_COVER, 0);
  lv_obj_add_event_cb(j.root, on_root_delete, LV_EVENT_DELETE, NULL);
  ui_back_register(j.root, back_fn);

  lv_obj_t* t = ui_label(j.root, "Jumping Jacks", &lv_font_montserrat_20, 0xB4BAC8);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 14, 18);
  lv_obj_t* x = ui_button(j.root, LV_SYMBOL_CLOSE, 40, 36, 0x23262F, on_quit);
  lv_obj_set_pos(x, 20, 12);
  lv_obj_set_style_radius(x, LV_RADIUS_CIRCLE, 0);

  const int PX = 112;
  j.pet = art_pet_create(j.root, pet.type, PX / 200.0f);
  lv_obj_set_pos(j.pet->root, 205 - PX / 2, 66);
  art_set_mood(j.pet, MOOD_HAPPY);
  art_idle_bob(j.pet, 3);

  j.big = ui_label(j.root, "0", &lv_font_montserrat_48, 0xFFFFFF);
  lv_obj_align(j.big, LV_ALIGN_TOP_MID, 0, 196);
  j.cap = ui_label(j.root, "jumping jacks", &lv_font_montserrat_20, 0x7CFFB0);
  lv_obj_align(j.cap, LV_ALIGN_TOP_MID, 0, 254);
  j.bar = lv_bar_create(j.root);                            // fills toward the next 10
  lv_obj_set_size(j.bar, 260, 12);
  lv_obj_align(j.bar, LV_ALIGN_TOP_MID, 0, 296);
  lv_bar_set_range(j.bar, 0, 100);
  lv_obj_set_style_bg_color(j.bar, lv_color_hex(0x143024), 0);
  lv_obj_set_style_bg_color(j.bar, lv_color_hex(0x2E9E5B), LV_PART_INDICATOR);
  lv_obj_set_style_radius(j.bar, 6, 0);
  lv_obj_set_style_radius(j.bar, 6, LV_PART_INDICATOR);
  j.meter = lv_bar_create(j.root);                          // live movement strength, to tune the sensitivity
  lv_obj_set_size(j.meter, 160, 6);
  lv_obj_align(j.meter, LV_ALIGN_TOP_MID, 0, 330);
  lv_bar_set_range(j.meter, 0, 100);
  lv_obj_set_style_bg_color(j.meter, lv_color_hex(0x1B2A24), 0);
  lv_obj_set_style_bg_color(j.meter, lv_color_hex(0x4DA3FF), LV_PART_INDICATOR);
  lv_obj_add_flag(j.meter, LV_OBJ_FLAG_HIDDEN);
  j.finish = ui_button(j.root, "Finish", 240, 58, 0x555B6B, on_finish);
  lv_obj_align(j.finish, LV_ALIGN_BOTTOM_MID, 0, -40);
  lv_obj_add_flag(j.finish, LV_OBJ_FLAG_HIDDEN);

  j.card = make_card("Jumping Jacks!", 0x2E9E5B);
  lv_obj_t* l = ui_label(j.card, "Hold the watch in one hand\nand do your jumping jacks.", &lv_font_montserrat_18, 0xB4BAC8);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 56);
  lv_obj_t* sl = ui_label(j.card, "Sensitivity", &lv_font_montserrat_14, 0x7C8396);
  lv_obj_align(sl, LV_ALIGN_TOP_MID, 0, 114);
  static const char* nm[3] = {"Low", "Medium", "High"};
  for (int i = 0; i < 3; i++) {
    j.sensBtn[i] = ui_button(j.card, nm[i], 96, 42, 0x23262F, on_sens, (void*)(intptr_t)i);
    lv_obj_align(j.sensBtn[i], LV_ALIGN_TOP_LEFT, 18 + i * 102, 136);
  }
  refresh_sens();
  lv_obj_t* s = ui_button(j.card, "Start", 220, 54, 0x2E9E5B, on_start);
  lv_obj_align(s, LV_ALIGN_BOTTOM_MID, 0, -14);
  j.timer = lv_timer_create(frame, 1000, NULL);            // placeholder period; set below per phase
  lv_timer_set_period(j.timer, 50);
  j.ph = PH_START;
}
