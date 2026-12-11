// Sounds and alerts. Everything is silenced by School Mode and by the Sound switch in Settings;
// pet alerts are also silent while the pet sleeps (so the watch never beeps at night).
#pragma once
#include <stdint.h>

enum Snd : uint8_t {
  SND_FEED, SND_PLAY, SND_CLEAN, SND_SLEEP, SND_LEARN,   // actions you triggered
  SND_ALERT, SND_URGENT, SND_HATCH, SND_AWAY, SND_GROWN, // the pet needs / did something on its own
  SND_ALARM,                                             // timer finished
  SND_TREAT, SND_HIT                                     // Pet Dash
};
bool snd_play(Snd s);     // returns true if it actually made a sound
void snd_test();          // plays regardless of school/sleep (settings screen)
