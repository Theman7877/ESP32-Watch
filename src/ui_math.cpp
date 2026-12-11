// Math Time: ten multiple-choice questions at the chosen grade level while the pet sits on screen, watching and "learning".
// Every right answer adds to the real Fun meter.
#include "ui.h"
#include "ui_common.h"
#include "hw.h"
#include "pet.h"
#include "art.h"
#include "sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int ROUNDS = 10;

// ---------------------------------------------------------------- grade setting
static uint8_t grade = 2;                                  // 0 = Kindergarten, 1..8
static bool loaded = false;
static void load() { if (loaded) return; loaded = true; hw_store_read("mathgrade", &grade, 1); if (grade > 8) grade = 2; }
uint8_t math_grade() { load(); return grade; }
void math_set_grade(uint8_t g) { load(); grade = g > 8 ? 8 : g; hw_store_write("mathgrade", &grade, 1); }
const char* math_grade_name(uint8_t g) {
  static const char* n[] = {"Kindergarten", "1st grade", "2nd grade", "3rd grade", "4th grade", "5th grade", "6th grade", "7th grade", "8th grade"};
  return n[g > 8 ? 8 : g];
}

// ---------------------------------------------------------------- questions
struct Q { char text[40]; int ans; int opt[4]; int right; };
static int rnd(int a, int b) { return a + rand() % (b - a + 1); }

static void make(Q& q, int gr) {
  int a, b, c, k = rnd(0, 9);
  q.text[0] = 0;
  switch (gr) {
    case 0:
      a = rnd(0, 5); b = rnd(0, 5);
      if (k < 6) { snprintf(q.text, sizeof q.text, "%d + %d", a, b); q.ans = a + b; }
      else { if (a < b) { int t = a; a = b; b = t; } snprintf(q.text, sizeof q.text, "%d - %d", a, b); q.ans = a - b; }
      break;
    case 1:
      a = rnd(1, 12); b = rnd(1, 20 - a);
      if (k < 5) { snprintf(q.text, sizeof q.text, "%d + %d", a, b); q.ans = a + b; }
      else { snprintf(q.text, sizeof q.text, "%d - %d", a + b, b); q.ans = a; }
      break;
    case 2:
      if (k < 5) { a = rnd(10, 70); b = rnd(5, 99 - a); snprintf(q.text, sizeof q.text, "%d + %d", a, b); q.ans = a + b; }
      else { a = rnd(30, 99); b = rnd(5, a - 5); snprintf(q.text, sizeof q.text, "%d - %d", a, b); q.ans = a - b; }
      break;
    case 3:
      if (k < 7) { a = rnd(2, 9); b = rnd(2, 9); snprintf(q.text, sizeof q.text, "%d x %d", a, b); q.ans = a * b; }
      else if (k < 9) { a = rnd(10, 60) * 10; b = rnd(10, 90) * 10; snprintf(q.text, sizeof q.text, "%d + %d", a, b); q.ans = a + b; }
      else { a = rnd(40, 90) * 10; b = rnd(10, 39) * 10; snprintf(q.text, sizeof q.text, "%d - %d", a, b); q.ans = a - b; }
      break;
    case 4:
      if (k < 4) { a = rnd(11, 25); b = rnd(3, 9); snprintf(q.text, sizeof q.text, "%d x %d", a, b); q.ans = a * b; }
      else if (k < 8) { b = rnd(3, 12); c = rnd(3, 12); snprintf(q.text, sizeof q.text, "%d / %d", b * c, b); q.ans = c; }
      else { a = rnd(120, 650); b = rnd(120, 340); snprintf(q.text, sizeof q.text, "%d + %d", a, b); q.ans = a + b; }
      break;
    case 5:
      if (k < 3) { a = rnd(12, 30); b = rnd(11, 19); snprintf(q.text, sizeof q.text, "%d x %d", a, b); q.ans = a * b; }
      else if (k < 6) { b = rnd(4, 12); c = rnd(12, 40); snprintf(q.text, sizeof q.text, "%d / %d", b * c, b); q.ans = c; }
      else if (k < 8) { a = rnd(2, 9); b = rnd(2, 9); c = rnd(2, 9); snprintf(q.text, sizeof q.text, "(%d + %d) x %d", a, b, c); q.ans = (a + b) * c; }
      else { a = rnd(100, 999); b = rnd(100, 999 - 0); if (b > a) { int t = a; a = b; b = t; } snprintf(q.text, sizeof q.text, "%d - %d", a, b); q.ans = a - b; }
      break;
    case 6:
      if (k < 3) { int p[] = {10, 20, 25, 50}; int base[] = {20, 40, 60, 80, 100, 200}; a = p[rnd(0, 3)]; b = base[rnd(0, 5)]; snprintf(q.text, sizeof q.text, "%d%% of %d", a, b); q.ans = a * b / 100; }
      else if (k < 6) { a = rnd(2, 9); b = rnd(2, 9); c = rnd(2, 9); snprintf(q.text, sizeof q.text, "%d + %d x %d", a, b, c); q.ans = a + b * c; }
      else if (k < 8) { a = rnd(-9, -1); b = rnd(2, 15); snprintf(q.text, sizeof q.text, "%d + %d", a, b); q.ans = a + b; }
      else { a = rnd(2, 12); snprintf(q.text, sizeof q.text, "%d^2", a); q.ans = a * a; }
      break;
    case 7:
      if (k < 3) { a = rnd(-9, -2); b = rnd(2, 9); snprintf(q.text, sizeof q.text, "%d x %d", a, b); q.ans = a * b; }
      else if (k < 5) { a = rnd(2, 12); b = rnd(a + 1, 25); snprintf(q.text, sizeof q.text, "%d - %d", a, b); q.ans = a - b; }
      else if (k < 8) { a = rnd(3, 20); b = rnd(a + 1, 50); snprintf(q.text, sizeof q.text, "n + %d = %d, n = ?", a, b); q.ans = b - a; }
      else { a = rnd(2, 9); b = rnd(3, 12); snprintf(q.text, sizeof q.text, "%d n = %d, n = ?", a, a * b); q.ans = b; }
      break;
    default:
      if (k < 4) { a = rnd(2, 9); b = rnd(1, 12); c = rnd(1, 9); snprintf(q.text, sizeof q.text, "%dn + %d = %d", a, c, a * b + c); q.ans = b; }
      else if (k < 6) { a = rnd(2, 15); snprintf(q.text, sizeof q.text, "sqrt(%d)", a * a); q.ans = a; }
      else if (k < 8) { a = rnd(2, 9); b = rnd(2, 9); snprintf(q.text, sizeof q.text, "%d^2 + %d^2", a, b); q.ans = a * a + b * b; }
      else { a = rnd(2, 5); b = rnd(2, 4); int p = 1; for (int i = 0; i < b; i++) p *= a; snprintf(q.text, sizeof q.text, "%d^%d", a, b); q.ans = p; }
  }
  // three believable wrong answers
  int cand[] = {q.ans + 1, q.ans - 1, q.ans + 2, q.ans - 2, q.ans + 10, q.ans - 10, q.ans + 5, q.ans - 5, q.ans * 2, q.ans + 3};
  int n = 0, w[3];
  for (int tries = 0; tries < 40 && n < 3; tries++) {
    int v = tries < 30 ? cand[rand() % 10] : q.ans + (tries - 29) * 4;
    if (v == q.ans || (gr < 6 && v < 0)) continue;
    bool dup = false; for (int i = 0; i < n; i++) if (w[i] == v) dup = true;
    if (!dup) w[n++] = v;
  }
  while (n < 3) w[n++] = q.ans + 20 + n;
  q.right = rnd(0, 3);
  for (int i = 0, wi = 0; i < 4; i++) q.opt[i] = i == q.right ? q.ans : w[wi++];
}

// ---------------------------------------------------------------- state
static struct {
  lv_obj_t *root, *prog, *score, *bar, *qBox, *qLbl, *bubble, *bubLbl, *btn[4], *card;
  PetArt* pet;
  Q q;
  int n, right, lastAns;
  bool locked;
  lv_timer_t *blink, *next;
  void (*onExit)(bool);
} m;

static void on_root_delete(lv_event_t*) {
  if (m.blink) lv_timer_delete(m.blink);
  if (m.next) lv_timer_delete(m.next);
  memset(&m, 0, sizeof m);
}
static void leave() {
  void (*cb)(bool) = m.onExit;
  pet_math_end();
  lv_obj_delete(m.root);
  if (cb) cb(false);
}

static void bubble(const char* txt, uint32_t col) {
  lv_label_set_text(m.bubLbl, txt);
  lv_obj_set_style_text_color(m.bubLbl, lv_color_hex(col), 0);
  lv_obj_center(m.bubLbl);
}
static void hud() {
  char b[24];
  snprintf(b, sizeof b, "Question %d of %d", m.n < ROUNDS ? m.n + 1 : ROUNDS, ROUNDS);
  lv_label_set_text(m.prog, b);
  snprintf(b, sizeof b, "%d " LV_SYMBOL_OK, m.right);
  lv_label_set_text(m.score, b);
  lv_bar_set_value(m.bar, m.n * 100 / ROUNDS, LV_ANIM_ON);
}

static void ask();
static void show_result();
static void on_next(lv_timer_t*) { m.next = NULL; if (m.n >= ROUNDS) show_result(); else ask(); }
static void later(uint32_t ms) {
  m.next = lv_timer_create(on_next, ms, NULL);
  lv_timer_set_repeat_count(m.next, 1);
}

static void on_answer(lv_event_t* e) {
  if (m.locked) return;
  m.locked = true;
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  bool ok = i == m.q.right;
  lv_obj_set_style_bg_color(m.btn[m.q.right], lv_color_hex(0x2E9E5B), 0);
  if (ok) {
    m.right++; pet_game_treat();
    snd_play(SND_TREAT);
    art_set_mood(m.pet, MOOD_HAPPY);
    art_jump(m.pet, 24, 2);
    art_sparkle(m.root, 250, 120, 34);
    bubble(LV_SYMBOL_OK, 0x7CFFB0);
  } else {
    lv_obj_set_style_bg_color(m.btn[i], lv_color_hex(0xB23A3A), 0);
    art_set_mood(m.pet, MOOD_OK);
    art_wiggle(m.pet);                                      // a puzzled little shake; the answer is shown in green
    bubble("hm?", 0xFFD43B);
  }
  m.n++;
  hud();
  later(ok ? 1100 : 1700);
}

static void ask() {
  m.locked = false;
  make(m.q, grade);
  lv_label_set_text(m.qLbl, m.q.text);
  lv_obj_set_style_text_font(m.qLbl, strlen(m.q.text) > 11 ? &lv_font_montserrat_28 : &lv_font_montserrat_36, 0);
  lv_obj_center(m.qLbl);
  for (int i = 0; i < 4; i++) {
    char b[16]; snprintf(b, sizeof b, "%d", m.q.opt[i]);
    lv_label_set_text(lv_obj_get_child(m.btn[i], 0), b);
    lv_obj_set_style_bg_color(m.btn[i], lv_color_hex(0x2B3A66), 0);
  }
  art_reset(m.pet); art_set_mood(m.pet, MOOD_OK); art_idle_bob(m.pet, 3);
  bubble("?", 0xFFFFFF);
  hud();
}

static void on_blink(lv_timer_t*) {                         // the pet keeps looking attentive
  lv_display_trigger_activity(NULL);                        // reading a question is not idle
  if (m.locked) return;
  art_blink(m.pet);
  if (rand() % 3 == 0) bubble(rand() % 2 ? "..." : "?", 0xFFFFFF);
}

static void on_quit(lv_event_t*) { leave(); }
static void on_done(lv_event_t*) { leave(); }
static void on_start(lv_event_t*) {
  for (int i = 0; i < 4; i++) lv_obj_remove_flag(m.btn[i], LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(m.qBox, LV_OBJ_FLAG_HIDDEN);
  lv_obj_delete(m.card); m.card = NULL; m.n = 0; m.right = 0; ask(); m.blink = lv_timer_create(on_blink, 2600, NULL); }

static lv_obj_t* make_card(const char* title, uint32_t border) {
  lv_obj_add_flag(m.qBox, LV_OBJ_FLAG_HIDDEN);
  for (int i = 0; i < 4; i++) lv_obj_add_flag(m.btn[i], LV_OBJ_FLAG_HIDDEN);
  lv_obj_t* c = lv_obj_create(m.root);
  ui_plain(c);
  lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(c, 340, 250);
  lv_obj_align(c, LV_ALIGN_BOTTOM_MID, 0, -40);
  lv_obj_set_style_bg_color(c, lv_color_hex(0x14161D), 0);
  lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(c, 26, 0);
  lv_obj_set_style_border_width(c, 2, 0);
  lv_obj_set_style_border_color(c, lv_color_hex(border), 0);
  lv_obj_t* t = ui_label(c, title, &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 16);
  return c;
}

static void show_result() {
  if (m.blink) { lv_timer_delete(m.blink); m.blink = NULL; }
  int fun = m.right * GAME_TREAT_FUN;
  char b[96];
  const char* who = kid_name()[0] ? kid_name() : "You";
  m.card = make_card(m.right == ROUNDS ? "Perfect!" : (m.right >= 7 ? "Great job!" : "Nice try!"), 0x4DA3FF);
  snprintf(b, sizeof b, "%s got %d of %d\n%s learned a lot!\nFun +%d", who, m.right, ROUNDS, pet.name, fun);
  lv_obj_t* l = ui_label(m.card, b, &lv_font_montserrat_20, 0xB4BAC8);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_line_space(l, 8, 0);
  lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 70);
  lv_obj_t* d = ui_button(m.card, "Done", 220, 54, 0x2E9E5B, on_done);
  lv_obj_align(d, LV_ALIGN_BOTTOM_MID, 0, -16);
  art_set_mood(m.pet, MOOD_HAPPY);
  art_jump(m.pet, 30, 3);
  if (m.right >= 7) { art_confetti(m.root, 205, 120, 18); snd_play(SND_LEARN); }
  bubble(m.right >= 7 ? LV_SYMBOL_OK : "!", 0x7CFFB0);
  lv_bar_set_value(m.bar, 100, LV_ANIM_ON);
}

// ---------------------------------------------------------------- build
void ui_math_open(lv_obj_t* parent, void (*on_exit)(bool)) {
  load();
  memset(&m, 0, sizeof m);
  m.onExit = on_exit;
  m.root = lv_obj_create(parent);
  ui_plain(m.root);
  lv_obj_remove_flag(m.root, LV_OBJ_FLAG_SCROLL_CHAIN);
  lv_obj_add_flag(m.root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(m.root, 410, 502);
  lv_obj_set_pos(m.root, 0, 0);
  lv_obj_set_style_bg_color(m.root, lv_color_hex(0x07101F), 0);
  lv_obj_set_style_bg_opa(m.root, LV_OPA_COVER, 0);
  lv_obj_add_event_cb(m.root, on_root_delete, LV_EVENT_DELETE, NULL);

  m.prog = ui_label(m.root, "", &lv_font_montserrat_16, 0xB4BAC8);
  lv_obj_set_pos(m.prog, 66, 22);
  m.score = ui_label(m.root, "", &lv_font_montserrat_20, 0x7CFFB0);
  lv_obj_align(m.score, LV_ALIGN_TOP_RIGHT, -66, 20);
  m.bar = lv_bar_create(m.root);                            // "Learning" bar fills as the pet picks things up
  lv_obj_set_size(m.bar, 280, 8);
  lv_obj_set_pos(m.bar, 65, 52);
  lv_bar_set_range(m.bar, 0, 100);
  lv_obj_set_style_bg_color(m.bar, lv_color_hex(0x1B2A44), 0);
  lv_obj_set_style_bg_color(m.bar, lv_color_hex(0x4DA3FF), LV_PART_INDICATOR);
  lv_obj_set_style_radius(m.bar, 4, 0);
  lv_obj_set_style_radius(m.bar, 4, LV_PART_INDICATOR);

  const int PX = 112;                                       // the pet sits up top, facing the question
  m.pet = art_pet_create(m.root, pet.type, PX / 200.0f);
  lv_obj_set_pos(m.pet->root, 205 - PX / 2, 70);
  art_set_mood(m.pet, MOOD_OK);
  art_idle_bob(m.pet, 3);
  m.bubble = lv_obj_create(m.root);                         // thought bubble
  ui_plain(m.bubble);
  lv_obj_remove_flag(m.bubble, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(m.bubble, 64, 44);
  lv_obj_set_pos(m.bubble, 272, 78);
  lv_obj_set_style_radius(m.bubble, 22, 0);
  lv_obj_set_style_bg_color(m.bubble, lv_color_hex(0x1B2A44), 0);
  lv_obj_set_style_bg_opa(m.bubble, LV_OPA_COVER, 0);
  m.bubLbl = ui_label(m.bubble, "?", &lv_font_montserrat_24, 0xFFFFFF);
  lv_obj_center(m.bubLbl);
  for (int i = 0; i < 2; i++) {                             // the little trail of bubbles to the pet
    lv_obj_t* d = lv_obj_create(m.root);
    ui_plain(d);
    lv_obj_set_size(d, 10 - i * 4, 10 - i * 4);
    lv_obj_set_pos(d, 262 - i * 12, 130 + i * 10 - 6 * i);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(d, lv_color_hex(0x1B2A44), 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
  }

  m.qBox = lv_obj_create(m.root);
  ui_plain(m.qBox);
  lv_obj_remove_flag(m.qBox, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(m.qBox, 340, 84);
  lv_obj_set_pos(m.qBox, 35, 196);
  lv_obj_set_style_radius(m.qBox, 22, 0);
  lv_obj_set_style_bg_color(m.qBox, lv_color_hex(0x14233D), 0);
  lv_obj_set_style_bg_opa(m.qBox, LV_OPA_COVER, 0);
  m.qLbl = ui_label(m.qBox, "", &lv_font_montserrat_36, 0xFFFFFF);
  lv_obj_center(m.qLbl);
  for (int i = 0; i < 4; i++) {
    m.btn[i] = ui_button(m.root, "", 164, 72, 0x2B3A66, on_answer, (void*)(intptr_t)i);
    lv_obj_set_style_text_font(lv_obj_get_child(m.btn[i], 0), &lv_font_montserrat_32, 0);
    lv_obj_set_pos(m.btn[i], 40 + (i % 2) * 174, 296 + (i / 2) * 82);
  }
  lv_obj_t* x = ui_button(m.root, LV_SYMBOL_CLOSE, 40, 36, 0x23262F, on_quit);
  lv_obj_set_pos(x, 20, 12);
  lv_obj_set_style_radius(x, LV_RADIUS_CIRCLE, 0);

  lv_label_set_text(m.qLbl, "Ready?");
  hud();
  m.card = make_card("Math Time!", 0x4DA3FF);
  char b[64]; snprintf(b, sizeof b, "%s will watch and learn\nwith you.\n%s questions", pet.name, math_grade_name(grade));
  lv_obj_t* l = ui_label(m.card, b, &lv_font_montserrat_20, 0xB4BAC8);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_line_space(l, 8, 0);
  lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 70);
  lv_obj_t* s = ui_button(m.card, "Start", 220, 54, 0x2E9E5B, [](lv_event_t* e) {
    on_start(e);
  });
  lv_obj_align(s, LV_ALIGN_BOTTOM_MID, 0, -16);
}
