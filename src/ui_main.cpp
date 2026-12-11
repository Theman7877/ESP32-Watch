// Main UI: a tileview with  [Stopwatch/Timer] [Calendar] [Watch face] [Pet] [Settings].
#include "ui.h"
#include "ui_common.h"
#include "art.h"
#include "pet.h"
#include "sound.h"
#include "hw.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char* DAYS[]   = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char* MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static lv_obj_t* tv;
enum { TILE_TOOLS, TILE_DAYS, TILE_CAL, TILE_WATCH, TILE_PET, TILE_SET, TILE_COUNT };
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
static PresentArt facePres;
static bool faceHasPres = false;
static lv_obj_t* watchTile;
static void kid_label(lv_obj_t* tile) {                  // the child's name across the top of the watch face
  if (!kid_name()[0]) return;
  lv_obj_t* k = ui_label(tile, kid_name(), &lv_font_montserrat_18, 0xFFD43B);
  lv_obj_align(k, LV_ALIGN_TOP_MID, 0, 6);
}
static int lastSec = -1;
static uint8_t faceStyle = 0;                   // 0 = analog, 1 = big digital time over the pet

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
    if (hHand) {
      set_hand(hHand, hP, ((t.h % 12) + t.mi / 60.0f) * 30.0f, 82);
      set_hand(mHand, mP, (t.mi + t.s / 60.0f) * 6.0f, 124);
      set_hand(sHand, sP, t.s * 6.0f, 138, 28);
    }
    lv_label_set_text_fmt(digital, "%02d:%02d", t.h, t.mi);
    if (faceStyle == 1) lv_label_set_text_fmt(dateLbl, "%s %d %s", DAYS[t.wday % 7], t.d, MONTHS[(t.mo - 1) % 12]);
    else lv_label_set_text_fmt(dateLbl, "%s  %d %s", DAYS[t.wday % 7], t.d, MONTHS[(t.mo - 1) % 12]);
  }
  int b = hw_battery_pct();
  const char* sym = hw_charging() ? LV_SYMBOL_CHARGE : (b > 75 ? LV_SYMBOL_BATTERY_FULL : b > 50 ? LV_SYMBOL_BATTERY_3
                    : b > 25 ? LV_SYMBOL_BATTERY_2 : b > 10 ? LV_SYMBOL_BATTERY_1 : LV_SYMBOL_BATTERY_EMPTY);
  if (b >= 0) lv_label_set_text_fmt(batLbl, "%s %d%%", sym, b); else lv_label_set_text(batLbl, LV_SYMBOL_USB);
  lv_label_set_text_fmt(stepLbl, "%u steps", (unsigned)hw_steps());
}

// Pet face: no dial, just the pet (or its present) with a big time and date across the top.
static void build_pet_face(lv_obj_t* tile) {
  hHand = mHand = sHand = NULL; face = NULL;
  kid_label(tile);
  digital = ui_label(tile, "", &lv_font_montserrat_48, 0xFFFFFF);
  lv_obj_align(digital, LV_ALIGN_TOP_MID, 0, 34);
  dateLbl = ui_label(tile, "", &lv_font_montserrat_28, 0x9AA3B5);
  lv_obj_align(dateLbl, LV_ALIGN_TOP_MID, 0, 94);
  facePet = NULL; faceHasPres = false;
  if (pet.stage == STAGE_PRESENT) {
    facePres = art_present_create(tile, pet.type, pet.type, 1.0f, 0);
    faceHasPres = true;
    lv_obj_align(facePres.root, LV_ALIGN_CENTER, 0, 50);
  } else {
    facePet = art_pet_create(tile, pet.type, 1.35f);
    lv_obj_align(facePet->root, LV_ALIGN_CENTER, 0, 40);
    art_set_mood(facePet, pet_mood());
    art_idle_bob(facePet, 7);
  }
  batLbl = ui_label(tile, "", &lv_font_montserrat_16, 0x8A91A0);
  lv_obj_align(batLbl, LV_ALIGN_BOTTOM_LEFT, 62, -34);
  stepLbl = ui_label(tile, "", &lv_font_montserrat_16, 0x8A91A0);
  lv_obj_align(stepLbl, LV_ALIGN_BOTTOM_RIGHT, -62, -34);
  lastSec = -1;
  update_watch();
}

static void build_watch(lv_obj_t* tile) {
  watchTile = tile;
  if (faceStyle == 1) { build_pet_face(tile); return; }
  kid_label(tile);
  batLbl = ui_label(tile, "", &lv_font_montserrat_20, 0xBBBBBB);
  lv_obj_align(batLbl, LV_ALIGN_TOP_LEFT, 50, 20);
  stepLbl = ui_label(tile, "", &lv_font_montserrat_20, 0xBBBBBB);
  lv_obj_align(stepLbl, LV_ALIGN_TOP_RIGHT, -50, 20);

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

  // the pet (or its present) lives on the watch face, behind the hands
  facePet = NULL; faceHasPres = false;
  if (pet.stage == STAGE_PRESENT) {
    facePres = art_present_create(face, pet.type, pet.type, 0.36f, 0);
    faceHasPres = true;
    lv_obj_align(facePres.root, LV_ALIGN_CENTER, 0, -52);
  } else {
    facePet = art_pet_create(face, pet.type, 0.38f);
    lv_obj_align(facePet->root, LV_ALIGN_CENTER, 0, -66);
    art_set_mood(facePet, pet_mood());
    art_idle_bob(facePet, 3);
  }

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
static const float PET_SCALE  = 1.4f;
static const float PRES_SCALE = 1.0f;
static const int   PRES_RISE  = 100;

static lv_obj_t *petTile, *bars[4], *barLbl[4], *titleLbl, *subLbl, *hatchBar, *hatchPct, *hatchHint, *fx, *menu, *card;
static PetArt* petArt;                  // living pet (STAGE_PET)
static PresentArt pres;                 // present (STAGE_PRESENT)
static bool havePres = false;
static Mood shownMood = (Mood)99;
static int shownSleep = -1;
static int blinkIn = 3, zzzIn = 0, wiggleIn = 6, sparkIn = 0;
static bool peeking = false;
static uint32_t lastStepsSeen = 0, lastSave = 0;
static lv_timer_t *actTimer = NULL, *seqTimer = NULL;
static bool eventBusy = false;
static uint32_t introFor = 0;
static void rebuild_views();

static lv_obj_t* petRootObj() { return havePres ? pres.root : (petArt ? petArt->root : NULL); }

// ---- action plumbing: a new action cancels whatever the last one was doing
static void close_menu() { if (menu) { lv_obj_delete(menu); menu = NULL; } }

static void act_begin() {
  if (actTimer) { lv_timer_delete(actTimer); actTimer = NULL; }
  if (seqTimer) { lv_timer_delete(seqTimer); seqTimer = NULL; }
  close_menu();
  if (fx) lv_obj_clean(fx);
  if (petArt) art_reset(petArt);
  if (havePres) art_present_reset(&pres);
}
static void act_end_cb(lv_timer_t*) {
  actTimer = NULL;                       // one-shot, deletes itself
  if (petArt) { art_reset(petArt); art_set_mood(petArt, pet_mood()); art_idle_bob(petArt, 7); }
  if (havePres) art_present_reset(&pres);
}
static void act_after(uint32_t ms) {
  actTimer = lv_timer_create(act_end_cb, ms, NULL);
  lv_timer_set_repeat_count(actTimer, 1);
}

static int tile_cx() { return lv_obj_get_width(petTile) / 2; }

static void show_toast(const char* msg) {
  lv_obj_t* t = ui_label(fx, msg, &lv_font_montserrat_20, 0xFFE27A);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, havePres ? 262 : 108);
  art_float_up(t, 30, 1500);
}

static void pet_refresh() {
  lv_bar_set_value(bars[0], (int)pet.full,   LV_ANIM_ON);
  lv_bar_set_value(bars[1], (int)pet.happy,  LV_ANIM_ON);
  lv_bar_set_value(bars[2], (int)pet.energy, LV_ANIM_ON);
  lv_bar_set_value(bars[3], (int)pet.clean,  LV_ANIM_ON);
  // flag bars that need care: below 90% while hatching, below 30% afterwards
  {
    static const char* nm[4] = {"Food", "Fun", "Energy", "Clean"};
    float v[4] = {pet.full, pet.happy, pet.energy, pet.clean};
    float limit = pet.stage == STAGE_PRESENT ? HATCH_MIN : 30.0f;
    char low[48] = "";
    for (int i = 0; i < 4; i++) {
      bool bad = v[i] < limit;
      char t[16]; snprintf(t, sizeof t, bad ? "%s !" : "%s", nm[i]);
      lv_label_set_text(barLbl[i], t);
      lv_obj_set_style_text_color(barLbl[i], lv_color_hex(bad ? 0xFF8A80 : 0x9AA3B5), 0);
      if (bad && pet.stage == STAGE_PRESENT) {
        if (low[0]) strncat(low, ", ", sizeof low - strlen(low) - 1);
        strncat(low, nm[i], sizeof low - strlen(low) - 1);
      }
    }
    if (hatchHint) {
      if (pet.sleeping) lv_label_set_text(hatchHint, "Sleeping...\nhatching is paused");
      else if (low[0]) { char b[80]; snprintf(b, sizeof b, "Paused: %s needs care", low); lv_label_set_text(hatchHint, b); }
      else lv_label_set_text(hatchHint, "Hatching!\nkeep it up");
      lv_obj_set_style_text_color(hatchHint, lv_color_hex(low[0] ? 0xFF8A80 : (pet.sleeping ? 0x9EC5FF : 0x7BE38F)), 0);
    }
  }
  if (pet.stage == STAGE_PRESENT) {
    lv_bar_set_value(hatchBar, pet_hatch_pct(), LV_ANIM_ON);
    lv_label_set_text_fmt(hatchPct, "%d%%", pet_hatch_pct());
  } else if (pet.stage == STAGE_PET) {
    char b[48]; snprintf(b, sizeof b, "%s the %s " LV_SYMBOL_EDIT, pet.name, pet_species(pet.type));
    lv_label_set_text(titleLbl, b);
    if (pet_life_days()) lv_label_set_text_fmt(subLbl, "Day %d of %d", pet_day(), pet_life_days());
    else lv_label_set_text_fmt(subLbl, "Day %d", pet_day());
  }
  Mood m = pet_mood();
  if (petArt && m != shownMood) {
    shownMood = m;
    art_set_mood(petArt, m);
    if (facePet) art_set_mood(facePet, m);
  }
  if (shownSleep != (int)pet.sleeping) {
    shownSleep = pet.sleeping;
    lv_obj_set_style_bg_color(petTile, lv_color_hex(pet.sleeping ? 0x05071A : 0x000000), 0);
  }
}

// ---- little effects
static void spawn_hearts(int n) {
  for (int i = 0; i < n; i++) {
    lv_obj_t* h = art_heart(fx, 30, 0xFF6B8B);
    lv_obj_set_pos(h, 120 + rand() % 160, 200 + rand() % 60);
    art_float_up(h, 90 + rand() % 40, 900 + i * 150);
  }
}
static void spawn_bubbles(int n) {
  for (int i = 0; i < n; i++) {
    int d = 16 + rand() % 22;
    lv_obj_t* b = lv_obj_create(fx);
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
static int petCx() { return tile_cx(); }
static int stageCy() { return havePres ? 300 : 260; }

// ---- actions
static void act_feed(lv_event_t*) {
  act_begin();
  bool ok = pet_feed();
  int kind = rand() % FOOD_COUNT;
  if (!ok) { show_toast("Not hungry!"); if (petArt) art_wiggle(petArt); else art_present_wiggle(&pres); act_after(900); }
  else if (havePres) { snd_play(SND_FEED); art_present_feed(&pres, kind); act_after(1500); }
  else { snd_play(SND_FEED); art_pet_eat(petArt, fx, kind, 56); act_after(1700); }
  pet_refresh();
}

static void act_clean(lv_event_t*) {
  act_begin();
  pet_clean();
  snd_play(SND_CLEAN);
  spawn_bubbles(9);
  if (petArt) art_wiggle(petArt); else art_present_wiggle(&pres);
  act_after(1200);
  pet_refresh();
}

static void act_sleep(lv_event_t*) {
  act_begin();
  if (!pet_toggle_sleep()) { show_toast("Not tired!"); if (petArt) art_wiggle(petArt); act_after(900); }
  else { show_toast(pet.sleeping ? "Good night" : "Good morning!"); if (pet.sleeping) snd_play(SND_SLEEP); }
  zzzIn = 0;
  pet_refresh();
  if (!actTimer) act_after(300);
}

static void do_dance() {
  act_begin();
  if (!pet_play()) { show_toast("Too tired!"); art_wiggle(petArt); act_after(900); pet_refresh(); return; }
  snd_play(SND_PLAY);
  uint32_t ms = art_dance(petArt);
  art_notes(fx, petCx(), 150, 5);
  act_after(ms + 150);
  pet_refresh();
}

static void do_trick(Trick t) {
  act_begin();
  if (!pet_play()) { show_toast("Too tired!"); art_wiggle(petArt); act_after(900); pet_refresh(); return; }
  uint32_t ms = art_trick(petArt, t, false);
  show_toast(trick_name(t));
  spawn_hearts(2);
  act_after(ms + 150);
  pet_refresh();
}

// teaching: two clumsy attempts, then it nails it
static Trick teachTrick;
static int teachStep;
static void teach_step(lv_timer_t* t) {
  if (teachStep < 2) {
    uint32_t ms = art_trick(petArt, teachTrick, true);
    (void)ms;
    show_toast(teachStep == 0 ? "Practicing..." : "Almost!");
  } else {
    uint32_t ms = art_trick(petArt, teachTrick, false);
    pet_learn(teachTrick);
    snd_play(SND_LEARN);
    char b[64];
    if (kid_name()[0]) snprintf(b, sizeof b, "%s taught %s!", kid_name(), trick_name(teachTrick));
    else snprintf(b, sizeof b, "Learned %s!", trick_name(teachTrick));
    show_toast(b);
    art_confetti(fx, petCx(), 200, 24);
    seqTimer = NULL;
    lv_timer_delete(t);
    act_after(ms + 200);
    pet_refresh();
    return;
  }
  teachStep++;
}
static void do_teach(Trick t) {
  act_begin();
  if (!pet_play()) { show_toast("Too tired!"); art_wiggle(petArt); act_after(900); pet_refresh(); return; }
  teachTrick = t; teachStep = 0;
  seqTimer = lv_timer_create(teach_step, 1100, NULL);
  teach_step(seqTimer);
  pet_refresh();
}

static void on_menu_dance(lv_event_t*)  { do_dance(); }
static void on_menu_perform(lv_event_t* e) { do_trick((Trick)(intptr_t)lv_event_get_user_data(e)); }
static void on_menu_teach(lv_event_t* e)   { do_teach((Trick)(intptr_t)lv_event_get_user_data(e)); }
static void on_menu_close(lv_event_t*)     { close_menu(); }

static void open_trick_menu() {
  close_menu();
  menu = lv_obj_create(petTile);
  lv_obj_remove_style_all(menu);
  lv_obj_set_size(menu, 410, 418);
  lv_obj_set_style_bg_color(menu, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(menu, LV_OPA_90, 0);
  lv_obj_set_flex_flow(menu, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(menu, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_all(menu, 12, 0);
  lv_obj_set_style_pad_row(menu, 10, 0);
  lv_obj_set_scroll_dir(menu, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(menu, LV_SCROLLBAR_MODE_OFF);
  lv_obj_t* t = ui_label(menu, "Play time", &lv_font_montserrat_28, 0xFFFFFF);
  (void)t;
  ui_button(menu, "Dance", 340, 50, 0xD6457A, on_menu_dance);
  bool any = false;
  for (int i = 0; i < TRICK_COUNT; i++) if (pet_knows((Trick)i)) {
    if (!any) { ui_label(menu, "Tricks it knows", &lv_font_montserrat_18, 0x9AA3B5); any = true; }
    ui_button(menu, trick_name((Trick)i), 340, 50, 0x5B5BD6, on_menu_perform, (void*)(intptr_t)i);
  }
  if (pet_can_teach()) {
    ui_label(menu, "Teach a new trick today", &lv_font_montserrat_18, 0xFFD43B);
    for (int i = 0; i < TRICK_COUNT; i++) if (!pet_knows((Trick)i)) {
      char b[40]; snprintf(b, sizeof b, "Teach: %s", trick_name((Trick)i));
      ui_button(menu, b, 340, 50, 0x2E9E5B, on_menu_teach, (void*)(intptr_t)i);
    }
  } else if (pet_day() >= 2) {
    ui_label(menu, "Trick lesson done for today", &lv_font_montserrat_18, 0x9AA3B5);
  }
  ui_button(menu, "Close", 340, 46, 0x555B6B, on_menu_close);
}

static void game_exit(bool wantTricks) {
  eventBusy = false;
  act_begin();
  if (wantTricks) {
    if (pet_day() >= 2) open_trick_menu(); else do_dance();
  } else {
    art_reset(petArt); art_set_mood(petArt, pet_mood()); art_idle_bob(petArt, 7);
  }
  pet_refresh();
}

static void act_play(lv_event_t*) {
  if (pet.stage == STAGE_PRESENT) {
    act_begin();
    if (pet_play()) { snd_play(SND_PLAY); art_present_wiggle(&pres, 40); art_notes(fx, petCx(), 240, 4); act_after(900); }
    else { show_toast("Too tired!"); act_after(900); }
    pet_refresh();
    return;
  }
  act_begin();
  if (pet_is_school()) { show_toast("School time! Play later"); act_after(1200); return; }
  if (pet.energy < 15) { show_toast("Too tired!"); art_wiggle(petArt); act_after(900); return; }
  pet.sleeping = false;
  eventBusy = true;                                        // hold hatch/run-away cards until the game is closed
  ui_game_open(petTile, game_exit);
  pet_refresh();
}

static void renamed(const char* name) {
  eventBusy = false;
  if (name) {
    pet_set_name(name); pet_refresh();
    char b[64]; snprintf(b, sizeof b, kid_name()[0] ? "Great name, %s!" : "Great name!", kid_name());
    show_toast(b);
  }
}
static void on_title_tap(lv_event_t*) {                    // tap the name to rename the pet
  if (eventBusy || pet.stage != STAGE_PET) return;
  eventBusy = true;
  ui_name_editor(petTile, "Rename your pet", pet.type, pet.name, renamed);
}

static void act_pet(lv_event_t*) {
  if (pet.sleeping || menu) return;
  act_begin();
  pet.happy = pet.happy > 99 ? 100 : pet.happy + 1;
  art_jump(petArt, 22, 1); spawn_hearts(1);
  act_after(600);
  pet_refresh();
}

// ---- life-cycle events: hatch, run away, grow up
static const char* AWAY_WHY[4] = {"hungry", "lonely", "worn out", "messy"};

void ui_goto_days() {                                      // used by Settings > Days Until > "Take me there"
  lv_display_trigger_activity(NULL);
  ui_days_reset();                                         // never land on a half-open config page
  if (tv) lv_tileview_set_tile_by_index(tv, TILE_DAYS, 0, LV_ANIM_ON);
}

static void goto_pet_tile() {
  lv_display_trigger_activity(NULL);
  lv_tileview_set_tile_by_index(tv, TILE_PET, 0, LV_ANIM_ON);
}

static void hatch_rebuild_cb(lv_timer_t*) { eventBusy = false; rebuild_views(); }
static void hatch_done(void*) {
  pet_hatch(hw_epoch());
  art_set_mood(pres.pet, MOOD_HAPPY);
  art_idle_bob(pres.pet, 8, -(int)(96 * PRES_SCALE));
  char hb[48];
  if (kid_name()[0]) snprintf(hb, sizeof hb, "It hatched, %s!", kid_name()); else snprintf(hb, sizeof hb, "It hatched!");
  lv_obj_t* t = ui_label(fx, hb, &lv_font_montserrat_28, 0xFFE27A);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 96);
  lv_timer_t* tm = lv_timer_create(hatch_rebuild_cb, 2600, NULL);
  lv_timer_set_repeat_count(tm, 1);
}
static void hatch_confetti_cb(lv_timer_t*) { art_confetti(fx, tile_cx(), 300, 42); }

static void start_hatch() {
  eventBusy = true;
  snd_play(SND_HATCH);
  goto_pet_tile();
  act_begin();
  if (hatchPct) lv_obj_add_flag(hatchPct, LV_OBJ_FLAG_HIDDEN);
  if (hatchHint) lv_obj_add_flag(hatchHint, LV_OBJ_FLAG_HIDDEN);
  if (hatchBar) lv_obj_add_flag(hatchBar, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(titleLbl, LV_OBJ_FLAG_HIDDEN);
  art_present_open(&pres, hatch_done, NULL);
  lv_timer_t* t = lv_timer_create(hatch_confetti_cb, 1050, NULL);
  lv_timer_set_repeat_count(t, 1);
}

static void make_card(const char* title, const char* body, const char* btn, lv_event_cb_t cb, uint32_t col) {
  if (card) { lv_obj_delete(card); card = NULL; }
  card = lv_obj_create(petTile);
  ui_plain(card);
  lv_obj_set_size(card, 340, 262);
  lv_obj_align(card, LV_ALIGN_BOTTOM_MID, 0, -28);
  lv_obj_set_style_bg_color(card, lv_color_hex(0x14161D), 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(card, 24, 0);
  lv_obj_set_style_border_width(card, 2, 0);
  lv_obj_set_style_border_color(card, lv_color_hex(col), 0);
  lv_obj_t* t = ui_label(card, title, &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 16);
  lv_obj_t* b = ui_label(card, body, &lv_font_montserrat_18, 0xB4BAC8);
  lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(b, 300);
  lv_obj_set_style_text_align(b, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 62);
  lv_obj_t* k = ui_button(card, btn, 250, 54, col, cb);
  lv_obj_align(k, LV_ALIGN_BOTTOM_MID, 0, -14);
}

static void leave_cb(lv_timer_t*) { eventBusy = false; card = NULL; pet_release(); ui_show_picker(); }
static void on_leave(lv_event_t*) {
  lv_obj_t* o = petRootObj();
  if (card) lv_obj_add_flag(card, LV_OBJ_FLAG_HIDDEN);
  if (o) art_flee(o, 520, 2000);
  lv_timer_t* t = lv_timer_create(leave_cb, 2200, NULL);
  lv_timer_set_repeat_count(t, 1);
}

static void show_runaway() {
  eventBusy = true;
  snd_play(SND_AWAY);
  goto_pet_tile();
  act_begin();
  char title[48], body[160];
  const char* who = havePres ? "Your present" : pet.name;
  snprintf(title, sizeof title, "%s ran away!", havePres ? "The present" : pet.name);
  snprintf(body, sizeof body, "%s got too %s and wandered off. Keep every bar above zero next time!",
           who, AWAY_WHY[pet.awayStat % 4]);
  lv_obj_t* o = petRootObj();
  if (o) art_flee(o, 520, 1500);
  make_card(title, body, "Find a new present", on_leave, 0xD6457A);
  lv_obj_add_flag(card, LV_OBJ_FLAG_HIDDEN);
  lv_timer_t* t = lv_timer_create([](lv_timer_t*) { if (card) lv_obj_remove_flag(card, LV_OBJ_FLAG_HIDDEN); }, 1700, NULL);
  lv_timer_set_repeat_count(t, 1);
}

static void show_graduation() {
  eventBusy = true;
  snd_play(SND_GROWN);
  goto_pet_tile();
  act_begin();
  char title[48], body[240], tricks[120] = "";
  for (int i = 0; i < TRICK_COUNT; i++) if (pet_knows((Trick)i)) {
    if (tricks[0]) strncat(tricks, ", ", sizeof tricks - strlen(tricks) - 1);
    strncat(tricks, trick_name((Trick)i), sizeof tricks - strlen(tricks) - 1);
  }
  snprintf(title, sizeof title, "%s grew up!", pet.name);
  char cong[40] = "";
  if (kid_name()[0]) snprintf(cong, sizeof cong, "Congrats %s! ", kid_name());
  snprintf(body, sizeof body, "%sAfter %d wonderful days it is off on its own adventure.%s%s",
           cong, pet_life_days(), tricks[0] ? "\nTricks learned: " : "", tricks);
  art_grow(petArt);
  art_confetti(fx, tile_cx(), 250, 40);
  make_card(title, body, "Wave goodbye", on_leave, 0x2E9E5B);
}

static void on_intro_ok(lv_event_t*) { if (card) { lv_obj_delete(card); card = NULL; } }

// ---- calls for help: a soft beep when a bar falls under 30%, a louder one under 10%, then a reminder
// every 15 / 5 minutes. Silent in School Mode and while the pet sleeps (see snd_play).
static void check_alerts() {
  static uint8_t level[4];
  static uint32_t lastAlert;
  if (pet.stage != STAGE_PET && pet.stage != STAGE_PRESENT) { for (auto& l : level) l = 0; return; }
  float v[4] = {pet.full, pet.happy, pet.energy, pet.clean};
  int worst = 0; bool rose = false;
  for (int i = 0; i < 4; i++) {
    int nl = v[i] < 10 ? 2 : (v[i] < 30 ? 1 : (v[i] > 40 ? 0 : level[i]));
    if (nl > level[i]) rose = true;
    level[i] = (uint8_t)nl;
    if (nl > worst) worst = nl;
  }
  if (!worst) return;
  uint32_t now = lv_tick_get();
  bool due = now - lastAlert > (worst == 2 ? 300000u : 900000u);
  if ((rose || due) && snd_play(worst == 2 ? SND_URGENT : SND_ALERT)) {
    lastAlert = now;
    lv_display_trigger_activity(NULL);                     // wake the screen so you can see what it needs
  }
}

static void pet_timer(lv_timer_t*) {
  { WTime wt = hw_now(); pet_update_schedule(wt.h, wt.wday); }
  pet_tick(hw_epoch());
  uint32_t st = hw_steps();
  if (st > lastStepsSeen && pet.stage == STAGE_PET) pet_walk(st - lastStepsSeen);
  lastStepsSeen = st;
  pet_refresh();
  check_alerts();
  ui_days_tick();

  if (!eventBusy) {
    if (pet.stage == STAGE_AWAY) { show_runaway(); return; }
    if (pet.stage == STAGE_GROWN) { show_graduation(); return; }
    if (pet_hatch_ready()) { start_hatch(); return; }
  }
  if (eventBusy) return;

  if (petArt && --blinkIn <= 0) { art_blink(petArt); if (facePet) art_blink(facePet); blinkIn = 3 + rand() % 4; }
  if (havePres && !actTimer) {
    int pct = pet_hatch_pct();
    if (pet.sleeping) {
      if (--zzzIn <= 0) { art_zzz(fx, tile_cx() + 10, 288); zzzIn = 1; }   // "Zzz" drifts out of the top of the box
    } else {
      if (pct >= 90 && !peeking) { peeking = true; art_present_peek(&pres); }   // it can't wait any longer
      if (--wiggleIn <= 0) {                                  // restless: more often and harder as it nears hatching
        art_present_wiggle(&pres, pct);
        wiggleIn = pct >= 90 ? 2 : (8 - pct / 15 > 3 ? 8 - pct / 15 : 3);
      }
      if (pct >= 50 && ++sparkIn >= (pct >= 90 ? 1 : 2)) {    // the bow twinkles
        sparkIn = 0;
        art_sparkle(fx, tile_cx() + (rand() % 120) - 60, 262 + rand() % 40, 22 + rand() % 14);
      }
    }
  }
  if (lv_tick_get() - lastSave > 30000) { lastSave = lv_tick_get(); pet_save(); }
}

static void build_pet(lv_obj_t* tile) {
  petTile = tile; menu = NULL; card = NULL;
  petArt = NULL; havePres = false; facePet = facePet;   // face pointers are rebuilt by build_watch
  static const char* names[4] = {"Food", "Fun", "Energy", "Clean"};
  static const uint32_t cols[4] = {0xFF9F43, 0xFF6B8B, 0xFFD43B, 0x4CC9F0};
  for (int i = 0; i < 4; i++) {
    int x = 54 + (i % 2) * 154, y = 20 + (i / 2) * 40;
    lv_obj_t* l = ui_label(tile, names[i], &lv_font_montserrat_14, 0x9AA3B5);
    lv_obj_set_pos(l, x, y);
    barLbl[i] = l;
    bars[i] = lv_bar_create(tile);
    lv_obj_set_size(bars[i], 144, 10);
    lv_obj_set_pos(bars[i], x, y + 19);
    lv_obj_set_style_bg_color(bars[i], lv_color_hex(0x20232B), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bars[i], lv_color_hex(cols[i]), LV_PART_INDICATOR);
    lv_bar_set_range(bars[i], 0, 100);
  }
  if (pet.stage == STAGE_PRESENT) {                 // hatching needs every bar at or above the 90% tick
    for (int i = 0; i < 4; i++) {
      lv_obj_t* tk = lv_obj_create(tile);
      ui_plain(tk);
      lv_obj_set_size(tk, 3, 18);
      lv_obj_set_style_bg_color(tk, lv_color_hex(0xFFFFFF), 0);
      lv_obj_set_style_bg_opa(tk, LV_OPA_COVER, 0);
      lv_obj_set_style_radius(tk, 1, 0);
      lv_obj_remove_flag(tk, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_set_pos(tk, 54 + (i % 2) * 154 + (int)(144 * 0.9f) - 1, 20 + (i / 2) * 40 + 15);
    }
  }
  titleLbl = ui_label(tile, "", &lv_font_montserrat_24, 0xFFFFFF);
  lv_obj_align(titleLbl, LV_ALIGN_TOP_MID, 0, 98);
  lv_obj_add_flag(titleLbl, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(titleLbl, 14);
  lv_obj_add_event_cb(titleLbl, on_title_tap, LV_EVENT_CLICKED, NULL);
  subLbl = ui_label(tile, "", &lv_font_montserrat_14, 0x9AA3B5);
  lv_obj_align(subLbl, LV_ALIGN_TOP_MID, 0, 410);
  hatchBar = hatchPct = hatchHint = NULL;

  if (pet.stage == STAGE_PRESENT) {
    lv_label_set_text(titleLbl, "Mystery present");
    lv_label_set_text(subLbl, "");
    hatchBar = lv_bar_create(tile);
    lv_obj_set_size(hatchBar, 250, 8);
    lv_obj_align(hatchBar, LV_ALIGN_TOP_MID, 0, 126);
    lv_obj_set_style_bg_color(hatchBar, lv_color_hex(0x20232B), LV_PART_MAIN);
    lv_obj_set_style_bg_color(hatchBar, lv_color_hex(0xFFE27A), LV_PART_INDICATOR);
    lv_bar_set_range(hatchBar, 0, 100);
    hatchPct = ui_label(tile, "0%", &lv_font_montserrat_48, 0xFFE27A);
    lv_obj_align(hatchPct, LV_ALIGN_TOP_MID, 0, 160);
    hatchHint = ui_label(tile, "Keep every bar at 90%+\nfor about 3 hours", &lv_font_montserrat_14, 0x9AA3B5);
    lv_obj_set_style_text_align(hatchHint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(hatchHint, LV_ALIGN_TOP_MID, 0, 222);

    pres = art_present_create(tile, pet.type, pet.type, PRES_SCALE, PRES_RISE);
    havePres = true;
    peeking = false;
    if (pet_hatch_pct() >= 90 && !pet.sleeping) { peeking = true; art_present_peek(&pres); }
    lv_obj_align(pres.root, LV_ALIGN_TOP_MID, 0, 124);
    lv_obj_add_flag(pres.root, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_flag(pres.root, LV_OBJ_FLAG_GESTURE_BUBBLE);
  } else {
    lv_obj_t* sh = lv_obj_create(tile);
    ui_plain(sh);
    lv_obj_set_size(sh, 190, 24);
    lv_obj_set_style_radius(sh, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(sh, lv_color_hex(0x17181F), 0);
    lv_obj_set_style_bg_opa(sh, LV_OPA_COVER, 0);
    lv_obj_align(sh, LV_ALIGN_TOP_MID, 0, 384);
    petArt = art_pet_create(tile, pet.type, PET_SCALE);
    lv_obj_align(petArt->root, LV_ALIGN_TOP_MID, 0, 120);
    lv_obj_add_flag(petArt->root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(petArt->root, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_flag(petArt->root, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(petArt->root, act_pet, LV_EVENT_CLICKED, NULL);
    art_idle_bob(petArt, 7);
  }

  fx = lv_obj_create(tile);                       // effects layer: hearts, bubbles, toasts ...
  ui_plain(fx);
  lv_obj_set_size(fx, 410, 502);
  lv_obj_set_pos(fx, 0, 0);
  lv_obj_remove_flag(fx, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(fx, LV_OBJ_FLAG_EVENT_BUBBLE);

  static const char* acts[4] = {"Feed", "Play", "Sleep", "Clean"};
  static lv_event_cb_t cbs[4] = {act_feed, act_play, act_sleep, act_clean};
  static const uint32_t bcol[4] = {0xE07B1F, 0xD6457A, 0x5B5BD6, 0x1E88C7};
  lv_obj_t* row = lv_obj_create(tile);
  ui_plain(row);
  lv_obj_set_size(row, 330, 60);                  // inset: the glass corners are rounded
  lv_obj_align(row, LV_ALIGN_BOTTOM_MID, 0, -16);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  for (int i = 0; i < 4; i++) ui_button(row, acts[i], 76, 56, bcol[i], cbs[i]);

  shownMood = (Mood)99; shownSleep = -1;
  pet_refresh();
  if (petArt && pet.sleeping) { art_set_mood(petArt, MOOD_SLEEP); }
}

// a new stage (hatched, ...) needs both the pet tile and the watch face rebuilt
static void rebuild_views() {
  if (actTimer) { lv_timer_delete(actTimer); actTimer = NULL; }
  if (seqTimer) { lv_timer_delete(seqTimer); seqTimer = NULL; }
  lv_obj_clean(petTile);
  lv_obj_clean(watchTile);
  facePet = NULL; faceHasPres = false;
  build_watch(watchTile);
  build_pet(petTile);
  lastSec = -1; update_watch();
}

static void maybe_show_intro() {
  uint32_t now = hw_epoch();
  if (pet.stage == STAGE_PRESENT && pet.hatchSecs < 5 && now - pet.giftEpoch < 180 && introFor != pet.giftEpoch) {
    introFor = pet.giftEpoch;
    char ti[48], bo[160];
    if (kid_name()[0]) {
      snprintf(ti, sizeof ti, "Congrats, %s!", kid_name());
      snprintf(bo, sizeof bo, "You named your pet %s! Keep every bar at 90%% or more for about 3 hours and it will hatch.", pet.name);
    } else {
      snprintf(ti, sizeof ti, "A present for you!");
      snprintf(bo, sizeof bo, "Take care of it. Keep Food, Fun, Energy and Clean at 90%% or more for about 3 hours and it will hatch.");
    }
    make_card(ti, bo, "Got it", on_intro_ok, 0x2E9E5B);
    lv_obj_set_size(card, 340, 250);
  }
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
  lv_obj_t* m = ui_button(tile, "-1m", 92, 56, 0x555B6B, tm_adjust, (void*)(intptr_t)-1);
  lv_obj_align(m, LV_ALIGN_TOP_MID, -118, 376);
  lv_obj_t* p = ui_button(tile, "+1m", 92, 56, 0x555B6B, tm_adjust, (void*)(intptr_t)1);
  lv_obj_align(p, LV_ALIGN_TOP_MID, 118, 376);
  lv_obj_t* s = ui_button(tile, "Start", 124, 56, 0x2E9E5B, tm_toggle);
  lv_obj_align(s, LV_ALIGN_TOP_MID, 0, 376);
  tmStartLbl = lv_obj_get_child(s, 0);
  sw_refresh(); tm_refresh();
  track(lv_timer_create(clock_timer, 100, NULL));
}

// ======================================================================= shared with settings / calendar
uint8_t ui_brightness() { return userBright; }
void ui_set_brightness(uint8_t v) {
  userBright = v;
  hw_brightness(v);
  hw_store_write("bright", &userBright, 1);
}
void ui_refresh_clock() { lastSec = -1; update_watch(); }
void ui_rebuild_face() {
  if (!watchTile) return;
  lv_obj_clean(watchTile);
  facePet = NULL; faceHasPres = false; hHand = NULL;
  build_watch(watchTile);
}
uint8_t ui_face_style() { return faceStyle; }
void ui_set_face_style(uint8_t s) {
  if (s == faceStyle) return;
  faceStyle = s;
  hw_store_write("face", &faceStyle, 1);
  if (!watchTile) return;
  lv_obj_clean(watchTile);
  facePet = NULL; faceHasPres = false; hHand = NULL;
  build_watch(watchTile);
}

// ======================================================================= glue
static bool screenOff = false;
static uint32_t offAt = 0;
static void screen_timer(lv_timer_t*) {
  update_watch();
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
    if (!wasOff && !ui_back() && !menu && !eventBusy) goto_pet_tile();
  }
  if (screenOff && lv_display_get_inactive_time(NULL) < lv_tick_elaps(offAt)) screenOff = false;   // a touch or an alert wakes it
  // dim, then go to a very dim always-on face
  uint32_t idle = lv_display_get_inactive_time(NULL) / 1000;
  int want = screenOff ? 0 : (idle < 15 ? userBright : (idle < 45 ? (userBright / 4 > 12 ? userBright / 4 : 12) : 6));
  if (want != level) { level = want; hw_brightness((uint8_t)want); }
}

void ui_show_main() {
  hw_store_read("bright", &userBright, 1);
  hw_store_read("face", &faceStyle, 1);
  if (faceStyle > 1) faceStyle = 0;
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
  build_tools(tiles[TILE_TOOLS]);
  ui_build_days(tiles[TILE_DAYS]);
  ui_build_calendar(tiles[TILE_CAL]);
  build_watch(tiles[TILE_WATCH]);
  build_pet(tiles[TILE_PET]);
  ui_build_settings(tiles[TILE_SET]);
  eventBusy = false;
  track(lv_timer_create(pet_timer, 1000, NULL));
  maybe_show_intro();
  lv_tileview_set_tile_by_index(tv, TILE_WATCH, 0, LV_ANIM_OFF);
  track(lv_timer_create(screen_timer, 250, NULL));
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
