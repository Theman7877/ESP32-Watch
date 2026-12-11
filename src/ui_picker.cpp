// First-run flow: swipe through the five animals, tap "Unwrap", and the chosen one
// pops out of a present.
#include "ui.h"
#include "ui_common.h"
#include "art.h"
#include "pet.h"
#include "hw.h"

static const float PICK_SCALE = 1.2f;       // pet size in the carousel

static lv_obj_t *scr, *carousel, *title, *nameLbl, *blurbLbl, *unwrapBtn, *dots[PET_COUNT + 1];
static PetType cur = PET_ALIEN;
static int sel = 0;                         // 0..PET_COUNT-1 = a pet, PET_COUNT = Mystery
static PetType chosen = PET_ALIEN;          // what will really be adopted

static void select_pet(int idx) {
  if (idx < 0) idx = 0;
  if (idx > PET_COUNT) idx = PET_COUNT;
  sel = idx;
  if (idx < PET_COUNT) cur = (PetType)idx;
  lv_label_set_text(nameLbl, idx == PET_COUNT ? "Mystery" : pet_species(cur));
  lv_label_set_text(blurbLbl, idx == PET_COUNT ? "Who's inside? A surprise!" : pet_blurb(cur));
  for (int i = 0; i <= PET_COUNT; i++) {
    bool on = i == idx;
    lv_obj_set_style_bg_color(dots[i], lv_color_hex(on ? 0xFFFFFF : 0x444444), 0);
    lv_obj_set_size(dots[i], on ? 14 : 10, on ? 14 : 10);
  }
}

static void on_scroll(lv_event_t* e) {
  lv_obj_t* c = (lv_obj_t*)lv_event_get_target(e);
  int w = lv_obj_get_width(c);
  int idx = (lv_obj_get_scroll_x(c) + w / 2) / w;
  if (idx != sel) select_pet(idx);
}

static void named(const char* name) {
  if (!name) return;                                   // cancelled: stay on the picker
  pet_adopt(chosen, hw_epoch());                          // you receive it as a wrapped present
  pet_set_name(name);
  ui_show_main();
}
static void on_pick(lv_event_t*) {
  if (sel == PET_COUNT) {                              // Mystery: random, but never the pet you just had
    uint8_t last = 255; hw_store_read("lasttype", &last, 1);
    int pool[PET_COUNT], n = 0;
    for (int i = 0; i < PET_COUNT; i++) if (i != last) pool[n++] = i;
    chosen = (PetType)pool[(hw_epoch() + lv_tick_get()) % n];
    ui_name_editor(scr, "Name your surprise", chosen, "", named);
    return;
  }
  chosen = cur;
  ui_name_editor(scr, "Name your friend", cur, pet_random_name(cur, NULL), named);
}

static void kid_named(const char* name) {
  uint8_t one = 1;
  hw_store_write("kidasked", &one, 1);                 // asked once; skipping is fine
  if (name) kid_set_name(name);
}

void ui_show_picker() {
  ui_main_teardown();
  lv_obj_t* old = lv_screen_active();
  scr = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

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
  for (int i = 0; i <= PET_COUNT; i++) {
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
    if (i == PET_COUNT) {                                // Mystery: a wrapped box with a question mark
      static PresentArt pa;
      pa = art_present_create(page, PET_ALIEN, PET_ALIEN, 0.9f);
      lv_obj_align(pa.root, LV_ALIGN_CENTER, 0, -28);
      lv_obj_t* q = ui_label(page, "?", &lv_font_montserrat_36, 0x2A1566);
      lv_obj_align_to(q, pa.root, LV_ALIGN_BOTTOM_MID, 0, -14);
      continue;
    }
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

  for (int i = 0; i <= PET_COUNT; i++) {
    dots[i] = lv_obj_create(scr);
    ui_plain(dots[i]);
    lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dots[i], LV_OPA_COVER, 0);
    lv_obj_set_pos(dots[i], 205 - ((PET_COUNT + 1) * 24) / 2 + i * 24 + 6, 428);
  }
  unwrapBtn = ui_button(scr, "Pick this one!", 240, 50, 0xD62828, on_pick);
  lv_obj_align(unwrapBtn, LV_ALIGN_BOTTOM_MID, 0, -14);
  select_pet(0);

  lv_screen_load_anim(scr, LV_SCR_LOAD_ANIM_FADE_ON, 250, 0, old != NULL && old != scr);
  uint8_t asked = 0;
  hw_store_read("kidasked", &asked, 1);
  if (!asked && !kid_name()[0]) ui_name_editor(scr, "What's your name?", PET_COUNT, "", kid_named);
}
