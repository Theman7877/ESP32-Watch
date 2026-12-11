#pragma once
#include <stdint.h>

enum PetType : uint8_t { PET_ALIEN, PET_ELF, PET_DOG, PET_CAT, PET_BUNNY, PET_COUNT };
enum Mood : uint8_t { MOOD_HAPPY, MOOD_OK, MOOD_SAD, MOOD_SLEEP };

struct PetState {
  uint32_t magic;
  bool     adopted;
  bool     sleeping;
  PetType  type;
  char     name[16];
  float    full, happy, energy, clean;   // 0..100, higher is better
  uint32_t lastEpoch;
  uint32_t bornEpoch;
};
extern PetState pet;

const char* pet_species(PetType t);
const char* pet_default_name(PetType t);
const char* pet_blurb(PetType t);
uint32_t    pet_present_color(PetType t);   // wrapping paper colour

void pet_load();
void pet_save();
void pet_adopt(PetType t, uint32_t nowEpoch);
void pet_release();                          // back to "no pet", for a new present
void pet_tick(uint32_t nowEpoch);
void pet_walk(uint32_t steps);               // steps make the pet happy
bool pet_feed();                             // false if refused (asleep / full)
bool pet_play();                             // false if refused (asleep / tired)
void pet_clean();
void pet_toggle_sleep();
Mood pet_mood();
