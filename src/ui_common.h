#pragma once
#include <lvgl.h>

static inline lv_obj_t* ui_label(lv_obj_t* p, const char* txt, const lv_font_t* f, uint32_t col) {
  lv_obj_t* l = lv_label_create(p);
  lv_label_set_text(l, txt);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(col), 0);
  return l;
}

static inline lv_obj_t* ui_button(lv_obj_t* p, const char* txt, int w, int h, uint32_t bg,
                                  lv_event_cb_t cb, void* user = NULL) {
  lv_obj_t* b = lv_button_create(p);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(b, 18, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_bg_color(b, lv_color_darken(lv_color_hex(bg), 60), LV_STATE_PRESSED);
  lv_obj_t* l = ui_label(b, txt, &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
  return b;
}

static inline void ui_plain(lv_obj_t* o) {
  lv_obj_remove_style_all(o);
  lv_obj_remove_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE));
}
