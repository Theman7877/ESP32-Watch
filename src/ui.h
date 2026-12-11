#pragma once
void ui_start();         // picker if there is no pet yet, otherwise the main watch UI
void ui_show_picker();
void ui_show_main();
void ui_main_teardown();

// shared helpers between the UI files
#include <stdint.h>
#include <lvgl.h>
uint8_t ui_brightness();
void    ui_set_brightness(uint8_t v);
void    ui_refresh_clock();
void    ui_build_calendar(lv_obj_t* tile);
void    ui_build_settings(lv_obj_t* tile);
uint8_t ui_face_style();                 // 0 = analog, 1 = pet face
void    ui_set_face_style(uint8_t s);
