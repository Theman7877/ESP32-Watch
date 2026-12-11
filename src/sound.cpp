#include "sound.h"
#include "hw.h"
#include "pet.h"

struct Seq { uint16_t f[HW_TONES_MAX]; uint16_t ms[HW_TONES_MAX]; int n; };
#define N(f_, d_) f_, d_

static const Seq kSeq[] = {
  /* FEED   */ {{660, 0, 780, 0, 880},                          {70, 30, 70, 30, 110}, 5},
  /* PLAY   */ {{523, 659, 784, 1047},                          {90, 90, 90, 160}, 4},
  /* CLEAN  */ {{988, 1319, 1568, 1976},                        {50, 50, 50, 110}, 4},
  /* SLEEP  */ {{440, 349, 262},                                {160, 200, 340}, 3},
  /* LEARN  */ {{784, 988, 1175, 1568},                         {90, 90, 90, 220}, 4},
  /* ALERT  */ {{880, 0, 880},                                  {110, 90, 110}, 3},
  /* URGENT */ {{1175, 0, 1175, 0, 1397, 0, 1397},              {90, 60, 90, 60, 90, 60, 160}, 7},
  /* HATCH  */ {{523, 659, 784, 1047, 784, 1047, 1319},         {100, 100, 100, 140, 90, 90, 300}, 7},
  /* AWAY   */ {{523, 466, 392, 330},                           {180, 180, 180, 400}, 4},
  /* GROWN  */ {{659, 784, 880, 784, 880, 1047},                {130, 130, 130, 130, 130, 300}, 6},
  /* ALARM  */ {{1047, 0, 1047, 0, 1047, 0, 1047, 0, 1047, 0, 1047}, {140, 90, 140, 90, 140, 90, 140, 90, 140, 90, 260}, 11},
  /* TREAT  */ {{1319, 1760},                                    {45, 70}, 2},
  /* HIT    */ {{220, 165},                                      {90, 170}, 2},
};

static void go(Snd s) { const Seq& q = kSeq[s]; hw_tones(q.f, q.ms, q.n, psettings.volume); }

bool snd_play(Snd s) {
  if (!psettings.soundOn || pet_is_school()) return false;
  bool petCalls = s >= SND_ALERT && s <= SND_GROWN;      // unprompted pet noises stay quiet while it sleeps
  if (petCalls && (pet.sleeping || pet_is_night())) return false;
  go(s);
  return true;
}
void snd_test() { go(SND_PLAY); }
