#include "pet.h"
#include "hw.h"
#include "events.h"
#include <string.h>
#include <stdlib.h>

PetState pet;
static char g_kid[16];
PetSettings psettings = {2, 20, 10, 5, 0, 8, 15, 1, 1, 60};
static const uint32_t MAGIC = 0x50455433;  // "PET3"
static bool g_night = false, g_school = false, g_schedKnown = false;

static const char* kSpecies[PET_COUNT] = {"Alien", "Elf", "Dog", "Cat", "Bunny"};
static const char* kNames[PET_COUNT]   = {"Blip", "Jingle", "Biscuit", "Mochi", "Clover"};
static const char* kBlurb[PET_COUNT]   = {"Curious space explorer", "Santa's tiny helper",
                                          "Loyal and always hungry", "Sleepy and a bit sassy",
                                          "Bouncy and shy"};
static const uint32_t kPaper[PET_COUNT] = {0x7C4DFF, 0x2E9E5B, 0x2F80ED, 0xEB5FA0, 0xF2B01E};
static const char* kTricks[TRICK_COUNT] = {"Spin", "Bow", "Roll", "Backflip", "Moonwalk",
                                           "Handstand", "Jump", "Cartwheel"};

const char* pet_species(PetType t)       { return kSpecies[t]; }
const char* pet_default_name(PetType t)  { return kNames[t]; }
const char* pet_blurb(PetType t)         { return kBlurb[t]; }
uint32_t pet_present_color(PetType t)    { return kPaper[t]; }
const char* trick_name(Trick t)          { return kTricks[t]; }

static float clamp100(float v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }

void pet_load() {
  pet_settings_load();
  PetState tmp;
  memset(&tmp, 0, sizeof tmp);
  size_t have = hw_store_read_prefix("pet", &tmp, sizeof tmp);   // an older, shorter save still loads
  if (have >= sizeof(uint32_t) && tmp.magic == MAGIC) pet = tmp;
  else { memset(&pet, 0, sizeof(pet)); pet.magic = MAGIC; }
}
void pet_settings_load() {
  hw_store_read("kidname", g_kid, sizeof g_kid); g_kid[sizeof g_kid - 1] = 0;
  PetSettings s;
  if (hw_store_read("psettings2", &s, sizeof(s)) && s.version == 2 && s.bedHour <= 23 &&
      s.sleepHours >= 1 && s.sleepHours <= 12 && (s.growDays == 3 || s.growDays == 5 || s.growDays == 7 || s.growDays == 0) &&
      s.schoolStart <= 23 && s.schoolEnd >= 1 && s.schoolEnd <= 24 && s.volume >= 10 && s.volume <= 100) psettings = s;
}
const char* kid_name() { return g_kid; }
void kid_set_name(const char* name) {
  while (*name == ' ') name++;
  size_t n = strlen(name);
  if (n > sizeof g_kid - 1) n = sizeof g_kid - 1;
  while (n && name[n - 1] == ' ') n--;
  memcpy(g_kid, name, n); g_kid[n] = 0;
  hw_store_write("kidname", g_kid, sizeof g_kid);
}
void pet_settings_save() { hw_store_write("psettings2", &psettings, sizeof(psettings)); }
int pet_life_days() { return psettings.growDays; }

void pet_save() { hw_store_write("pet", &pet, sizeof(pet)); }

void pet_adopt(PetType t, uint32_t now) {
  memset(&pet, 0, sizeof(pet));
  pet.magic = MAGIC; pet.adopted = true; pet.type = t; pet.stage = STAGE_PRESENT;
  strncpy(pet.name, pet_default_name(t), sizeof(pet.name) - 1);
  pet.full = pet.happy = pet.energy = pet.clean = 100;
  pet.lastEpoch = pet.giftEpoch = now;
  pet_save();
}

void pet_hatch(uint32_t now) {
  pet.stage = STAGE_PET;
  pet.bornEpoch = now;
  pet.sleeping = false;
  pet.hatchSecs = HATCH_SECS;
  pet.happy = 100;
  pet_save();
}

void pet_release() {
  if (pet.stage != STAGE_NONE) { uint8_t t = (uint8_t)pet.type; hw_store_write("lasttype", &t, 1); }   // Mystery never repeats this one
  memset(&pet, 0, sizeof(pet)); pet.magic = MAGIC; pet_save();
}

bool pet_is_night() { return g_night; }
bool pet_is_school() { return g_school; }

void pet_update_schedule(int hour, int wday) {
  bool night = ((hour - psettings.bedHour + 24) % 24) < (int)psettings.sleepHours;
  bool day = !psettings.schoolWeekdays || (wday >= 1 && wday <= 5);
  bool school = psettings.schoolOn && day && !night && hour >= psettings.schoolStart && hour < psettings.schoolEnd &&
                !events_no_school_today();      // a "No school" calendar event pauses School Mode that day
  if (!g_schedKnown) {                      // first call after boot: compare with what we last saw
    g_schedKnown = true;
    uint8_t last = 0;
    if (hw_store_read("sched", &last, 1)) { g_night = last & 1; g_school = (last >> 1) & 1; }
    else { g_night = night; g_school = school; }
  }
  if (night == g_night && school == g_school) return;
  bool nightChanged = night != g_night;
  g_night = night; g_school = school;
  uint8_t v = (night ? 1 : 0) | (school ? 2 : 0);
  hw_store_write("sched", &v, 1);
  if (pet.stage != STAGE_PRESENT && pet.stage != STAGE_PET) return;
  if (nightChanged) {                       // bedtime -> asleep; morning -> awake and hungry (or on to school)
    if (!night && pet.full > NIGHT_FLOOR) pet.full = NIGHT_FLOOR;
    pet.sleeping = night || school;
  } else {
    pet.sleeping = school;                  // school starts -> naps; school ends -> wakes up
  }
  pet_save();
}

void pet_tick(uint32_t now) {
  if (pet.stage != STAGE_PRESENT && pet.stage != STAGE_PET) return;
  if (now <= pet.lastEpoch) { pet.lastEpoch = now; return; }
  float dt = (float)(now - pet.lastEpoch);
  pet.lastEpoch = now;
  const bool live = dt <= 60;               // longer gaps = watch was off: catch up gently
  if (dt > 8 * 3600) dt = 8 * 3600;
  const float h = dt / 3600.0f;

  auto drain = [&](float& v, float rate) {
    float nv = v - rate * h;
    if (pet.sleeping) { float floor = v < NIGHT_FLOOR ? v : NIGHT_FLOOR; if (nv < floor) nv = floor; }
    v = clamp100(nv);
  };
  const float k = g_school ? SCHOOL_DRAIN : 1.0f;                // School Mode: reduced needs
  drain(pet.full, (pet.stage == STAGE_PRESENT ? DRAIN_FOOD_PRESENT : DRAIN_FOOD_PET) * k);    // gentler while it is still a present
  drain(pet.happy, DRAIN_FUN * k); drain(pet.clean, DRAIN_CLEAN * k);
  if (pet.sleeping) {
    pet.energy = clamp100(pet.energy + SLEEP_REST_PH * h);                 // naps are 3x as restful
    if (pet.energy >= 100 && !g_night && !g_school) pet.sleeping = false;   // night/school: sleep until the schedule says wake
  } else if (pet.stage == STAGE_PET) {                          // a present never gets tired
    pet.energy = clamp100(pet.energy - DRAIN_ENERGY * k * h);
    if (pet.energy <= 5) pet.sleeping = true;                   // too tired: collapses into a nap
  }

  if (!live) {                              // never run away just because the watch was off
    float* all[4] = {&pet.full, &pet.happy, &pet.energy, &pet.clean};
    for (float* v : all) if (*v < 20) *v = 20;
    return;
  }

  float* bars[4] = {&pet.full, &pet.happy, &pet.energy, &pet.clean};
  for (int i = 0; i < 4; i++) {
    if (*bars[i] <= 0.01f) { pet.stage = STAGE_AWAY; pet.awayStat = i; pet.sleeping = false; pet_save(); return; }
  }

  if (pet.stage == STAGE_PRESENT) {
    bool good = !pet.sleeping;
    for (float* v : bars) if (*v < HATCH_MIN) good = false;
    if (good) pet.hatchSecs += dt;
  } else if (psettings.growDays && !pet.sleeping && now >= pet.bornEpoch && now - pet.bornEpoch >= (uint32_t)psettings.growDays * 86400u) {
    pet.stage = STAGE_GROWN; pet_save();
  }
}

float pet_bar_rate(int bar) {
  const float k = g_school ? SCHOOL_DRAIN : 1.0f;
  float v = bar == 0 ? pet.full : bar == 1 ? pet.happy : bar == 2 ? pet.energy : pet.clean;
  float r;
  if (bar == 2) {
    if (pet.sleeping) return v >= 100 ? 0 : SLEEP_REST_PH;
    r = pet.stage == STAGE_PET ? -DRAIN_ENERGY * k : 0;
  } else {
    r = -(bar == 0 ? (pet.stage == STAGE_PRESENT ? DRAIN_FOOD_PRESENT : DRAIN_FOOD_PET) : bar == 1 ? DRAIN_FUN : DRAIN_CLEAN) * k;
    if (pet.sleeping && v <= NIGHT_FLOOR) r = 0;               // asleep: holds at the floor
  }
  return r;
}

void pet_walk(uint32_t steps) { pet.happy = clamp100(pet.happy + steps * STEP_FUN); }

bool pet_feed() {
  pet.sleeping = false;
  if (pet.full >= 98) return false;
  pet.full = clamp100(pet.full + FEED_PCT);
  return true;
}
bool pet_play() {
  pet.sleeping = false;
  if (pet.stage == STAGE_PET && pet.energy < 15) return false;
  pet.happy = clamp100(pet.happy + PLAY_FUN);
  if (pet.stage == STAGE_PET) pet.energy = clamp100(pet.energy - PLAY_ENERGY);   // playing with a present is free
  pet.full = clamp100(pet.full - PLAY_FOOD);
  return true;
}
void pet_clean() { pet.sleeping = false; pet.clean = 100; pet.happy = clamp100(pet.happy + CLEAN_FUN); }

bool pet_toggle_sleep() {
  if (pet.sleeping) { pet.sleeping = false; return true; }
  if (pet.energy >= 95 && !g_night && !g_school) return false;   // not tired
  pet.sleeping = true;
  return true;
}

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

int pet_day() {
  if (pet.stage != STAGE_PET) return 0;
  int d = pet.lastEpoch > pet.bornEpoch ? (int)((pet.lastEpoch - pet.bornEpoch) / 86400u) + 1 : 1;   // clock set back: day 1
  int cap = psettings.growDays ? psettings.growDays : 99;
  return d > cap ? cap : d;
}
int pet_hatch_pct() { int p = (int)(pet.hatchSecs * 100.0f / HATCH_SECS); return p > 100 ? 100 : p; }
bool pet_hatch_ready() { return pet.stage == STAGE_PRESENT && pet.hatchSecs >= HATCH_SECS; }

bool pet_knows(Trick t) { return (pet.tricks >> t) & 1; }
bool pet_can_teach() {
  int d = pet_day();
  return d >= 2 && pet.trickDay != d && pet.tricks != (uint16_t)((1u << TRICK_COUNT) - 1);
}
void pet_learn(Trick t) { pet.tricks |= (uint16_t)(1u << t); pet.trickDay = (uint8_t)pet_day(); pet_save(); }

bool pet_game_start() {
  pet.sleeping = false;
  return !(pet.stage == STAGE_PET && pet.energy < 15);
}
void pet_game_treat() { pet.happy = clamp100(pet.happy + GAME_TREAT_FUN); }
void pet_math_end() {
  float floor = pet.energy < 12 ? pet.energy : 12;
  pet.energy = pet.energy - 3 < floor ? floor : pet.energy - 3;
  pet_save();
}
void pet_jacks_end(int jacks) {
  int fun = jacks / 2; if (fun > 30) fun = 30;            // +1 fun per 2 jacks, up to 30
  pet.happy = clamp100(pet.happy + fun);
  float floor = pet.energy < 12 ? pet.energy : 12;
  float cost = jacks >= 10 ? 5.0f : 0.0f;
  pet.energy = pet.energy - cost < floor ? floor : pet.energy - cost;
  pet_save();
}
void pet_game_end() {
  float floor = pet.energy < 12 ? pet.energy : 12;        // never tired enough to run away
  pet.energy = pet.energy - 8 < floor ? floor : pet.energy - 8;
  pet_save();
}

static const char* kNameLists[PET_COUNT][12] = {
  {"Blip", "Zorp", "Zig", "Nova", "Orbit", "Pixel", "Quark", "Zap", "Gizmo", "Comet", "Bloop", "Zeeb"},
  {"Jingle", "Tinsel", "Twinkle", "Pip", "Holly", "Nibbles", "Sprinkle", "Bell", "Jolly", "Frost", "Cocoa", "Snowy"},
  {"Biscuit", "Buddy", "Waffles", "Scout", "Peanut", "Rex", "Daisy", "Ziggy", "Bean", "Rocket", "Maple", "Boomer"},
  {"Mochi", "Whiskers", "Luna", "Pickles", "Mittens", "Noodle", "Pumpkin", "Smokey", "Tofu", "Miso", "Shadow", "Ginger"},
  {"Clover", "Thumper", "Cotton", "Hopper", "Nutmeg", "Pip", "Bun", "Daisy", "Fluff", "Peaches", "Snowball", "Dot"},
};
const char* pet_random_name(PetType t, const char* avoid) {
  const char* pick = kNameLists[t][0];
  for (int tries = 0; tries < 8; tries++) {
    pick = kNameLists[t][(unsigned)(rand() ^ hw_epoch()) % 12];
    if (!avoid || strcmp(pick, avoid) != 0) break;
  }
  return pick;
}
void pet_set_name(const char* name) {
  char b[sizeof(pet.name)];
  size_t n = 0;
  while (*name == ' ') name++;
  while (*name && n < sizeof(b) - 1) b[n++] = *name++;
  while (n && b[n - 1] == ' ') n--;
  b[n] = 0;
  if (!n) strncpy(b, pet_default_name(pet.type), sizeof(b) - 1), b[sizeof(b) - 1] = 0;
  strcpy(pet.name, b);
  pet_save();
}
