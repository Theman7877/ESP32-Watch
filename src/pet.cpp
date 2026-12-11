#include "pet.h"
#include "hw.h"
#include <string.h>

PetState pet;
static const uint32_t MAGIC = 0x50455432;  // "PET2"

static const char* kSpecies[PET_COUNT] = {"Alien", "Elf", "Dog", "Cat", "Bunny"};
static const char* kNames[PET_COUNT]   = {"Blip", "Jingle", "Biscuit", "Mochi", "Clover"};
static const char* kBlurb[PET_COUNT]   = {"Curious space explorer", "Santa's tiny helper",
                                          "Loyal and always hungry", "Sleepy and a bit sassy",
                                          "Bouncy and shy"};
static const uint32_t kPaper[PET_COUNT] = {0x7C4DFF, 0x2E9E5B, 0x2F80ED, 0xEB5FA0, 0xF2B01E};

const char* pet_species(PetType t)       { return kSpecies[t]; }
const char* pet_default_name(PetType t)  { return kNames[t]; }
const char* pet_blurb(PetType t)         { return kBlurb[t]; }
uint32_t pet_present_color(PetType t)    { return kPaper[t]; }

static float clamp100(float v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }

void pet_load() {
  PetState tmp;
  if (hw_store_read("pet", &tmp, sizeof(tmp)) && tmp.magic == MAGIC) pet = tmp;
  else { memset(&pet, 0, sizeof(pet)); pet.magic = MAGIC; }
}
void pet_save() { hw_store_write("pet", &pet, sizeof(pet)); }

void pet_adopt(PetType t, uint32_t now) {
  memset(&pet, 0, sizeof(pet));
  pet.magic = MAGIC; pet.adopted = true; pet.type = t;
  strncpy(pet.name, pet_default_name(t), sizeof(pet.name) - 1);
  pet.full = 80; pet.happy = 90; pet.energy = 90; pet.clean = 100;
  pet.lastEpoch = pet.bornEpoch = now;
  pet_save();
}
void pet_release() { memset(&pet, 0, sizeof(pet)); pet.magic = MAGIC; pet_save(); }

void pet_tick(uint32_t now) {
  if (!pet.adopted) return;
  if (now <= pet.lastEpoch) { pet.lastEpoch = now; return; }
  float dt = (float)(now - pet.lastEpoch);
  if (dt > 48 * 3600) dt = 48 * 3600;          // never punish long gaps beyond 2 days
  pet.lastEpoch = now;
  const float h = dt / 3600.0f;
  pet.full  = clamp100(pet.full  - 6 * h);
  pet.happy = clamp100(pet.happy - 4 * h);
  pet.clean = clamp100(pet.clean - 3 * h);
  if (pet.sleeping) {
    pet.energy = clamp100(pet.energy + 25 * h);
    if (pet.energy >= 100) pet.sleeping = false;
  } else {
    pet.energy = clamp100(pet.energy - 3 * h);
    if (pet.energy <= 0) pet.sleeping = true;   // collapses into a nap
  }
}

void pet_walk(uint32_t steps) { pet.happy = clamp100(pet.happy + steps * 0.05f); }

bool pet_feed() {
  if (pet.sleeping || pet.full > 95) return false;
  pet.full = clamp100(pet.full + 25);
  return true;
}
bool pet_play() {
  if (pet.sleeping || pet.energy < 15) return false;
  pet.happy = clamp100(pet.happy + 20);
  pet.energy = clamp100(pet.energy - 10);
  pet.full = clamp100(pet.full - 5);
  return true;
}
void pet_clean() { pet.clean = 100; pet.happy = clamp100(pet.happy + 3); }
void pet_toggle_sleep() { pet.sleeping = !pet.sleeping; }

Mood pet_mood() {
  if (pet.sleeping) return MOOD_SLEEP;
  float m = pet.full;
  if (pet.happy < m) m = pet.happy;
  if (pet.clean < m) m = pet.clean;
  if (pet.energy < m) m = pet.energy;
  if (m < 30) return MOOD_SAD;
  if (pet.happy > 65 && m > 45) return MOOD_HAPPY;
  return MOOD_OK;
}
