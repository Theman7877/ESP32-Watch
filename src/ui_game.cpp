// Pet Dash: a three-lane dodger. The pet runs up the screen; obstacles and treats slide down the lanes.
// Every treat adds to the real Fun meter. The background never scrolls (cheap to draw): only small objects move.
#include "ui.h"
#include "ui_common.h"
#include "hw.h"
#include "pet.h"
#include "art.h"
#include "sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// ---------------------------------------------------------------- settings
static uint8_t ctl = 0;
static uint16_t best = 0;
static bool loaded = false;
static void load() {
  if (loaded) return;
  loaded = true;
  hw_store_read("gamectl", &ctl, 1);
  if (ctl > 2) ctl = 0;
  hw_store_read("gamebest", &best, 2);
}
uint8_t game_controls() { load(); return ctl; }
void game_set_controls(uint8_t c) { load(); ctl = c > 2 ? 0 : c; hw_store_write("gamectl", &ctl, 1); }

// ---------------------------------------------------------------- state
enum Phase { PH_START, PH_COUNT, PH_RUN, PH_OVER };
struct Item { lv_obj_t* o; int lane; float y; bool treat, hit; };

static const int FIELD_W = 300, FIELD_H = 394, PET_Y = 290, MAXI = 10;
static const int LANE_X[3] = {50, 150, 250};
static const int PET_PX = 88;

static struct {
  lv_obj_t *root, *field, *card, *treatLbl, *funBar, *big, *hearts[3], *dash[12];
  PetArt* pet;
  Item items[MAXI];
  Phase ph;
  int lane, lives, treats, freeLane;
  float x, speed, distRow, dashOff, invul, tilt;
  uint32_t last, phaseAt;
  lv_timer_t* timer;
  void (*onExit)(bool);
} g;

static lv_obj_t* rect(lv_obj_t* p, int x, int y, int w, int h, uint32_t col, int r) {
  lv_obj_t* o = lv_obj_create(p);
  ui_plain(o);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, lv_color_hex(col), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, r, 0);
  return o;
}

// ---------------------------------------------------------------- obstacles and treats
static lv_obj_t* make_obstacle(lv_obj_t* parent, int kind, int* w, int* h) {
  lv_obj_t* c;
  if (kind == 0) {                                         // rock
    *w = 80; *h = 60;
    c = rect(parent, 0, 0, *w, *h, 0, 0); lv_obj_set_style_bg_opa(c, LV_OPA_TRANSP, 0);
    rect(c, 0, 14, 80, 46, 0x7A808E, 24);
    rect(c, 12, 10, 44, 22, 0xA7ADBB, 11);
    rect(c, 6, 44, 68, 14, 0x5E6370, 7);
  } else if (kind == 1) {                                  // crate
    *w = 70; *h = 70;
    c = rect(parent, 0, 0, *w, *h, 0xB5762E, 6);
    rect(c, 0, 30, 70, 10, 0x8B5A1E, 0);
    rect(c, 30, 0, 10, 70, 0x8B5A1E, 0);
    lv_obj_set_style_border_width(c, 4, 0);
    lv_obj_set_style_border_color(c, lv_color_hex(0x7A4C18), 0);
  } else {                                                 // log
    *w = 92; *h = 44;
    c = rect(parent, 0, 0, *w, *h, 0x8D5A2B, 22);
    rect(c, 2, 4, 36, 36, 0xC48A4A, LV_RADIUS_CIRCLE);
    rect(c, 12, 14, 16, 16, 0x9C6630, LV_RADIUS_CIRCLE);
    rect(c, 50, 8, 30, 5, 0x6E4520, 2);
  }
  return c;
}

static void add_item(int lane, bool treat) {
  for (int i = 0; i < MAXI; i++) if (!g.items[i].o) {
    Item& it = g.items[i];
    int w, h;
    if (treat) { it.o = art_food(g.field, rand() % FOOD_COUNT, 46); w = h = 46; }
    else it.o = make_obstacle(g.field, rand() % 3, &w, &h);
    it.lane = lane; it.y = -50; it.treat = treat; it.hit = false;
    lv_obj_set_pos(it.o, LANE_X[lane] - w / 2, (int)it.y - h / 2);
    lv_obj_set_user_data(it.o, (void*)(intptr_t)((w << 8) | h));
    return;
  }
}
static void place(Item& it) {
  intptr_t wh = (intptr_t)lv_obj_get_user_data(it.o);
  lv_obj_set_pos(it.o, LANE_X[it.lane] - (int)(wh >> 8) / 2, (int)it.y - (int)(wh & 255) / 2);
}
static void clear_items() { for (auto& it : g.items) { if (it.o) lv_obj_delete(it.o); it.o = NULL; } }

// One row: a guaranteed free lane (never more than one lane away from the last row's), obstacles elsewhere, maybe a treat.
static void spawn_row() {
  int f = g.freeLane + (rand() % 3) - 1;
  if (f < 0) f = 0;
  if (f > 2) f = 2;
  g.freeLane = f;
  int roll = rand() % 10;
  if (roll < 2) { add_item(f, true); return; }              // breather row: just a treat
  for (int l = 0; l < 3; l++) if (l != f && rand() % 10 < 7) add_item(l, false);
  if (rand() % 10 < 6) add_item(f, true);
}

// ---------------------------------------------------------------- HUD
static void hud_refresh() {
  char b[24]; snprintf(b, sizeof b, "Treats %d", g.treats);
  lv_label_set_text(g.treatLbl, b);
  lv_bar_set_value(g.funBar, (int)pet.happy, LV_ANIM_ON);
  for (int i = 0; i < 3; i++) lv_obj_set_style_opa(g.hearts[i], i < g.lives ? LV_OPA_COVER : LV_OPA_20, 0);
}

static void close_card() { if (g.card) { lv_obj_delete(g.card); g.card = NULL; } }
static lv_obj_t* make_card(int h) {
  close_card();
  g.card = lv_obj_create(g.root);
  ui_plain(g.card);
  lv_obj_set_size(g.card, 340, h);
  lv_obj_align(g.card, LV_ALIGN_CENTER, 0, -6);
  lv_obj_set_style_bg_color(g.card, lv_color_hex(0x12151C), 0);
  lv_obj_set_style_bg_opa(g.card, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(g.card, 26, 0);
  lv_obj_set_style_border_width(g.card, 2, 0);
  lv_obj_set_style_border_color(g.card, lv_color_hex(0xD6457A), 0);
  return g.card;
}
static void leave(bool tricks) {
  void (*cb)(bool) = g.onExit;
  lv_obj_delete(g.root);                                   // the delete handler stops the timer
  if (cb) cb(tricks);
}

// ---------------------------------------------------------------- flow
static void begin_run();
static void on_again(lv_event_t*) { begin_run(); }
static void on_done(lv_event_t*)  { leave(false); }
static void on_tricks(lv_event_t*) { leave(true); }

static void show_start() {
  g.ph = PH_START;
  lv_obj_t* c = make_card(330);
  lv_obj_t* t = ui_label(c, "Pet Dash", &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 14);
  const char* how = game_controls() == 0 ? "Tap the left or right side\nto change lanes." : "Tilt your wrist left or right\nto change lanes.";
  char b[160]; snprintf(b, sizeof b, "%s\nCatch treats for Fun.\nDodge the obstacles!", how);
  lv_obj_t* l = ui_label(c, b, &lv_font_montserrat_16, 0xB8BFCC);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 56);
  lv_obj_t* p = ui_button(c, "Play!", 280, 56, 0x2E9E5B, on_again);
  lv_obj_align(p, LV_ALIGN_TOP_MID, 0, 160);
  lv_obj_t* d = ui_button(c, "Dance / tricks", 280, 46, 0x5B5BD6, on_tricks);
  lv_obj_align(d, LV_ALIGN_TOP_MID, 0, 226);
  lv_obj_t* x = ui_button(c, "Close", 280, 40, 0x555B6B, on_done);
  lv_obj_align(x, LV_ALIGN_TOP_MID, 0, 280);
}

static void show_over(int gained) {
  lv_obj_t* c = make_card(300);
  bool rec = best > 0 && g.treats >= best && g.treats > 0;
  char hd[48];
  if (kid_name()[0]) snprintf(hd, sizeof hd, rec ? "New best, %s!" : "Nice run, %s!", kid_name());
  else snprintf(hd, sizeof hd, rec ? "New best!" : "Nice run!");
  lv_obj_t* t = ui_label(c, hd, strlen(hd) > 14 ? &lv_font_montserrat_24 : &lv_font_montserrat_28, 0xFFD43B);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 14);
  char b[96]; snprintf(b, sizeof b, "Treats: %d\nFun +%d\nBest: %d", g.treats, gained, (int)best);
  lv_obj_t* l = ui_label(c, b, &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 62);
  bool tired = pet.energy < 15;
  if (tired) {
    lv_obj_t* n = ui_label(c, "Your pet needs a rest.", &lv_font_montserrat_16, 0xFF8A80);
    lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 160);
  } else {
    lv_obj_t* a = ui_button(c, "Again", 280, 56, 0x2E9E5B, on_again);
    lv_obj_align(a, LV_ALIGN_TOP_MID, 0, 150);
  }
  lv_obj_t* d = ui_button(c, "Done", 280, 46, 0x555B6B, on_done);
  lv_obj_align(d, LV_ALIGN_TOP_MID, 0, tired ? 210 : 218);
}

static void begin_run() {
  if (!pet_game_start()) { leave(false); return; }
  close_card();
  clear_items();
  g.ph = PH_COUNT; g.phaseAt = lv_tick_get();
  g.lives = 3; g.treats = 0; g.speed = 210; g.distRow = 0; g.invul = 0; g.freeLane = 1;
  g.lane = 1; g.tilt = 0;
  lv_label_set_text(g.big, "Ready");
  lv_obj_remove_flag(g.big, LV_OBJ_FLAG_HIDDEN);
  lv_obj_align(g.big, LV_ALIGN_CENTER, 0, -20);
  hud_refresh();
}

static void end_run() {
  g.ph = PH_OVER;
  int gained = g.treats * GAME_TREAT_FUN;
  pet_game_end();
  bool record = g.treats > best;
  if (record) { best = (uint16_t)g.treats; hw_store_write("gamebest", &best, 2); }
  snd_play(record ? SND_LEARN : SND_PLAY);
  art_set_mood(g.pet, MOOD_HAPPY);
  lv_obj_add_flag(g.big, LV_OBJ_FLAG_HIDDEN);
  show_over(gained);
}

// ---------------------------------------------------------------- per-frame
static void set_lane(int l) { if (l < 0) l = 0; if (l > 2) l = 2; g.lane = l; }

static void on_press(lv_event_t*) {
  if (g.ph != PH_RUN || game_controls() != 0) return;
  lv_point_t p; lv_indev_get_point(lv_indev_active(), &p);
  set_lane(g.lane + (p.x < 205 ? -1 : 1));
}

static void frame(lv_timer_t*) {
  uint32_t now = lv_tick_get();
  float dt = (now - g.last) / 1000.0f;
  g.last = now;
  if (dt > 0.06f) dt = 0.06f;
  lv_display_trigger_activity(NULL);                       // keep the screen bright (tilt is not a touch)

  if (g.ph == PH_COUNT) {
    uint32_t e = now - g.phaseAt;
    if (e > 1700) { g.ph = PH_RUN; lv_obj_add_flag(g.big, LV_OBJ_FLAG_HIDDEN); }
    else if (e > 1000) { lv_label_set_text(g.big, "Go!"); }
  }
  if ((g.ph == PH_RUN || g.ph == PH_COUNT) && game_controls() != 0) {
    float t = hw_tilt() * (game_controls() == 2 ? -1.0f : 1.0f);
    set_lane(t < -0.28f ? 0 : (t > 0.28f ? 2 : 1));
  }
  g.x += (LANE_X[g.lane] - g.x) * (dt * 14 > 1 ? 1 : dt * 14);
  lv_obj_set_pos(g.pet->root, (int)g.x - PET_PX / 2, PET_Y - PET_PX / 2);

  float v = g.ph == PH_RUN ? g.speed : (g.ph == PH_COUNT ? 90 : 0);
  g.dashOff += v * dt;
  for (int i = 0; i < 12; i++) {                           // lane dividers streaming past
    float y = fmodf(g.dashOff + (i % 6) * 70.0f, 420.0f) - 26;
    lv_obj_set_y(g.dash[i], (int)y);
  }
  if (g.ph != PH_RUN) return;

  g.speed += 7 * dt; if (g.speed > 430) g.speed = 430;
  g.distRow += v * dt;
  if (g.distRow >= 200) { g.distRow = 0; spawn_row(); }
  if (g.invul > 0) {
    g.invul -= dt;
    lv_obj_set_style_opa(g.pet->root, ((int)(g.invul * 10) % 2) ? LV_OPA_30 : LV_OPA_COVER, 0);
    if (g.invul <= 0) lv_obj_set_style_opa(g.pet->root, LV_OPA_COVER, 0);
  }
  for (auto& it : g.items) {
    if (!it.o) continue;
    it.y += v * dt;
    if (it.y > FIELD_H + 60) { lv_obj_delete(it.o); it.o = NULL; continue; }
    place(it);
    if (it.hit) continue;
    float dx = fabsf((float)LANE_X[it.lane] - g.x), dy = fabsf(it.y - PET_Y);
    if (it.treat) {
      if (dx < 52 && dy < 52) {
        pet_game_treat(); g.treats++;
        snd_play(SND_TREAT);
        lv_obj_t* f = ui_label(g.field, "+Fun", &lv_font_montserrat_20, 0xFF7AA8);
        lv_obj_set_pos(f, (int)g.x - 24, PET_Y - 80);
        art_float_up(f, 60, 600);
        art_sparkle(g.field, (int)g.x + 26, PET_Y - 30, 30);
        lv_obj_delete(it.o); it.o = NULL;
        hud_refresh();
      }
    } else if (g.invul <= 0 && dx < 54 && dy < 46) {
      it.hit = true; g.lives--; g.invul = 1.3f;
      snd_play(SND_HIT);
      art_wiggle(g.pet);
      hud_refresh();
      if (g.lives <= 0) { end_run(); return; }
    }
  }
}

// ---------------------------------------------------------------- build
static void on_root_delete(lv_event_t*) {
  if (g.timer) lv_timer_delete(g.timer);
  memset(&g, 0, sizeof g);
}

static void dash_open(lv_obj_t* parent, void (*on_exit)(bool)) {
  load();
  memset(&g, 0, sizeof g);
  g.onExit = on_exit;
  g.root = lv_obj_create(parent);
  ui_plain(g.root);
  lv_obj_remove_flag(g.root, LV_OBJ_FLAG_SCROLL_CHAIN);    // swipes must not leave the game
  lv_obj_add_flag(g.root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(g.root, 410, 502);
  lv_obj_set_pos(g.root, 0, 0);
  lv_obj_set_style_bg_color(g.root, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(g.root, LV_OPA_COVER, 0);
  lv_obj_add_event_cb(g.root, on_root_delete, LV_EVENT_DELETE, NULL);
  lv_obj_add_event_cb(g.root, on_press, LV_EVENT_PRESSED, NULL);

  for (int i = 0; i < 3; i++) {                            // hearts
    g.hearts[i] = art_heart(g.root, 24, 0xFF5A7A);
    lv_obj_set_pos(g.hearts[i], 62 + i * 30, 18);
  }
  g.treatLbl = ui_label(g.root, "", &lv_font_montserrat_20, 0xFFE27A);
  lv_obj_align(g.treatLbl, LV_ALIGN_TOP_RIGHT, -62, 18);
  lv_obj_t* fl = ui_label(g.root, "Fun", &lv_font_montserrat_14, 0xFF7AA8);
  lv_obj_set_pos(fl, 62, 52);
  g.funBar = lv_bar_create(g.root);
  lv_obj_set_size(g.funBar, 236, 10);
  lv_obj_set_pos(g.funBar, 96, 55);
  lv_bar_set_range(g.funBar, 0, 100);
  lv_obj_set_style_bg_color(g.funBar, lv_color_hex(0x2A1822), 0);
  lv_obj_set_style_bg_color(g.funBar, lv_color_hex(0xFF6B8E), LV_PART_INDICATOR);
  lv_obj_set_style_radius(g.funBar, 5, 0);
  lv_obj_set_style_radius(g.funBar, 5, LV_PART_INDICATOR);

  g.field = rect(g.root, 55, 76, FIELD_W, FIELD_H, 0x0E1A1A, 18);
  lv_obj_set_style_clip_corner(g.field, true, 0);
  rect(g.field, 100, 0, 100, FIELD_H, 0x12221F, 0);
  for (int i = 0; i < 12; i++) {                           // dashed dividers at x=100 and x=200
    g.dash[i] = rect(g.field, i < 6 ? 99 : 199, -40, 3, 30, 0x3A4A48, 1);
  }
  g.pet = art_pet_create(g.field, pet.type, PET_PX / 200.0f);
  art_set_mood(g.pet, MOOD_HAPPY);
  art_idle_bob(g.pet, 5);
  g.x = LANE_X[1];
  lv_obj_set_pos(g.pet->root, (int)g.x - PET_PX / 2, PET_Y - PET_PX / 2);

  g.big = ui_label(g.root, "", &lv_font_montserrat_48, 0xFFFFFF);
  lv_obj_add_flag(g.big, LV_OBJ_FLAG_HIDDEN);
  g.lives = 3;
  hud_refresh();
  g.last = lv_tick_get();
  g.timer = lv_timer_create(frame, 33, NULL);
  show_start();
}

// ---------------------------------------------------------------- "Play" asks which game
static struct { lv_obj_t* root; lv_obj_t* parent; void (*onExit)(bool); } ch;
static void ch_pick(lv_event_t* e) {
  int w = (int)(intptr_t)lv_event_get_user_data(e);
  lv_obj_t* parent = ch.parent; void (*cb)(bool) = ch.onExit;
  lv_obj_delete(ch.root);
  ch.root = NULL;
  if (w == 0) dash_open(parent, cb); else if (w == 1) ui_math_open(parent, cb); else if (w == 2) ui_jacks_open(parent, cb); else if (cb) cb(false);
}
void ui_game_open(lv_obj_t* parent, void (*on_exit)(bool)) {
  ch.parent = parent; ch.onExit = on_exit;
  ch.root = lv_obj_create(parent);
  ui_plain(ch.root);
  lv_obj_add_flag(ch.root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(ch.root, LV_OBJ_FLAG_SCROLL_CHAIN);
  lv_obj_set_size(ch.root, 410, 502);
  lv_obj_set_pos(ch.root, 0, 0);
  lv_obj_set_style_bg_color(ch.root, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(ch.root, LV_OPA_COVER, 0);
  lv_obj_t* t = ui_label(ch.root, "Play what?", &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 40);
  lv_obj_t* a = ui_button(ch.root, "Pet Dash", 320, 74, 0xD6457A, ch_pick, (void*)(intptr_t)0);
  lv_obj_align(a, LV_ALIGN_TOP_MID, 0, 96);
  lv_obj_t* b = ui_button(ch.root, "Math Time", 320, 74, 0x2E5CB8, ch_pick, (void*)(intptr_t)1);
  lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 180);
  lv_obj_t* j = ui_button(ch.root, "Jumping Jacks", 320, 74, 0x2E9E5B, ch_pick, (void*)(intptr_t)2);
  lv_obj_align(j, LV_ALIGN_TOP_MID, 0, 264);
  lv_obj_t* hint = ui_label(ch.root, "Dodge, learn, or work out\ntogether.", &lv_font_montserrat_14, 0x9AA3B5);
  lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 348);
  lv_obj_t* c = ui_button(ch.root, "Back", 200, 50, 0x555B6B, ch_pick, (void*)(intptr_t)3);
  lv_obj_align(c, LV_ALIGN_BOTTOM_MID, 0, -34);
}
