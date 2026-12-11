// Watch face: analog dial with hands, or (face style 1) a big digital time and date over the pet.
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

static const char* DAYS[]   = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char* MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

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

void watch_update() {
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
  watch_update();
}

void watch_build(lv_obj_t* tile) {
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
  watch_update();
}


void watch_rebuild() {
  if (!watchTile) return;
  lv_obj_clean(watchTile);
  facePet = NULL; faceHasPres = false; hHand = NULL;
  watch_build(watchTile);
  lastSec = -1; watch_update();
}
void watch_load_style() { hw_store_read("face", &faceStyle, 1); if (faceStyle > 1) faceStyle = 0; }
void watch_pet_mood(Mood m) { if (facePet) art_set_mood(facePet, m); }
void watch_pet_blink() { if (facePet) art_blink(facePet); }
void ui_refresh_clock() { lastSec = -1; watch_update(); }
void ui_rebuild_face() { watch_rebuild(); }
uint8_t ui_face_style() { return faceStyle; }
void ui_set_face_style(uint8_t s) {
  if (s == faceStyle) return;
  faceStyle = s;
  hw_store_write("face", &faceStyle, 1);
  watch_rebuild();
}
