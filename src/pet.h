#pragma once
#include <stdint.h>

enum PetType : uint8_t { PET_ALIEN, PET_ELF, PET_DOG, PET_CAT, PET_BUNNY, PET_COUNT };
enum Mood : uint8_t { MOOD_HAPPY, MOOD_OK, MOOD_SAD, MOOD_SLEEP };

// Life cycle:  PRESENT (hatching, ~3 h of good care) -> PET (5 days) -> GROWN (moves on)
//                         any stat reaching 0 at any point -> AWAY (ran away)
enum Stage : uint8_t { STAGE_NONE, STAGE_PRESENT, STAGE_PET, STAGE_AWAY, STAGE_GROWN };

enum Trick : uint8_t { TRICK_SPIN, TRICK_BOW, TRICK_ROLL, TRICK_FLIP, TRICK_MOONWALK,
                       TRICK_HANDSTAND, TRICK_JUMP, TRICK_CARTWHEEL, TRICK_COUNT };

#define HATCH_SECS      (3 * 3600)   // time with every bar >= HATCH_MIN needed to hatch
#define HATCH_MIN       90.0f
#define NIGHT_FLOOR     40.0f        // bars never drop below this while asleep, and food is <= this at wake-up

// User-adjustable pet settings (persisted separately from the pet itself)
struct PetSettings {
  uint8_t version;       // layout marker
  uint8_t bedHour;       // 0..23, when it goes to bed (default 20 = 8 PM)
  uint8_t sleepHours;    // 1..12
  uint8_t growDays;      // 3, 5, 7, or 0 = never grows up
  uint8_t schoolOn;      // School Mode: naps during the day, quiet, reduced needs
  uint8_t schoolStart;   // hour 0..23
  uint8_t schoolEnd;     // hour 1..24 (exclusive)
  uint8_t schoolWeekdays;// 1 = Monday to Friday only
  uint8_t soundOn;       // master switch for beeps and alerts
  uint8_t volume;        // 10..100
};
extern PetSettings psettings;
void pet_settings_load();
void pet_settings_save();
int  pet_life_days();   // 0 = never

// The care rules, in one place (the bar info window reads these too)
#define FEED_PCT          25.0f   // food gained per feeding
#define PLAY_FUN          20.0f   // fun gained per play
#define PLAY_ENERGY       10.0f   // energy spent per play (pets only; a present never tires)
#define PLAY_FOOD          5.0f   // food spent per play
#define CLEAN_FUN          3.0f   // bonus fun for a bath
#define SLEEP_REST_PH    120.0f   // energy gained per hour asleep (10% in 5 minutes)
#define DRAIN_FOOD_PET     6.0f   // % per hour
#define DRAIN_FOOD_PRESENT 3.0f
#define DRAIN_FUN          4.0f
#define DRAIN_CLEAN        3.0f
#define DRAIN_ENERGY       3.0f   // awake pets only
#define STEP_FUN           0.05f  // fun per step walked
float pet_bar_rate(int bar);      // change per hour right now (bar 0 food, 1 fun, 2 energy, 3 clean); negative = falling

#define SCHOOL_DRAIN    0.25f        // School Mode: bars fall at a quarter of the usual speed

struct PetState {
  uint32_t magic;
  bool     adopted;
  bool     sleeping;
  PetType  type;
  Stage    stage;
  char     name[16];
  float    full, happy, energy, clean;   // 0..100, higher is better (bar order: food, fun, energy, clean)
  float    hatchSecs;                    // accumulated good-care time while in the present
  uint32_t lastEpoch;
  uint32_t giftEpoch;                    // when the present arrived
  uint32_t bornEpoch;                    // when it hatched
  uint16_t tricks;                       // learned-trick bitmask
  uint8_t  trickDay;                     // last pet-day a trick was taught (0 = never)
  uint8_t  awayStat;                     // which bar hit zero (0 food, 1 fun, 2 energy, 3 clean)
  // SAVE COMPATIBILITY: only ever append new fields (take them from `spare`, or add after it). Saves from older
  // builds are shorter and load with the new fields zeroed, so 0 must always be a sane default. Change MAGIC in
  // pet.cpp only for a change that cannot work that way (reordering, resizing, or changing meaning).
  uint8_t  spare[16];
};
extern PetState pet;

const char* pet_species(PetType t);
const char* pet_default_name(PetType t);
const char* pet_blurb(PetType t);
uint32_t    pet_present_color(PetType t);
const char* trick_name(Trick t);

void pet_load();
void pet_save();
void pet_adopt(PetType t, uint32_t nowEpoch);   // receive a wrapped present
void pet_hatch(uint32_t nowEpoch);              // present -> living pet
void pet_release();                             // forget the pet (after run-away / growing up / reset)

void pet_update_schedule(int hour, int wday);   // bedtime / school / wake-up transitions (wday 0 = Sunday)
bool pet_is_night();
bool pet_is_school();                           // School Mode is on and it is school time now
void pet_tick(uint32_t nowEpoch);               // drain, hatching progress, ageing, run-away
void pet_walk(uint32_t steps);

// Every action wakes the pet (it overrides sleep).
bool pet_feed();                                // false if not hungry
bool pet_play();                                // false if too tired
void pet_clean();
bool pet_toggle_sleep();                        // false if it refused (not tired)
Mood pet_mood();

int  pet_day();                                 // 1..LIFE_DAYS while a living pet, else 0
int  pet_hatch_pct();                           // 0..100
bool pet_hatch_ready();
bool pet_knows(Trick t);
bool pet_can_teach();                           // day >= 2, nothing taught today, something left to learn
void pet_learn(Trick t);

// Pet Dash (the Play game)
#define GAME_TREAT_FUN   4      // fun gained per treat
bool pet_game_start();          // wakes the pet; false if it is too tired
void pet_game_treat();          // +fun for each treat caught
void pet_game_end();            // running is tiring
void pet_math_end();            // thinking is only a little tiring
void pet_jacks_end(int jacks);  // exercising together: fun for the jacks done, a little tiring

const char* kid_name();                                        // the child's name, "" if not set
void        kid_set_name(const char* name);
const char* pet_random_name(PetType t, const char* avoid);   // a fresh suggestion for "Surprise me"
void        pet_set_name(const char* name);                   // trims; empty -> the species default
