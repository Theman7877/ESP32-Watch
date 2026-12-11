// Shared between the files that make up the main screen (ui_main, ui_watch, ui_pet, ui_tools). Not a public API.
#pragma once
#include "ui.h"
#include "pet.h"

enum { TILE_TOOLS, TILE_DAYS, TILE_CAL, TILE_WATCH, TILE_PET, TILE_SET, TILE_COUNT };

// ui_main.cpp
lv_timer_t* ui_track(lv_timer_t* t);          // timers made for the main screen, deleted when it is torn down
void        ui_goto_tile(int tile);           // animated jump (also wakes the screen)

// ui_watch.cpp: the watch face (analog, or big digital over the pet)
void watch_build(lv_obj_t* tile);
void watch_update();                          // call every tick
void watch_rebuild();                         // throw the face away and build it again (new pet stage, new style)
void watch_load_style();
void watch_pet_mood(Mood m);                  // the pet on the pet-face mirrors the pet tile
void watch_pet_blink();

// ui_pet.cpp: the pet tile
void pet_tile_build(lv_obj_t* tile);
void pet_tile_timer(lv_timer_t* t);           // 1 Hz
bool pet_tile_busy();                         // a menu or event card is up
void pet_tile_reset();                        // called when the main screen is (re)built
void pet_tile_intro();                        // first-run present intro, if due

// ui_tools.cpp: stopwatch / timer
void tools_build(lv_obj_t* tile);
