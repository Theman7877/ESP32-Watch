#pragma once
void ui_start();         // picker if there is no pet yet, otherwise the main watch UI
void ui_show_picker();
void ui_show_main();
void ui_main_teardown();

// shared helpers between the UI files
#include <stdint.h>
#include <lvgl.h>
#include "pet.h"
uint8_t ui_brightness();
void    ui_set_brightness(uint8_t v);
void    ui_refresh_clock();
void    ui_build_calendar(lv_obj_t* tile);
void    ui_build_days(lv_obj_t* tile);
void    ui_settings_datetime();           // open Settings > Date & Time directly
void    ui_goto_days();                  // jump to the Days Until screen
void    ui_days_config();
void    ui_days_reset();                 // back to the plain list                // open its "what to show" picker
void    ui_days_tick();                  // call about once a second; refreshes when the date changes
void    ui_build_settings(lv_obj_t* tile);
uint8_t ui_face_style();                 // 0 = analog, 1 = pet face
void    ui_set_face_style(uint8_t s);

// Pet Dash
uint8_t game_controls();                 // 0 = tap, 1 = tilt, 2 = tilt (flipped)
void    game_set_controls(uint8_t c);
void    ui_game_open(lv_obj_t* parent, void (*on_exit)(bool wantTricks));   // picks Pet Dash or Math Time
void    ui_jacks_open(lv_obj_t* parent, void (*on_exit)(bool wantTricks));
void    ui_math_open(lv_obj_t* parent, void (*on_exit)(bool wantTricks));
uint8_t math_grade();                    // 0 = Kindergarten .. 8
void    math_set_grade(uint8_t g);
const char* math_grade_name(uint8_t g);

// Name editor: on-screen keyboard over `parent`. cb gets the typed name, or NULL if cancelled.
void    ui_rebuild_face();               // after the kid's name changes
void    ui_name_editor(lv_obj_t* parent, const char* title, PetType type, const char* initial, void (*cb)(const char* name));

// Events (calendar + Days Until). idx < 0 adds a new one on (y, mo, d). `done` runs after the editor closes.
// "Back" for overlay pages: swipe right from the left part of the screen, or press BOOT, runs the newest live handler.
void    ui_back_register(lv_obj_t* page, void (*fn)(void));   // valid while `page` exists; also stops it chaining swipes to the tileview
bool    ui_back();                                              // true if a handler ran
void    ui_event_editor(lv_obj_t* parent, int idx, int y, int mo, int d, void (*done)(void));
