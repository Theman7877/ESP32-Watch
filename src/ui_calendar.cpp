// Month calendar: today highlighted, tap a date for details about that day.
#include "ui.h"
#include "ui_common.h"
#include "hw.h"
#include "pet.h"
#include "events.h"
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

static int cardY, cardM, cardD;
static void show_day(int y, int m, int d);
static void rebuild_grid();
static void editor_done() { close_card(); rebuild_grid(); show_day(cardY, cardM, cardD); }
static void on_event_edit(lv_event_t* e) { ui_event_editor(tileRef, (int)(intptr_t)lv_event_get_user_data(e), cardY, cardM, cardD, editor_done); }
static void on_event_add(lv_event_t*) { ui_event_editor(tileRef, -1, cardY, cardM, cardD, editor_done); }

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
  int len = snprintf(body, sizeof body, "%d %s %d\n%s\nDay %d of %d  |  %d %s left in the year",
                     d, MONTH_NAMES[m - 1], y, rel, doy, total, total - doy, total - doy == 1 ? "day" : "days");
  if (const char* hol = holiday(y, m, d)) len += snprintf(body + len, sizeof body - len, "\n%s", hol);
  if (diff == 0) len += snprintf(body + len, sizeof body - len, "\nSteps so far: %u", (unsigned)hw_steps());
  if (pet.stage != STAGE_NONE) {
    if (sameDate(pet.giftEpoch, y, m, d)) len += snprintf(body + len, sizeof body - len, "\nYour present arrived today");
    if (sameDate(pet.bornEpoch, y, m, d) && pet.stage != STAGE_PRESENT) len += snprintf(body + len, sizeof body - len, "\n%s came out of the present!", pet.name);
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
  lv_obj_set_size(card, 350, LV_SIZE_CONTENT);
  lv_obj_set_style_max_height(card, 410, 0);
  lv_obj_align(card, LV_ALIGN_CENTER, 0, 4);
  lv_obj_set_style_bg_color(card, lv_color_hex(0x14161D), 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(card, 24, 0);
  lv_obj_set_style_border_width(card, 2, 0);
  lv_obj_set_style_border_color(card, lv_color_hex(0x4CC9F0), 0);
  lv_obj_add_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(card, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(card, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_all(card, 14, 0);
  lv_obj_set_style_pad_row(card, 8, 0);
  cardY = y; cardM = m; cardD = d;
  ui_back_register(card, [] { close_card(); });
  int idx[8], n = events_on_date(y, m, d, idx, 8);          // calendar events on this day
  for (int i = 0; i < n; i++) {
    Event* e = events_at(idx[i]);
    lv_obj_t* row = lv_obj_create(card);
    ui_plain(row);
    lv_obj_set_size(row, 316, 72);
    lv_obj_set_style_radius(row, 14, 0);
    lv_obj_set_style_bg_color(row, lv_color_hex(0x1E2230), 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(row, lv_color_hex(0x2B3040), LV_STATE_PRESSED);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(row, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(row, on_event_edit, LV_EVENT_CLICKED, (void*)(intptr_t)idx[i]);
    lv_obj_t* bar = lv_obj_create(row);
    ui_plain(bar);
    lv_obj_set_size(bar, 8, 44);
    lv_obj_align(bar, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_set_style_radius(bar, 3, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(ev_type_color(e->type)), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_t* nm = ui_label(row, e->name, strlen(e->name) > 12 ? &lv_font_montserrat_24 : &lv_font_montserrat_32, ev_type_color(e->type));
    lv_obj_align(nm, LV_ALIGN_LEFT_MID, 30, -10);
    lv_obj_t* ty = ui_label(row, e->type == EV_SCHOOL && e->noSchool ? "No school" : ev_type_name(e->type), &lv_font_montserrat_14, 0x8A91A0);
    lv_obj_align(ty, LV_ALIGN_LEFT_MID, 30, 20);
  }
  ui_label(card, title, n ? &lv_font_montserrat_24 : &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_t* b = ui_label(card, body, &lv_font_montserrat_16, 0xB4BAC8);
  lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(b, 300);
  lv_obj_set_style_text_align(b, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_line_space(b, 6, 0);

  lv_obj_t* br = lv_obj_create(card);                         // small Add next to a big Close
  ui_plain(br);
  lv_obj_remove_flag(br, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(br, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_set_size(br, 316, 54);
  lv_obj_set_flex_flow(br, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(br, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  bool canAdd = events_count() < EVENTS_MAX;
  if (canAdd) {
    lv_obj_t* a = ui_button(br, "+ Add", 108, 44, 0x2E5CB8, on_event_add);
    lv_obj_set_style_text_font(lv_obj_get_child(a, 0), &lv_font_montserrat_16, 0);
  }
  ui_button(br, "Close", canAdd ? 196 : 316, 54, 0x555B6B, on_close);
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
    uint8_t seen = 0;                                       // one coloured dot per event type on that day
    int idx[8], ne = events_on_date(viewY, viewM, d, idx, 8);
    for (int i = 0; i < ne; i++) seen |= (uint8_t)(1 << events_at(idx[i])->type);
    if (holiday(viewY, viewM, d)) seen |= (uint8_t)(1 << EV_HOLIDAY);
    int dots = 0;
    for (int t = 0; t < EV_TYPES; t++) if (seen & (1 << t)) dots++;
    int k = 0;
    for (int t = 0; t < EV_TYPES; t++) if (seen & (1 << t)) {
      lv_obj_t* dot = lv_obj_create(c);
      ui_plain(dot);
      lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_set_size(dot, 6, 6);
      lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
      lv_obj_set_style_bg_color(dot, lv_color_hex(ev_type_color(t)), 0);
      lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
      lv_obj_align(dot, LV_ALIGN_BOTTOM_MID, (k - (dots - 1) / 2.0f) * 9, -1);
      k++;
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

  lv_obj_t* prev = ui_button(tile, LV_SYMBOL_LEFT, 52, 44, 0x23262F, on_nav, (void*)(intptr_t)-1);
  lv_obj_align(prev, LV_ALIGN_TOP_LEFT, 46, 26);
  lv_obj_t* next = ui_button(tile, LV_SYMBOL_RIGHT, 52, 44, 0x23262F, on_nav, (void*)(intptr_t)1);
  lv_obj_align(next, LV_ALIGN_TOP_RIGHT, -46, 26);
  monthLbl = ui_label(tile, "", &lv_font_montserrat_24, 0xFFFFFF);
  lv_obj_align(monthLbl, LV_ALIGN_TOP_MID, 0, 36);

  grid = lv_obj_create(tile);
  ui_plain(grid);
  lv_obj_set_size(grid, 364, 34 + 6 * 46);
  lv_obj_align(grid, LV_ALIGN_TOP_MID, 0, 84);
  lv_obj_add_flag(grid, LV_OBJ_FLAG_EVENT_BUBBLE);
  lv_obj_add_flag(grid, LV_OBJ_FLAG_GESTURE_BUBBLE);

  hint = ui_label(tile, "Tap a date for details", &lv_font_montserrat_14, 0x6F7686);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, -66, -34);
  lv_obj_t* t = ui_button(tile, "Today", 100, 40, 0x2E5CB8, on_today);
  lv_obj_align(t, LV_ALIGN_BOTTOM_MID, 76, -22);
  rebuild_grid();
}
