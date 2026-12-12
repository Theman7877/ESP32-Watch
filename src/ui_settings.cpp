// Settings: a list (Time, Date, Brightness, Pets); each opens its own page with a Back button.
#include "ui.h"
#include "ui_common.h"
#include "hw.h"
#include "pet.h"
#include "sound.h"
#include <stdio.h>
#include <string.h>

typedef void (*PageFn)();
static lv_obj_t *tileRef, *page;
static void build_list();
static void page_datetime();

// ---------------------------------------------------------------- page scaffolding
static void (*backFn)();                                  // sub-pages of Pets go back to Pets, the rest to the list
static void on_back(lv_event_t*) {
  if (page) { lv_obj_delete(page); page = NULL; }
  if (backFn) { void (*f)() = backFn; backFn = NULL; f(); return; }
  build_list();                                           // refresh the values shown in the list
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
  lv_obj_t* b = ui_button(page, LV_SYMBOL_LEFT "  Back", 150, 58, 0x23262F, on_back);
  lv_obj_align(b, LV_ALIGN_TOP_LEFT, 30, 20);
  lv_obj_t* t = ui_label(page, title, strlen(title) > 8 ? &lv_font_montserrat_24 : &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 74, 34);
  ui_back_register(page, [] { on_back(NULL); });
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

// ---------------------------------------------------------------- Time
static lv_obj_t *hourR, *minR;
static void on_apply_time(lv_event_t*) {
  WTime t = hw_now();
  hw_set_time(t.y, t.mo, t.d, (int)lv_roller_get_selected(hourR), (int)lv_roller_get_selected(minR), 0);
  ui_refresh_clock();
  on_back(NULL);
}
static void page_time() {
  lv_obj_t* p = open_page("Time"); backFn = page_datetime;
  char hs[200] = {0}, ms[400] = {0};
  for (int i = 0, n = 0; i < 24; i++) n += snprintf(hs + n, sizeof hs - n, i ? "\n%02d" : "%02d", i);
  for (int i = 0, n = 0; i < 60; i++) n += snprintf(ms + n, sizeof ms - n, i ? "\n%02d" : "%02d", i);
  WTime now = hw_now();
  hourR = roller(p, hs, now.h, 120, true);
  minR  = roller(p, ms, now.mi, 120, true);
  lv_obj_align(hourR, LV_ALIGN_TOP_MID, -80, 120);
  lv_obj_align(minR, LV_ALIGN_TOP_MID, 80, 120);
  lv_obj_t* c = ui_label(p, ":", &lv_font_montserrat_48, 0xFFFFFF);
  lv_obj_align(c, LV_ALIGN_TOP_MID, 0, 160);
  lv_obj_t* a = ui_button(p, "Set time", 260, 60, 0x2E9E5B, on_apply_time);
  lv_obj_align(a, LV_ALIGN_TOP_MID, 0, 320);
}

// ---------------------------------------------------------------- Date
static lv_obj_t *monR, *dayR, *yearR;
static void on_apply_date(lv_event_t*) {
  WTime t = hw_now();
  int y = 2024 + (int)lv_roller_get_selected(yearR), m = (int)lv_roller_get_selected(monR) + 1;
  int d = (int)lv_roller_get_selected(dayR) + 1;
  static const int dm[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (d > dm[m - 1]) d = dm[m - 1];
  if (m == 2 && d == 29 && !((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) d = 28;
  hw_set_time(y, m, d, t.h, t.mi, t.s);
  ui_refresh_clock();
  on_back(NULL);
}
static void page_date() {
  lv_obj_t* p = open_page("Date"); backFn = page_datetime;
  static char mo[] = "Jan\nFeb\nMar\nApr\nMay\nJun\nJul\nAug\nSep\nOct\nNov\nDec";
  char ds[120] = {0}, ys[200] = {0};
  for (int i = 1, n = 0; i <= 31; i++) n += snprintf(ds + n, sizeof ds - n, i > 1 ? "\n%d" : "%d", i);
  for (int y = 2024, n = 0; y <= 2044; y++) n += snprintf(ys + n, sizeof ys - n, y > 2024 ? "\n%d" : "%d", y);
  WTime now = hw_now();
  monR  = roller(p, mo, now.mo - 1, 110, true);
  dayR  = roller(p, ds, now.d - 1, 90, true);
  yearR = roller(p, ys, now.y - 2024 < 0 ? 0 : now.y - 2024, 130, false);
  lv_obj_align(monR, LV_ALIGN_TOP_LEFT, 24, 120);
  lv_obj_align(dayR, LV_ALIGN_TOP_LEFT, 150, 120);
  lv_obj_align(yearR, LV_ALIGN_TOP_LEFT, 256, 120);
  lv_obj_t* a = ui_button(p, "Set date", 260, 60, 0x2E9E5B, on_apply_date);
  lv_obj_align(a, LV_ALIGN_TOP_MID, 0, 320);
}

// ---------------------------------------------------------------- Date & Time (one level deeper on purpose)
static void row(int y, const char* name, const char* value, PageFn fn, int h);
static void page_datetime() {
  lv_obj_t* p = open_page("Date & Time");
  WTime now = hw_now();
  static const char* mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  char a[24], b[24];
  snprintf(a, sizeof a, "%02d:%02d", now.h, now.mi);
  snprintf(b, sizeof b, "%d %s %d", now.d, mon[(now.mo - 1) % 12], now.y);
  lv_obj_t* save = tileRef; tileRef = p;
  row(104, "Time", a, page_time, 66);
  row(184, "Date", b, page_date, 66);
  tileRef = save;
  lv_obj_t* n = ui_label(p, "Tap one to change it.", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 270);
}

void ui_settings_datetime() { page_datetime(); }

// ---------------------------------------------------------------- Kid's name
static void kid_done(const char* name) {
  if (name) { kid_set_name(name); ui_rebuild_face(); }
  build_list();
}
static void pet_name_done(const char* name) {
  if (name) pet_set_name(name);
  build_list();
}
static void page_petname() {
  if (pet.stage != STAGE_PET) return;                       // only a hatched pet has a name
  ui_name_editor(tileRef, "Rename your pet", pet.type, pet.name, pet_name_done);
}
static void page_kid() { ui_name_editor(tileRef, "What's your name?", PET_COUNT, kid_name(), kid_done); }

// ---------------------------------------------------------------- Brightness
static lv_obj_t* brightLbl;
static void on_bright(lv_event_t* e) {
  int v = lv_slider_get_value((lv_obj_t*)lv_event_get_target(e));
  ui_set_brightness((uint8_t)v);
  lv_label_set_text_fmt(brightLbl, "%d%%", v * 100 / 255);
}
static void page_brightness() {
  lv_obj_t* p = open_page("Brightness");
  int v = ui_brightness();
  brightLbl = ui_label(p, "", &lv_font_montserrat_48, 0xFFD43B);
  lv_label_set_text_fmt(brightLbl, "%d%%", v * 100 / 255);
  lv_obj_align(brightLbl, LV_ALIGN_TOP_MID, 0, 130);
  lv_obj_t* sl = lv_slider_create(p);
  lv_obj_set_size(sl, 320, 16);
  lv_obj_align(sl, LV_ALIGN_TOP_MID, 0, 240);
  lv_slider_set_range(sl, 20, 255);
  lv_slider_set_value(sl, v, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(sl, lv_color_hex(0xFFD43B), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sl, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
  lv_obj_set_style_pad_all(sl, 10, LV_PART_KNOB);
  lv_obj_add_event_cb(sl, on_bright, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_t* note = ui_label(p, "The screen dims by itself when idle.", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(note, LV_ALIGN_TOP_MID, 0, 300);
}

// ---------------------------------------------------------------- shared bits for the pet/sound pages
static void fmt_hour(char* out, size_t n, int h) {
  int hh = h % 24;
  snprintf(out, n, "%d %s", hh % 12 == 0 ? 12 : hh % 12, hh < 12 ? "AM" : "PM");
}
static void set_toggle(lv_obj_t* b, const char* name, bool on) {
  char t[48]; snprintf(t, sizeof t, "%s: %s", name, on ? "On" : "Off");
  lv_label_set_text(lv_obj_get_child(b, 0), t);
  lv_obj_set_style_bg_color(b, lv_color_hex(on ? 0x2E9E5B : 0x3A3F4D), 0);
}
// "Label   [-]  value  [+]" on one row. tag identifies which value the buttons change.
typedef void (*StepFn)(int tag, int dir);
static StepFn stepFn;
static void on_step(lv_event_t* e) { int v = (int)(intptr_t)lv_event_get_user_data(e); stepFn(v >> 1, (v & 1) ? 1 : -1); }
static lv_obj_t* stepper(lv_obj_t* p, const char* label, int y, int tag) {
  lv_obj_t* l = ui_label(p, label, &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_align(l, LV_ALIGN_TOP_LEFT, 40, y + 14);
  lv_obj_t* m = ui_button(p, "-", 56, 50, 0x23262F, on_step, (void*)(intptr_t)(tag << 1));
  lv_obj_align(m, LV_ALIGN_TOP_LEFT, 160, y);
  lv_obj_t* v = ui_label(p, "", &lv_font_montserrat_24, 0xFFD43B);
  lv_obj_align(v, LV_ALIGN_TOP_LEFT, 226, y + 12);
  lv_obj_set_width(v, 80);
  lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t* pl = ui_button(p, "+", 56, 50, 0x23262F, on_step, (void*)(intptr_t)((tag << 1) | 1));
  lv_obj_align(pl, LV_ALIGN_TOP_LEFT, 314, y);
  return v;
}
static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void page_pets();
// ---------------------------------------------------------------- Sleep (bedtime + length)
static lv_obj_t *bedVal, *hrsVal, *sleepNote;
static void refresh_sleep() {
  char a[12], b[12], buf[64];
  fmt_hour(a, sizeof a, psettings.bedHour);
  fmt_hour(b, sizeof b, psettings.bedHour + psettings.sleepHours);
  lv_label_set_text(bedVal, a);
  lv_label_set_text_fmt(hrsVal, "%d h", psettings.sleepHours);
  snprintf(buf, sizeof buf, "Goes to bed at %s, wakes at %s", a, b);
  lv_label_set_text(sleepNote, buf);
}
static void sleep_step(int tag, int dir) {
  if (tag == 0) psettings.bedHour = (uint8_t)((psettings.bedHour + 24 + dir) % 24);
  else psettings.sleepHours = (uint8_t)clampi(psettings.sleepHours + dir, 1, 12);
  pet_settings_save();
  refresh_sleep();
}
static void page_sleep() {
  lv_obj_t* p = open_page("Sleep"); backFn = page_pets;
  stepFn = sleep_step;
  bedVal = stepper(p, "Bedtime", 120, 0);
  hrsVal = stepper(p, "Hours", 196, 1);
  sleepNote = ui_label(p, "", &lv_font_montserrat_16, 0x9AA3B5);
  lv_obj_align(sleepNote, LV_ALIGN_TOP_MID, 0, 276);
  lv_obj_t* n2 = ui_label(p, "Up to 12 hours. Wakes up hungry.", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(n2, LV_ALIGN_TOP_MID, 0, 306);
  refresh_sleep();
}

// ---------------------------------------------------------------- School Mode
static lv_obj_t *schoolBtn, *daysBtn, *startVal, *endVal;
static void refresh_school() {
  char a[12];
  set_toggle(schoolBtn, "School Mode", psettings.schoolOn);
  set_toggle(daysBtn, "Mon-Fri only", psettings.schoolWeekdays);
  fmt_hour(a, sizeof a, psettings.schoolStart); lv_label_set_text(startVal, a);
  fmt_hour(a, sizeof a, psettings.schoolEnd);   lv_label_set_text(endVal, a);
}
static void school_step(int tag, int dir) {
  if (tag == 0) psettings.schoolStart = (uint8_t)clampi(psettings.schoolStart + dir, 0, psettings.schoolEnd - 1);
  else psettings.schoolEnd = (uint8_t)clampi(psettings.schoolEnd + dir, psettings.schoolStart + 1, 24);
  pet_settings_save();
  refresh_school();
}
static void on_school(lv_event_t*) { psettings.schoolOn = !psettings.schoolOn; pet_settings_save(); refresh_school(); }
static void on_days(lv_event_t*)   { psettings.schoolWeekdays = !psettings.schoolWeekdays; pet_settings_save(); refresh_school(); }
static void page_school() {
  lv_obj_t* p = open_page("School"); backFn = page_pets;
  stepFn = school_step;
  schoolBtn = ui_button(p, "", 330, 56, 0x3A3F4D, on_school);
  lv_obj_align(schoolBtn, LV_ALIGN_TOP_MID, 0, 92);
  startVal = stepper(p, "Starts", 168, 0);
  endVal   = stepper(p, "Ends", 238, 1);
  daysBtn = ui_button(p, "", 330, 56, 0x3A3F4D, on_days);
  lv_obj_align(daysBtn, LV_ALIGN_TOP_MID, 0, 306);
  lv_obj_t* n = ui_label(p, "Your pet naps, makes no sounds,\nand needs much less care.", &lv_font_montserrat_14, 0x9AA3B5);
  lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 376);
  refresh_school();
}

// ---------------------------------------------------------------- Watch face
static lv_obj_t* faceBtn[2];
static void refresh_faces() {
  for (int i = 0; i < 2; i++) {
    bool on = ui_face_style() == i;
    lv_obj_set_style_bg_color(faceBtn[i], lv_color_hex(on ? 0x2E9E5B : 0x23262F), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(faceBtn[i], 0), lv_color_hex(on ? 0xFFFFFF : 0x9AA3B5), 0);
  }
}
static void on_face(lv_event_t* e) { ui_set_face_style((uint8_t)(intptr_t)lv_event_get_user_data(e)); refresh_faces(); }
static void page_face() {
  lv_obj_t* p = open_page("Watch face");
  static const char* names[2] = {"Analog clock", "Pet and big time"};
  for (int i = 0; i < 2; i++) {
    faceBtn[i] = ui_button(p, names[i], 330, 70, 0x23262F, on_face, (void*)(intptr_t)i);
    lv_obj_align(faceBtn[i], LV_ALIGN_TOP_MID, 0, 110 + i * 90);
  }
  refresh_faces();
  lv_obj_t* n = ui_label(p, "Swipe to the watch screen to see it.", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 300);
}

// ---------------------------------------------------------------- Sound
static lv_obj_t *soundBtn, *volLbl;
static void on_sound(lv_event_t*) { psettings.soundOn = !psettings.soundOn; pet_settings_save(); set_toggle(soundBtn, "Sound", psettings.soundOn); }
static void on_vol(lv_event_t* e) {
  psettings.volume = (uint8_t)lv_slider_get_value((lv_obj_t*)lv_event_get_target(e));
  lv_label_set_text_fmt(volLbl, "Volume  %d%%", psettings.volume);
}
static void on_vol_done(lv_event_t*) { pet_settings_save(); }
static void on_test(lv_event_t*) { snd_test(); }
static void page_sound() {
  lv_obj_t* p = open_page("Sound");
  soundBtn = ui_button(p, "", 330, 56, 0x3A3F4D, on_sound);
  lv_obj_align(soundBtn, LV_ALIGN_TOP_MID, 0, 96);
  set_toggle(soundBtn, "Sound", psettings.soundOn);
  volLbl = ui_label(p, "", &lv_font_montserrat_20, 0xFFFFFF);
  lv_label_set_text_fmt(volLbl, "Volume  %d%%", psettings.volume);
  lv_obj_align(volLbl, LV_ALIGN_TOP_LEFT, 40, 184);
  lv_obj_t* sl = lv_slider_create(p);
  lv_obj_set_size(sl, 310, 16);
  lv_obj_align(sl, LV_ALIGN_TOP_MID, 0, 232);
  lv_slider_set_range(sl, 10, 100);
  lv_slider_set_value(sl, psettings.volume, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(sl, lv_color_hex(0xFFD43B), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(sl, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
  lv_obj_set_style_pad_all(sl, 10, LV_PART_KNOB);
  lv_obj_add_event_cb(sl, on_vol, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_add_event_cb(sl, on_vol_done, LV_EVENT_RELEASED, NULL);
  lv_obj_t* t = ui_button(p, "Test sound", 220, 52, 0x2E5CB8, on_test);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 292);
  lv_obj_t* n = ui_label(p, "Your pet calls when it needs care.\nSilent in School Mode and while it sleeps.", &lv_font_montserrat_14, 0x9AA3B5);
  lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 366);
}

// ---------------------------------------------------------------- Game controls
static lv_obj_t* ctlBtn[3];
static void refresh_ctl() {
  for (int i = 0; i < 3; i++) {
    bool on = game_controls() == i;
    lv_obj_set_style_bg_color(ctlBtn[i], lv_color_hex(on ? 0x2E9E5B : 0x23262F), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(ctlBtn[i], 0), lv_color_hex(on ? 0xFFFFFF : 0x9AA3B5), 0);
  }
}
static void on_ctl(lv_event_t* e) { game_set_controls((uint8_t)(intptr_t)lv_event_get_user_data(e)); refresh_ctl(); }
static lv_obj_t* gradeBtn[9];
static void refresh_grade() {
  for (int i = 0; i < 9; i++) {
    bool on = math_grade() == i;
    lv_obj_set_style_bg_color(gradeBtn[i], lv_color_hex(on ? 0x2E5CB8 : 0x23262F), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(gradeBtn[i], 0), lv_color_hex(on ? 0xFFFFFF : 0x9AA3B5), 0);
  }
}
static void on_grade(lv_event_t* e) { math_set_grade((uint8_t)(intptr_t)lv_event_get_user_data(e)); refresh_grade(); }
static void page_math() {
  lv_obj_t* p = open_page("Math Game");
  lv_obj_t* h = ui_label(p, "Grade level for the questions", &lv_font_montserrat_18, 0xFFFFFF);
  lv_obj_align(h, LV_ALIGN_TOP_MID, 0, 92);
  for (int i = 0; i < 9; i++) {
    char b[4]; if (i == 0) snprintf(b, sizeof b, "K"); else snprintf(b, sizeof b, "%d", i);
    gradeBtn[i] = ui_button(p, b, 98, 66, 0x23262F, on_grade, (void*)(intptr_t)i);
    lv_obj_set_style_text_font(lv_obj_get_child(gradeBtn[i], 0), &lv_font_montserrat_28, 0);
    lv_obj_set_pos(gradeBtn[i], 40 + (i % 3) * 112, 130 + (i / 3) * 78);
  }
  refresh_grade();
  lv_obj_t* n = ui_label(p, "Kindergarten is counting and adding;\ngrade 8 has equations and roots.\nPlay > Math Time to try it.", &lv_font_montserrat_14, 0x9AA3B5);
  lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 380);
}

static void page_game() {
  lv_obj_t* p = open_page("Game"); backFn = page_pets;
  lv_obj_t* h = ui_label(p, "Pet Dash controls", &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_align(h, LV_ALIGN_TOP_LEFT, 40, 96);
  static const char* names[3] = {"Tap left / right", "Tilt your wrist", "Tilt (flipped)"};
  for (int i = 0; i < 3; i++) {
    ctlBtn[i] = ui_button(p, names[i], 330, 58, 0x23262F, on_ctl, (void*)(intptr_t)i);
    lv_obj_align(ctlBtn[i], LV_ALIGN_TOP_MID, 0, 132 + i * 70);
  }
  refresh_ctl();
  lv_obj_t* n = ui_label(p, "If tilting steers the wrong way,\nchoose Tilt (flipped).", &lv_font_montserrat_14, 0x9AA3B5);
  lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 350);
}

// ---------------------------------------------------------------- Pets (sub-menu)
static lv_obj_t* growBtn[4];
static lv_obj_t* newPetLbl;
static uint32_t armedAt = 0;
static void page_pets();
static void row(int y, const char* name, const char* value, void (*fn)(), int h = 68);

static const int GROW_OPTS[4] = {3, 5, 7, 0};
static void refresh_grow() {
  for (int i = 0; i < 4; i++) {
    bool on = psettings.growDays == GROW_OPTS[i];
    lv_obj_set_style_bg_color(growBtn[i], lv_color_hex(on ? 0x2E9E5B : 0x23262F), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(growBtn[i], 0), lv_color_hex(on ? 0xFFFFFF : 0x9AA3B5), 0);
  }
}
static void on_grow(lv_event_t* e) {
  psettings.growDays = (uint8_t)GROW_OPTS[(int)(intptr_t)lv_event_get_user_data(e)];
  pet_settings_save();
  refresh_grow();
}
static void on_new_pet(lv_event_t*) {
  if (armedAt && lv_tick_get() - armedAt < 3000) { armedAt = 0; pet_release(); ui_show_picker(); return; }
  armedAt = lv_tick_get();
  lv_label_set_text(newPetLbl, "Tap again to confirm");
  lv_timer_t* t = lv_timer_create([](lv_timer_t*) { if (page && armedAt) { armedAt = 0; lv_label_set_text(newPetLbl, "Get a new present"); } }, 3000, NULL);
  lv_timer_set_repeat_count(t, 1);
}

static void page_pets() {
  lv_obj_t* p = open_page("Pets");
  char a[12], b[12], sv[40], cv[40];
  fmt_hour(a, sizeof a, psettings.bedHour);
  snprintf(sv, sizeof sv, "%s, %dh", a, psettings.sleepHours);
  fmt_hour(a, sizeof a, psettings.schoolStart); fmt_hour(b, sizeof b, psettings.schoolEnd);
  if (psettings.schoolOn) snprintf(cv, sizeof cv, "%s-%s", a, b); else snprintf(cv, sizeof cv, "Off");
  // rows are created on the page itself
  lv_obj_t* save = tileRef; tileRef = p;
  const char* gc = game_controls() == 0 ? "Tap" : "Tilt";
  row(84,  "Sleep",       sv, page_sleep, 56);
  row(146, "School Mode", cv, page_school, 56);
  row(208, "Game",        gc, page_game, 56);
  tileRef = save;
  lv_obj_t* l2 = ui_label(p, "Time to grow", &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_align(l2, LV_ALIGN_TOP_LEFT, 40, 278);
  static const char* names[4] = {"3 days", "5 days", "7 days", "Never"};
  for (int i = 0; i < 4; i++) {
    growBtn[i] = ui_button(p, names[i], 76, 46, 0x23262F, on_grow, (void*)(intptr_t)i);
    lv_obj_align(growBtn[i], LV_ALIGN_TOP_LEFT, 40 + i * 82, 308);
  }
  refresh_grow();
  lv_obj_t* nb = ui_button(p, "", 320, 52, 0x8E2A2A, on_new_pet);
  newPetLbl = lv_obj_get_child(nb, 0);
  lv_label_set_text(newPetLbl, "Get a new present");
  lv_obj_align(nb, LV_ALIGN_BOTTOM_MID, 0, -28);
}

// ---------------------------------------------------------------- the list
static void on_row(lv_event_t* e) { ((PageFn)lv_event_get_user_data(e))(); }

static lv_obj_t* rowHost;                                  // set while building the scrolling main list
static void row(int y, const char* name, const char* value, PageFn fn, int h) {
  lv_obj_t* r = lv_obj_create(rowHost ? rowHost : tileRef);
  ui_plain(r);
  lv_obj_set_size(r, 370, h);
  lv_obj_set_pos(r, 20, y);
  lv_obj_set_style_radius(r, 18, 0);
  lv_obj_set_style_bg_color(r, lv_color_hex(0x15171D), 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(r, lv_color_hex(0x2B3040), LV_STATE_PRESSED);
  lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(r, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(r, on_row, LV_EVENT_CLICKED, (void*)fn);
  lv_obj_t* n = ui_label(r, name, &lv_font_montserrat_24, 0xFFFFFF);
  lv_obj_align(n, LV_ALIGN_LEFT_MID, 18, 0);
  lv_obj_t* ch = ui_label(r, LV_SYMBOL_RIGHT, &lv_font_montserrat_20, 0x6F7686);
  lv_obj_align(ch, LV_ALIGN_RIGHT_MID, -16, 0);
  lv_obj_t* v = ui_label(r, value, &lv_font_montserrat_18, 0x9AA3B5);
  lv_obj_align(v, LV_ALIGN_RIGHT_MID, -46, 0);
}

// ---------------------------------------------------------------- Days Until
static void on_days_go(lv_event_t*)  { ui_goto_days(); build_list(); }          // leave Settings back at its main list
static void on_days_cfg(lv_event_t*) { ui_goto_days(); ui_days_config(); build_list(); }
static void page_days() {
  lv_obj_t* p = open_page("Days Until");
  lv_obj_t* c = ui_button(p, "Choose what\nto show", 340, 100, 0x2E5CB8, on_days_cfg);
  lv_obj_set_style_text_font(lv_obj_get_child(c, 0), &lv_font_montserrat_28, 0);
  lv_obj_set_style_text_align(lv_obj_get_child(c, 0), LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(c, LV_ALIGN_TOP_MID, 0, 92);
  lv_obj_t* n = ui_label(p, "A countdown screen to Christmas,\nbirthdays and more. It lives between\nthe stopwatch and the calendar.", &lv_font_montserrat_16, 0xB8BFCC);
  lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 218);
  lv_obj_t* g = ui_button(p, "Take me there", 300, 56, 0x2E9E5B, on_days_go);
  lv_obj_align(g, LV_ALIGN_BOTTOM_MID, 0, -50);
}

static void build_list() {
  lv_obj_clean(tileRef);
  page = NULL;
  char hd[40];
  if (kid_name()[0]) snprintf(hd, sizeof hd, "%s's Settings", kid_name()); else snprintf(hd, sizeof hd, "Settings");
  lv_obj_t* t = ui_label(tileRef, hd, strlen(hd) > 14 ? &lv_font_montserrat_24 : &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 22);
  WTime now = hw_now();
  static const char* mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  char a[24], b[24], c[24], d[32], e[32];
  snprintf(a, sizeof a, "%02d:%02d", now.h, now.mi);
  snprintf(b, sizeof b, "%d %s %d", now.d, mon[(now.mo - 1) % 12], now.y);
  snprintf(c, sizeof c, "%d%%", ui_brightness() * 100 / 255);
  snprintf(d, sizeof d, "%s", psettings.soundOn ? "On" : "Off");
  snprintf(e, sizeof e, "%s", psettings.schoolOn ? "School on" : "Sleep, grow");
  lv_obj_t* lst = lv_obj_create(tileRef);                 // scrolls: there are more rows than fit
  lv_obj_remove_style_all(lst);
  lv_obj_set_size(lst, 410, 392);
  lv_obj_set_pos(lst, 0, 62);
  lv_obj_set_scroll_dir(lst, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(lst, LV_SCROLLBAR_MODE_OFF);
  lv_obj_add_flag(lst, LV_OBJ_FLAG_GESTURE_BUBBLE);
  rowHost = lst;
  row(10,  "Date & Time", a, page_datetime, 56);
  row(72,  "My name",     kid_name()[0] ? kid_name() : "Not set", page_kid, 56);
  row(134, "Pet name",    pet.stage == STAGE_PET ? pet.name : "No pet yet", page_petname, 56);
  row(196, "Watch face",  ui_face_style() ? "Pet" : "Analog", page_face, 56);
  row(258, "Days Until",  "", page_days, 56);
  row(320, "Brightness",  c, page_brightness, 56);
  row(382, "Sound",       d, page_sound, 56);
  {                                                       // quick on/off switch right in the list
    lv_obj_t* r = lv_obj_get_child(lst, -1);
    lv_obj_delete(lv_obj_get_child(r, 2));                // the "On"/"Off" text
    lv_obj_t* sw = lv_switch_create(r);
    lv_obj_set_size(sw, 60, 32);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, -46, 0);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0x3A3F4D), 0);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0x2E9E5B), (lv_style_selector_t)LV_PART_INDICATOR | LV_STATE_CHECKED);
    if (psettings.soundOn) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_flag(sw, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(sw, [](lv_event_t* e) {
      psettings.soundOn = lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED) ? 1 : 0;
      pet_settings_save();
    }, LV_EVENT_VALUE_CHANGED, NULL);
  }
  row(444, "Pets",        e, page_pets, 56);
  { char g[16]; if (math_grade() == 0) snprintf(g, sizeof g, "K"); else snprintf(g, sizeof g, "Grade %d", math_grade());
    row(506, "Math Game", g, page_math, 56); }
  rowHost = NULL;
}

void ui_build_settings(lv_obj_t* tile) {
  tileRef = tile; page = NULL;
  build_list();
}
