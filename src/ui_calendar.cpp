// Month calendar: today highlighted, tap a date for details about that day.
#include "ui.h"
#include "ui_common.h"
#include "hw.h"
#include "pet.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

static const char* MONTH_NAMES[] = {"January", "February", "March", "April", "May", "June", "July",
                                    "August", "September", "October", "November", "December"};
static const char* DAY_NAMES[]   = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const char* DAY_INITIAL[] = {"S", "M", "T", "W", "T", "F", "S"};

static lv_obj_t *tileRef, *monthLbl, *grid, *card, *hint;
static int viewY, viewM;                        // month being shown
static lv_obj_t* cellObj[42];

// ---------------------------------------------------------------- date maths
static bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
static int  dim(int y, int m) { static const int d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; return m == 2 && leap(y) ? 29 : d[m - 1]; }
static int  dow(int y, int m, int d) {          // 0 = Sunday (Sakamoto)
  static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) y--;
  return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}
static int dayNumber(int y, int m, int d) {     // days since 1970-01-01 (civil-from-days inverse)
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int)doe - 719468;
}
static int dayOfYear(int y, int m, int d) { int n = d; for (int i = 1; i < m; i++) n += dim(y, i); return n; }

static const char* holiday(int y, int m, int d) {
  if (m == 1 && d == 1) return "New Year's Day";
  if (m == 2 && d == 14) return "Valentine's Day";
  if (m == 3 && d == 17) return "St. Patrick's Day";
  if (m == 7 && d == 4) return "Independence Day";
  if (m == 10 && d == 31) return "Halloween";
  if (m == 11 && dow(y, m, d) == 4 && d >= 22 && d <= 28) return "Thanksgiving";
  if (m == 12 && d == 24) return "Christmas Eve";
  if (m == 12 && d == 25) return "Christmas Day";
  if (m == 12 && d == 31) return "New Year's Eve";
  return NULL;
}

static bool sameDate(uint32_t epoch, int y, int m, int d) {
  if (!epoch) return false;
  time_t t = epoch; struct tm g; gmtime_r(&t, &g);
  return g.tm_year + 1900 == y && g.tm_mon + 1 == m && g.tm_mday == d;
}

// ---------------------------------------------------------------- info card
static void close_card() { if (card) { lv_obj_delete(card); card = NULL; } }
static void on_close(lv_event_t*) { close_card(); }

static void show_day(int y, int m, int d) {
  close_card();
  WTime now = hw_now();
  char title[48], body[420];
  int w = dow(y, m, d);
  snprintf(title, sizeof title, "%s", DAY_NAMES[w]);
  int diff = dayNumber(y, m, d) - dayNumber(now.y, now.mo, now.d);
  char rel[40];
  if (diff == 0) snprintf(rel, sizeof rel, "Today");
  else if (diff == 1) snprintf(rel, sizeof rel, "Tomorrow");
  else if (diff == -1) snprintf(rel, sizeof rel, "Yesterday");
  else if (diff > 0) snprintf(rel, sizeof rel, "In %d days", diff);
  else snprintf(rel, sizeof rel, "%d days ago", -diff);
  int doy = dayOfYear(y, m, d), total = leap(y) ? 366 : 365;
  int jan1 = dow(y, 1, 1);
  int len = snprintf(body, sizeof body, "%d %s %d\n%s\nDay %d of %d  |  Week %d  |  %d days left in the year",
                     d, MONTH_NAMES[m - 1], y, rel, doy, total, (doy - 1 + jan1) / 7 + 1, total - doy);
  if (const char* hol = holiday(y, m, d)) len += snprintf(body + len, sizeof body - len, "\n%s", hol);
  if (diff == 0) len += snprintf(body + len, sizeof body - len, "\nSteps so far: %u", (unsigned)hw_steps());
  if (pet.stage != STAGE_NONE) {
    if (sameDate(pet.giftEpoch, y, m, d)) len += snprintf(body + len, sizeof body - len, "\nYour present arrived today");
    if (sameDate(pet.bornEpoch, y, m, d) && pet.stage != STAGE_PRESENT) len += snprintf(body + len, sizeof body - len, "\n%s hatched!", pet.name);
    if (pet.stage == STAGE_PET && pet.bornEpoch) {
      int bd = (int)((long)dayNumber(y, m, d) - (long)(pet.bornEpoch / 86400u));
      int life = pet_life_days();
      if (bd >= 0 && (life == 0 || bd < life)) len += snprintf(body + len, sizeof body - len, "\n%s is on day %d", pet.name, bd + 1);
      if (life && bd == life) len += snprintf(body + len, sizeof body - len, "\n%s grows up around now", pet.name);
    }
  }
  (void)len;

  card = lv_obj_create(tileRef);
  ui_plain(card);
  lv_obj_set_size(card, 380, 330);
  lv_obj_align(card, LV_ALIGN_CENTER, 0, 10);
  lv_obj_set_style_bg_color(card, lv_color_hex(0x14161D), 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(card, 24, 0);
  lv_obj_set_style_border_width(card, 2, 0);
  lv_obj_set_style_border_color(card, lv_color_hex(0x4CC9F0), 0);
  lv_obj_t* t = ui_label(card, title, &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 16);
  lv_obj_t* b = ui_label(card, body, &lv_font_montserrat_18, 0xB4BAC8);
  lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(b, 340);
  lv_obj_set_style_text_align(b, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_line_space(b, 8, 0);
  lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 62);
  lv_obj_t* k = ui_button(card, "Close", 220, 50, 0x555B6B, on_close);
  lv_obj_align(k, LV_ALIGN_BOTTOM_MID, 0, -14);
}

// ---------------------------------------------------------------- grid
static void on_cell(lv_event_t* e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e);
  show_day(viewY, viewM, d);
}

static void rebuild_grid() {
  lv_obj_clean(grid);
  lv_label_set_text_fmt(monthLbl, "%s %d", MONTH_NAMES[viewM - 1], viewY);
  WTime now = hw_now();
  int first = dow(viewY, viewM, 1), days = dim(viewY, viewM);
  const int CW = 52, CH = 46;
  for (int i = 0; i < 7; i++) {
    lv_obj_t* l = ui_label(grid, DAY_INITIAL[i], &lv_font_montserrat_18, i == 0 ? 0xFF8A80 : 0x7C8396);
    lv_obj_set_pos(l, i * CW + CW / 2 - 6, 0);
  }
  for (int d = 1; d <= days; d++) {
    int slot = first + d - 1, col = slot % 7, row = slot / 7;
    bool today = viewY == now.y && viewM == now.mo && d == now.d;
    lv_obj_t* c = lv_obj_create(grid);
    ui_plain(c);
    lv_obj_set_size(c, CW - 6, CH - 6);
    lv_obj_set_pos(c, col * CW + 3, 34 + row * CH + 3);
    lv_obj_set_style_radius(c, 14, 0);
    lv_obj_set_style_bg_opa(c, today ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(c, lv_color_hex(0xFFD43B), 0);
    lv_obj_set_style_bg_color(c, lv_color_hex(0x2B3040), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(c, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(c, on_cell, LV_EVENT_CLICKED, (void*)(intptr_t)d);
    char n[4]; snprintf(n, sizeof n, "%d", d);
    lv_obj_t* l = ui_label(c, n, &lv_font_montserrat_20, today ? 0x000000 : (col == 0 ? 0xFF8A80 : 0xFFFFFF));
    lv_obj_center(l);
    if (holiday(viewY, viewM, d)) {                         // little dot under holiday dates
      lv_obj_t* dot = lv_obj_create(c);
      ui_plain(dot);
      lv_obj_set_size(dot, 6, 6);
      lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
      lv_obj_set_style_bg_color(dot, lv_color_hex(today ? 0xD6457A : 0xFF6B8B), 0);
      lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
      lv_obj_align(dot, LV_ALIGN_BOTTOM_MID, 0, -1);
    }
  }
}

static void on_nav(lv_event_t* e) {
  int dlt = (int)(intptr_t)lv_event_get_user_data(e);
  viewM += dlt;
  if (viewM < 1) { viewM = 12; viewY--; }
  if (viewM > 12) { viewM = 1; viewY++; }
  close_card();
  rebuild_grid();
}
static void on_today(lv_event_t*) {
  WTime now = hw_now();
  viewY = now.y; viewM = now.mo;
  close_card();
  rebuild_grid();
}

void ui_build_calendar(lv_obj_t* tile) {
  tileRef = tile; card = NULL;
  WTime now = hw_now();
  viewY = now.y; viewM = now.mo;

  lv_obj_t* prev = ui_button(tile, LV_SYMBOL_LEFT, 64, 48, 0x23262F, on_nav, (void*)(intptr_t)-1);
  lv_obj_align(prev, LV_ALIGN_TOP_LEFT, 20, 14);
  lv_obj_t* next = ui_button(tile, LV_SYMBOL_RIGHT, 64, 48, 0x23262F, on_nav, (void*)(intptr_t)1);
  lv_obj_align(next, LV_ALIGN_TOP_RIGHT, -20, 14);
  monthLbl = ui_label(tile, "", &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(monthLbl, LV_ALIGN_TOP_MID, 0, 22);

  grid = lv_obj_create(tile);
  ui_plain(grid);
  lv_obj_set_size(grid, 364, 34 + 6 * 46);
  lv_obj_align(grid, LV_ALIGN_TOP_MID, 0, 76);
  lv_obj_add_flag(grid, LV_OBJ_FLAG_EVENT_BUBBLE);
  lv_obj_add_flag(grid, LV_OBJ_FLAG_GESTURE_BUBBLE);

  hint = ui_label(tile, "Tap a date for details", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, -70, -26);
  lv_obj_t* t = ui_button(tile, "Today", 110, 40, 0x2E5CB8, on_today);
  lv_obj_align(t, LV_ALIGN_BOTTOM_MID, 100, -14);
  rebuild_grid();
}
