// First-run flow: swipe through the five animals, tap "Unwrap", and the chosen one
// pops out of a present.
#include "ui.h"
#include "ui_common.h"
#include "art.h"
#include "pet.h"
#include "hw.h"

static const float PICK_SCALE = 1.2f;       // pet size in the carousel
static const float PRESENT_SCALE = 1.2f;

static lv_obj_t *scr, *carousel, *title, *nameLbl, *blurbLbl, *unwrapBtn, *dots[PET_COUNT];
static PetType cur = PET_ALIEN;
static PresentArt present;
static lv_obj_t* homeBtn = NULL;

static void select_pet(int idx) {
  if (idx < 0) idx = 0;
  if (idx >= PET_COUNT) idx = PET_COUNT - 1;
  cur = (PetType)idx;
  lv_label_set_text(nameLbl, pet_species(cur));
  lv_label_set_text(blurbLbl, pet_blurb(cur));
  for (int i = 0; i < PET_COUNT; i++) {
    bool on = i == idx;
    lv_obj_set_style_bg_color(dots[i], lv_color_hex(on ? 0xFFFFFF : 0x444444), 0);
    lv_obj_set_size(dots[i], on ? 14 : 10, on ? 14 : 10);
  }
}

static void on_scroll(lv_event_t* e) {
  lv_obj_t* c = (lv_obj_t*)lv_event_get_target(e);
  int w = lv_obj_get_width(c);
  int idx = (lv_obj_get_scroll_x(c) + w / 2) / w;
  if (idx != (int)cur) select_pet(idx);
}

static void on_home(lv_event_t*) { ui_show_main(); }

static void on_present_opened(void*) {
  pet_adopt(cur, hw_epoch());
  art_set_mood(present.pet, MOOD_HAPPY);
  art_idle_bob(present.pet, 8, -(int)(96 * PRESENT_SCALE));
  lv_label_set_text_fmt(title, "Meet %s!", pet.name);
  lv_obj_set_style_text_color(title, lv_color_hex(0xFFE27A), 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 18);
  homeBtn = ui_button(scr, "Take me home", 240, 54, 0x2E9E5B, on_home);
  lv_obj_align(homeBtn, LV_ALIGN_BOTTOM_MID, 0, -16);
}

static void confetti_timer(lv_timer_t* t) {
  art_confetti(scr, 205, 300, 42);
  lv_timer_delete(t);
}

static void on_unwrap(lv_event_t*) {
  lv_obj_add_flag(carousel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(nameLbl, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(blurbLbl, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(unwrapBtn, LV_OBJ_FLAG_HIDDEN);
  for (int i = 0; i < PET_COUNT; i++) lv_obj_add_flag(dots[i], LV_OBJ_FLAG_HIDDEN);
  lv_label_set_text(title, "Unwrapping...");

  present = art_present_create(scr, cur, cur, PRESENT_SCALE);
  lv_obj_align(present.root, LV_ALIGN_BOTTOM_MID, 0, -74);
  art_present_open(&present, PRESENT_SCALE, on_present_opened, NULL);
  lv_timer_t* t = lv_timer_create(confetti_timer, 1050, NULL);
  lv_timer_set_repeat_count(t, 1);
}

void ui_show_picker() {
  ui_main_teardown();
  lv_obj_t* old = lv_screen_active();
  scr = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  homeBtn = NULL;

  title = ui_label(scr, "Choose your friend", &lv_font_montserrat_28, 0xFFFFFF);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 16);

  // swipe carousel
  const int CW = 410, CH = 300;
  carousel = lv_obj_create(scr);
  lv_obj_remove_style_all(carousel);
  lv_obj_set_size(carousel, CW, CH);
  lv_obj_set_pos(carousel, 0, 50);
  lv_obj_set_flex_flow(carousel, LV_FLEX_FLOW_ROW);
  lv_obj_set_scroll_snap_x(carousel, LV_SCROLL_SNAP_CENTER);
  lv_obj_add_flag(carousel, LV_OBJ_FLAG_SCROLL_ONE);
  lv_obj_set_scroll_dir(carousel, LV_DIR_HOR);
  lv_obj_set_scrollbar_mode(carousel, LV_SCROLLBAR_MODE_OFF);
  lv_obj_remove_flag(carousel, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_remove_flag(carousel, LV_OBJ_FLAG_SCROLL_ELASTIC);
  for (int i = 0; i < PET_COUNT; i++) {
    lv_obj_t* page = lv_obj_create(carousel);
    ui_plain(page);
    lv_obj_set_size(page, CW, CH);
    lv_obj_add_flag(page, LV_OBJ_FLAG_SNAPPABLE);
    lv_obj_add_flag(page, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_flag(page, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_t* shadow = lv_obj_create(page);
    ui_plain(shadow);
    lv_obj_set_size(shadow, 170, 20);
    lv_obj_set_style_radius(shadow, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(shadow, lv_color_hex(0x1A1A22), 0);
    lv_obj_set_style_bg_opa(shadow, LV_OPA_COVER, 0);
    lv_obj_align(shadow, LV_ALIGN_BOTTOM_MID, 0, -22);
    PetArt* art = art_pet_create(page, (PetType)i, PICK_SCALE);
    lv_obj_align(art->root, LV_ALIGN_CENTER, 0, -12);
    art_set_mood(art, MOOD_HAPPY);
    art_idle_bob(art, 6);
  }
  lv_obj_add_event_cb(carousel, on_scroll, LV_EVENT_SCROLL, NULL);

  nameLbl = ui_label(scr, "", &lv_font_montserrat_36, 0xFFFFFF);
  lv_obj_align(nameLbl, LV_ALIGN_TOP_MID, 0, 346);
  blurbLbl = ui_label(scr, "", &lv_font_montserrat_18, 0x9A9AA8);
  lv_obj_align(blurbLbl, LV_ALIGN_TOP_MID, 0, 392);

  for (int i = 0; i < PET_COUNT; i++) {
    dots[i] = lv_obj_create(scr);
    ui_plain(dots[i]);
    lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dots[i], LV_OPA_COVER, 0);
    lv_obj_set_pos(dots[i], 205 - (PET_COUNT * 24) / 2 + i * 24 + 6, 428);
  }
  unwrapBtn = ui_button(scr, "Unwrap me!", 240, 50, 0xD62828, on_unwrap);
  lv_obj_align(unwrapBtn, LV_ALIGN_BOTTOM_MID, 0, -14);
  select_pet(0);

  lv_screen_load_anim(scr, LV_SCR_LOAD_ANIM_FADE_ON, 250, 0, old != NULL && old != scr);
}
