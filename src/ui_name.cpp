// Name editor: a text box, "Surprise me", and an on-screen keyboard.
#include "ui.h"
#include "ui_common.h"
#include "pet.h"
#include <string.h>

static struct {
  lv_obj_t *root, *ta, *kb;
  PetType type;
  void (*cb)(const char*);
} n;

static void finish(bool ok) {
  char buf[32] = "";
  if (ok) strncpy(buf, lv_textarea_get_text(n.ta), sizeof buf - 1);
  void (*cb)(const char*) = n.cb;
  lv_obj_delete(n.root);
  memset(&n, 0, sizeof n);
  if (cb) cb(ok ? buf : NULL);
}
static void on_done(lv_event_t*) { finish(true); }
static void on_back(lv_event_t*) { finish(false); }
static void on_kb(lv_event_t* e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_READY) finish(true);
  else if (c == LV_EVENT_CANCEL) finish(false);
}
static void on_surprise(lv_event_t*) {
  lv_textarea_set_text(n.ta, pet_random_name(n.type, lv_textarea_get_text(n.ta)));
}
static void on_text(lv_event_t*) {                                       // capital letter first, then lower case
  bool empty = lv_textarea_get_text(n.ta)[0] == 0;
  lv_keyboard_set_mode(n.kb, empty ? LV_KEYBOARD_MODE_TEXT_UPPER : LV_KEYBOARD_MODE_TEXT_LOWER);
}

void ui_name_editor(lv_obj_t* parent, const char* title, PetType type, const char* initial, void (*cb)(const char*)) {
  memset(&n, 0, sizeof n);
  n.type = type; n.cb = cb;
  n.root = lv_obj_create(parent);
  ui_plain(n.root);
  lv_obj_remove_flag(n.root, LV_OBJ_FLAG_SCROLL_CHAIN);
  lv_obj_add_flag(n.root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(n.root, 410, 502);
  lv_obj_set_pos(n.root, 0, 0);
  lv_obj_set_style_bg_color(n.root, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(n.root, LV_OPA_COVER, 0);

  ui_back_register(n.root, [] { finish(false); });
  lv_obj_t* t = ui_label(n.root, title, &lv_font_montserrat_24, 0xFFFFFF);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 16);

  n.ta = lv_textarea_create(n.root);
  lv_obj_set_size(n.ta, 320, 54);
  lv_obj_align(n.ta, LV_ALIGN_TOP_MID, 0, 56);
  lv_textarea_set_one_line(n.ta, true);
  lv_textarea_set_max_length(n.ta, 12);
  lv_textarea_set_accepted_chars(n.ta, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz '-");
  lv_obj_set_style_text_font(n.ta, &lv_font_montserrat_28, 0);
  lv_obj_set_style_text_color(n.ta, lv_color_hex(0xFFD43B), 0);
  lv_obj_set_style_text_align(n.ta, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_bg_color(n.ta, lv_color_hex(0x15171D), 0);
  lv_obj_set_style_border_color(n.ta, lv_color_hex(0x2E5CB8), 0);
  lv_obj_set_style_radius(n.ta, 14, 0);
  lv_textarea_set_text(n.ta, initial);
  lv_obj_add_event_cb(n.ta, on_text, LV_EVENT_VALUE_CHANGED, NULL);

  bool kid = type == PET_COUNT;                                            // asking for the child's own name
  lv_obj_t* b1 = ui_button(n.root, kid ? "Skip" : "Back", 88, 46, 0x555B6B, on_back);
  lv_obj_align(b1, LV_ALIGN_TOP_LEFT, 40, 124);
  if (!kid) {
    lv_obj_t* b2 = ui_button(n.root, "Surprise me", 140, 46, 0x5B5BD6, on_surprise);
    lv_obj_align(b2, LV_ALIGN_TOP_MID, 0, 124);
  }
  lv_obj_t* b3 = ui_button(n.root, "Done", 88, 46, 0x2E9E5B, on_done);
  lv_obj_align(b3, LV_ALIGN_TOP_RIGHT, -40, 124);

  n.kb = lv_keyboard_create(n.root);
  lv_obj_set_size(n.kb, 350, 282);
  lv_obj_align(n.kb, LV_ALIGN_BOTTOM_MID, 0, -30);
  lv_keyboard_set_textarea(n.kb, n.ta);
  lv_obj_set_style_bg_color(n.kb, lv_color_hex(0x000000), 0);
  lv_obj_set_style_border_width(n.kb, 0, 0);
  lv_obj_set_style_pad_all(n.kb, 0, 0);
  lv_obj_set_style_text_font(n.kb, &lv_font_montserrat_20, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(n.kb, lv_color_hex(0x23262F), LV_PART_ITEMS);
  lv_obj_set_style_text_color(n.kb, lv_color_hex(0xFFFFFF), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(n.kb, lv_color_hex(0x2E5CB8), (lv_style_selector_t)LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_shadow_width(n.kb, 0, LV_PART_ITEMS);
  lv_obj_add_event_cb(n.kb, on_kb, LV_EVENT_ALL, NULL);
  on_text(NULL);
}
