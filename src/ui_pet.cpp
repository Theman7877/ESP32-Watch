// The pet tile: bars, Feed/Play/Sleep/Clean, present and hatching, events (hatch, run away, grow up), alerts.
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
      if (pet.sleeping) lv_label_set_text(hatchHint, "Sleeping...\nopening is paused");
      else if (low[0]) { char b[80]; snprintf(b, sizeof b, "Paused: %s needs care", low); lv_label_set_text(hatchHint, b); }
      else { int hp = pet_hatch_pct(); lv_label_set_text(hatchHint, hp >= 80 ? "Almost open!\nkeep it up" : (hp >= 40 ? "Opening soon!\nkeep it up" : "Keep it up!\nsomething is inside")); }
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
    watch_pet_mood(m);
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

static void goto_pet_tile() { ui_goto_tile(TILE_PET); }

bool pet_tile_busy() { return menu || eventBusy; }
void pet_tile_reset() { eventBusy = false; }

static void hatch_rebuild_cb(lv_timer_t*) { eventBusy = false; rebuild_views(); }
static void hatch_done(void*) {
  pet_hatch(hw_epoch());
  art_set_mood(pres.pet, MOOD_HAPPY);
  art_idle_bob(pres.pet, 8, -(int)(96 * PRES_SCALE));
  char hb[48];
  if (kid_name()[0]) snprintf(hb, sizeof hb, "Surprise, %s!", kid_name()); else snprintf(hb, sizeof hb, "Surprise!");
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

void pet_tile_timer(lv_timer_t*) {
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

  if (petArt && --blinkIn <= 0) { art_blink(petArt); watch_pet_blink(); blinkIn = 3 + rand() % 4; }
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

// ---------------------------------------------------------------- bar info window (tap a bar at the top)
static void fmt_dur(char* out, size_t n, float hours) {
  int mins = (int)(hours * 60 + 0.5f);
  if (mins < 1) snprintf(out, n, "under a minute");
  else if (mins < 90) snprintf(out, n, "%d min", mins);
  else if (hours < 48) snprintf(out, n, "%d h %02d min", mins / 60, mins % 60);
  else snprintf(out, n, "%.1f days", hours / 24.0f);
}
static void info_line(lv_obj_t* box, const char* txt, uint32_t col = 0xB4BAC8, const lv_font_t* f = &lv_font_montserrat_16) {
  lv_obj_t* l = ui_label(box, txt, f, col);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(l, 340);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
}
static void open_bar_info(int bar) {
  close_menu();
  static const char* names[4] = {"Food", "Fun", "Energy", "Clean"};
  static const uint32_t cols[4] = {0xFF9F43, 0xFF6B8B, 0xFFD43B, 0x4CC9F0};
  float v = bar == 0 ? pet.full : bar == 1 ? pet.happy : bar == 2 ? pet.energy : pet.clean;
  float r = pet_bar_rate(bar);
  menu = lv_obj_create(petTile);
  lv_obj_remove_style_all(menu);
  lv_obj_set_size(menu, 410, 418);
  lv_obj_set_style_bg_color(menu, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(menu, LV_OPA_COVER, 0);
  lv_obj_set_flex_flow(menu, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(menu, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_all(menu, 14, 0);
  lv_obj_set_style_pad_top(menu, 24, 0);
  lv_obj_set_style_pad_row(menu, 8, 0);
  lv_obj_set_scroll_dir(menu, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(menu, LV_SCROLLBAR_MODE_OFF);
  ui_back_register(menu, close_menu);
  char b[120], d[32];
  snprintf(b, sizeof b, "%s  %d%%", names[bar], (int)(v + 0.5f));
  ui_label(menu, b, &lv_font_montserrat_36, cols[bar]);

  // where it is heading
  if (r < -0.01f) {
    fmt_dur(d, sizeof d, v / -r);
    snprintf(b, sizeof b, "Falling %g%% per hour%s.\nEmpty in about %s.", -r, pet_is_school() ? " (School Mode)" : "", d);
    if (pet.stage == STAGE_PET) { char c[40]; snprintf(c, sizeof c, "\nAt empty it runs away!"); strncat(b, c, sizeof b - strlen(b) - 1); }
    info_line(menu, b, 0xFFB4A8);
  } else if (r > 0.01f) {
    fmt_dur(d, sizeof d, (100 - v) / r);
    snprintf(b, sizeof b, "Resting: +%g%% per hour.\nFull in about %s.", r, d);
    info_line(menu, b, 0x9BE3A8);
  } else if (bar != 2 && pet.sleeping) {
    snprintf(b, sizeof b, "Asleep: holds steady at %d%% until it wakes.", (int)NIGHT_FLOOR);
    info_line(menu, b, 0x9EC5FF);
  } else {
    info_line(menu, bar == 2 && pet.stage == STAGE_PRESENT ? "A present never gets tired." : "Holding steady.", 0x9BE3A8);
  }
  if (pet.stage == STAGE_PRESENT) {
    snprintf(b, sizeof b, "Keep this at %d%% or more to open the present.", (int)HATCH_MIN);
    info_line(menu, b, 0xFFE27A);
  }

  // how to raise it
  ui_label(menu, "How to raise it", &lv_font_montserrat_18, 0xFFFFFF);
  if (bar == 0) {
    int feeds = (int)((100 - v) / FEED_PCT + 0.999f);
    snprintf(b, sizeof b, "Feed: +%g%% each.\n%d %s to fill it from here.", FEED_PCT, feeds, feeds == 1 ? "feeding" : "feedings");
    info_line(menu, b);
    snprintf(b, sizeof b, "Playing uses %g%% food.", PLAY_FOOD); info_line(menu, b, 0x9AA3B5);
    if (pet.stage == STAGE_PET || pet.stage == STAGE_PRESENT) { snprintf(b, sizeof b, "Wakes up hungry: food starts at %d%%.", (int)NIGHT_FLOOR); info_line(menu, b, 0x9AA3B5); }
  } else if (bar == 1) {
    snprintf(b, sizeof b, "Play: +%g%% each.", PLAY_FUN); info_line(menu, b);
    snprintf(b, sizeof b, "Pet Dash: +%d%% for every treat.", GAME_TREAT_FUN); info_line(menu, b);
    snprintf(b, sizeof b, "Math Time: +%d%% for every right answer.", GAME_TREAT_FUN); info_line(menu, b);
    snprintf(b, sizeof b, "Walking: +%g%% per 100 steps.", STEP_FUN * 100); info_line(menu, b);
    snprintf(b, sizeof b, "A bath: +%g%%.", CLEAN_FUN); info_line(menu, b);
  } else if (bar == 2) {
    float mins = (100 - v) / SLEEP_REST_PH * 60.0f;
    snprintf(b, sizeof b, "Sleep: +%g%% per hour (about 1%% every %d seconds).\nFull from here: about %d min of sleep.", SLEEP_REST_PH, (int)(3600 / SLEEP_REST_PH + 0.5f), (int)(mins + 0.5f));
    info_line(menu, b);
    snprintf(b, sizeof b, "Playing uses %g%% energy.\nBelow 15%% it is too tired to play; at 5%% it naps by itself.", PLAY_ENERGY);
    info_line(menu, b, 0x9AA3B5);
  } else {
    snprintf(b, sizeof b, "Clean: back to 100%% in one tap, plus %g%% fun.", CLEAN_FUN);
    info_line(menu, b);
  }
  ui_button(menu, "Close", 300, 46, 0x555B6B, on_menu_close);
}
static void on_bar_tap(lv_event_t* e) { if (!eventBusy) open_bar_info((int)(intptr_t)lv_event_get_user_data(e)); }

void pet_tile_build(lv_obj_t* tile) {
  petTile = tile; menu = NULL; card = NULL;
  petArt = NULL; havePres = false;                       // the face pointers are rebuilt by watch_rebuild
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
    lv_obj_t* hit = lv_obj_create(tile);                 // tap a bar for its details
    ui_plain(hit);
    lv_obj_set_size(hit, 156, 42);
    lv_obj_set_pos(hit, x - 6, y - 4);
    lv_obj_add_flag(hit, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(hit, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(hit, on_bar_tap, LV_EVENT_CLICKED, (void*)(intptr_t)i);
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
  watch_rebuild();
  pet_tile_build(petTile);
}

static void maybe_show_intro() {
  uint32_t now = hw_epoch();
  if (pet.stage == STAGE_PRESENT && pet.hatchSecs < 5 && now - pet.giftEpoch < 180 && introFor != pet.giftEpoch) {
    introFor = pet.giftEpoch;
    char ti[48], bo[160];
    if (kid_name()[0]) {
      snprintf(ti, sizeof ti, "Congrats, %s!", kid_name());
      snprintf(bo, sizeof bo, "You named your pet %s! Keep every bar at 90%% or more for about 3 hours and the present will open.", pet.name);
    } else {
      snprintf(ti, sizeof ti, "A present for you!");
      snprintf(bo, sizeof bo, "Take care of it. Keep Food, Fun, Energy and Clean at 90%% or more for about 3 hours and the present will open.");
    }
    make_card(ti, bo, "Got it", on_intro_ok, 0x2E9E5B);
    lv_obj_set_size(card, 340, 250);
  }
}


void pet_tile_intro() { maybe_show_intro(); }
