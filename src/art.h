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
  float     scale;
};

PetArt* art_pet_create(lv_obj_t* parent, PetType t, float scale);
void    art_set_mood(PetArt* a, Mood m);
void    art_blink(PetArt* a);
void    art_idle_bob(PetArt* a, int amplitude_px, int base_px = 0);  // endless gentle bobbing
void    art_jump(PetArt* a, int height_px, int times);                // happy hops
void    art_wiggle(PetArt* a);
void    art_reset(PetArt* a);                                         // cancel every running animation, back to rest pose

// ---- actions
enum { FOOD_APPLE, FOOD_COOKIE, FOOD_CANDY, FOOD_COUNT };
lv_obj_t* art_food(lv_obj_t* parent, int kind, int size_px);
// Food flies from the top of `fx` into the pet's mouth; the pet chews.
void     art_pet_eat(PetArt* a, lv_obj_t* fx, int kind, int food_px);
uint32_t art_dance(PetArt* a);                                        // returns duration (ms)
uint32_t art_trick(PetArt* a, Trick t, bool fumble);                  // returns duration (ms)
void     art_grow(PetArt* a);
void     art_flee(lv_obj_t* o, int dx, uint32_t ms);                  // hop/scoot off to the side, then hide

// ---- the present
// A wrapped present with a pet hidden inside. The root clips, so the pet is only visible once it
// rises above the box. Heights are in the 200-unit design space.
#define PRESENT_RISE 110
struct PresentArt {
  lv_obj_t* root;      // (200 x (200+rise)) * scale
  lv_obj_t* lid;       // lid + bow
  PetArt*   pet;       // hidden inside; translate_y(+215) hides it, translate_y(-96) stands it on the box
  int       rise;
  float     scale;
};
PresentArt art_present_create(lv_obj_t* parent, PetType paperFor, PetType inside, float scale,
                              int rise = PRESENT_RISE);
void art_present_open(PresentArt* p, void (*done)(void*), void* user);   // shake, lid pops, pet springs out
void art_present_feed(PresentArt* p, int foodKind);                      // lid lifts, food drops in, lid closes
void art_present_wiggle(PresentArt* p, int strength = 0);                // "something moved inside!"; strength 0..100
void art_present_peek(PresentArt* p);                                    // the pet's head pokes out of the box, bobbing
void art_present_reset(PresentArt* p);

// ---- bits and bobs
lv_obj_t* art_heart(lv_obj_t* parent, int size, uint32_t color);
void      art_confetti(lv_obj_t* parent, int cx, int cy, int count);
void      art_notes(lv_obj_t* parent, int cx, int cy, int count);         // floating music notes
void      art_sparkle(lv_obj_t* parent, int cx, int cy, int size);       // twinkle that fades by itself
void      art_zzz(lv_obj_t* parent, int cx, int cy);                      // one floating "z"
void      art_float_up(lv_obj_t* o, int dy, uint32_t ms);                 // rise + fade, then delete
