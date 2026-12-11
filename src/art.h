// Vector-style pet and present artwork built from LVGL primitives (no bitmaps).
#pragma once
#include <lvgl.h>
#include "pet.h"

// Everything is designed on a 200x200 canvas and scaled.
struct PetArt {
  lv_obj_t* root;
  lv_obj_t* eye[2];
  lv_obj_t* mouth;
  lv_obj_t* tongue;
  lv_obj_t* zzz;
  PetType   type;
  Mood      mood;
  int       eyeOpen;       // transform_scale_y of the eyes, 256 = fully open
};

PetArt* art_pet_create(lv_obj_t* parent, PetType t, float scale);
void    art_set_mood(PetArt* a, Mood m);
void    art_blink(PetArt* a);
void    art_idle_bob(PetArt* a, int amplitude_px, int base_px = 0);  // endless gentle bobbing
void    art_jump(PetArt* a, int height_px, int times);  // happy hops
void    art_wiggle(PetArt* a);

// A wrapped present with a pet hidden inside. The root clips, so the pet is only visible
// once it rises above the box. Heights are in the 200-unit design space.
#define PRESENT_RISE 150
struct PresentArt {
  lv_obj_t* root;      // (200 x (200+RISE)) * scale
  lv_obj_t* lid;       // lid + bow
  PetArt*   pet;       // sits inside the box; translate_y(+190) hides it, translate_y(-96) shows it standing on the box
};
PresentArt art_present_create(lv_obj_t* parent, PetType paperFor, PetType inside, float scale);
void art_present_open(PresentArt* p, float scale, void (*done)(void*), void* user);

lv_obj_t* art_heart(lv_obj_t* parent, int size, uint32_t color);
void      art_confetti(lv_obj_t* parent, int cx, int cy, int count);
void      art_float_up(lv_obj_t* o, int dy, uint32_t ms);   // rise + fade, then delete
