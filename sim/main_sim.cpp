// Renders the UI to PNG-able PPM files on a PC. Usage: sim <scenario> [out_prefix]
#include <lvgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "../src/hw.h"
#include "../src/pet.h"
#include "../src/events.h"
#include "../src/sound.h"
#include "../src/ui.h"

void sim_set_time(int, int, int);
void sim_set_battery(int, bool);
void sim_clear_store();
void sim_add_seconds(long);

static const int W = 410, H = 502;
static uint16_t fb[W * H];
static uint32_t fakeMs = 1000;
static int tx = 0, ty = 0; static bool tdown = false;

static void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  int w = lv_area_get_width(a);
  for (int y = a->y1; y <= a->y2; y++) memcpy(&fb[y * W + a->x1], px + (y - a->y1) * w * 2, w * 2);
  lv_display_flush_ready(d);
}
static void touch_read(lv_indev_t*, lv_indev_data_t* d) {
  d->point.x = tx; d->point.y = ty; d->state = tdown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void run(uint32_t ms) {         // advance fake time in 20 ms steps
  for (uint32_t t = 0; t < ms; t += 20) { fakeMs += 20; lv_timer_handler(); }
}
static void shot(const char* name) {
  run(40);
  FILE* f = fopen(name, "wb");
  fprintf(f, "P6\n%d %d\n255\n", W, H);
  for (int i = 0; i < W * H; i++) {
    uint16_t c = fb[i];
    uint8_t r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
    fputc(r, f); fputc(g, f); fputc(b, f);
  }
  fclose(f);
  printf("wrote %s\n", name);
}
static void swipe(int x0, int y0, int x1, int y1, int ms = 300) {
  tx = x0; ty = y0; tdown = true; run(60);
  int steps = ms / 20;
  for (int i = 1; i <= steps; i++) { tx = x0 + (x1 - x0) * i / steps; ty = y0 + (y1 - y0) * i / steps; run(20); }
  tdown = false; run(500);
}
static void tap(int x, int y) { tx = x; ty = y; tdown = true; run(80); tdown = false; run(120); }


static int curTile = 3;   // watch face (tiles: 0 tools, 1 days until, 2 calendar, 3 watch, 4 pet, 5 settings)
static void goRaw(int target) {
  while (curTile < target) { swipe(350, 250, 50, 250); curTile++; }
  while (curTile > target) { swipe(50, 250, 350, 250); curTile--; }
}
static void go(int t) {   // legacy numbering: 0 tools, 1 calendar, 2 watch, 3 pet, 4 settings
  t = t >= 1 ? t + 1 : t;
  while (curTile < t) { swipe(350, 250, 50, 250); curTile++; }
  while (curTile > t) { swipe(50, 250, 350, 250); curTile--; }
}
// fast-forward the pet's clock in 1 s steps; `care` keeps the bars topped up like an attentive owner
static void ff(long secs, bool care) {
  for (long i = 0; i < secs; i++) {
    sim_add_seconds(1);
    { WTime w = hw_now(); pet_update_schedule(w.h, w.wday); }
    pet_tick(hw_epoch());
    if (care && i % 300 == 0 && !pet.sleeping) { pet.full = pet.happy = pet.clean = 100; if (pet.energy < 95) pet.energy = 100; }
  }
}
static std::string N(const std::string& p, const char* n) { return p + "_" + n + ".ppm"; }

int main(int argc, char** argv) {
  std::string sc = argc > 1 ? argv[1] : "present";
  std::string out = argc > 2 ? argv[2] : "/tmp/shot";
  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return fakeMs; });
  lv_display_t* d = lv_display_create(W, H);
  static uint16_t buf[W * 50];
  lv_display_set_buffers(d, buf, NULL, sizeof buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(d, flush);
  lv_indev_t* in = lv_indev_create();
  lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(in, touch_read);
  pet_load();
  PetType type = (PetType)(argc > 3 ? atoi(argv[3]) : PET_ELF);

  if (sc == "picker") {
    { uint8_t one = 1; hw_store_write("kidasked", &one, 1); uint8_t last = PET_ELF; hw_store_write("lasttype", &last, 1); }
    ui_start(); run(800); shot(N(out, "0").c_str());
    swipe(300, 200, 60, 200); swipe(300, 200, 60, 200); shot(N(out, "2").c_str());
    for (int i = 0; i < 3; i++) swipe(300, 200, 60, 200);
    shot(N(out, "mystery").c_str());
    tap(205, 480); run(400); shot(N(out, "name").c_str());
  } else if (sc == "present") {              // the closed present: watch face, pet tile, feed, sleep
    sim_set_time(14, 0, 0);
    pet_adopt(type, hw_epoch()); ui_start(); run(600);
    shot(N(out, "intro").c_str());
    go(2); shot(N(out, "watch").c_str());
    go(3); shot(N(out, "pres").c_str());
    tap(205, 452); run(300);                 // dismiss the intro card
    pet.full = 55; pet.energy = 40;          // hungry and tired
    tap(55, 466);                           // Feed
    int fs[] = {200, 450, 800, 1100, 1500};
    uint32_t last = 0;
    for (int i = 0; i < 5; i++) { run(fs[i] - last); last = fs[i]; shot(N(out, (std::string("feed") + std::to_string(i)).c_str()).c_str()); }
    run(1500); tap(253, 466);                // Sleep
    run(1500); shot(N(out, "zzz1").c_str()); run(1500); shot(N(out, "zzz2").c_str());
    tap(55, 466); run(300); shot(N(out, "wake").c_str());   // Feed wakes it up (override)
    printf("sleeping after feed = %d\n", pet.sleeping);
  } else if (sc == "sched") {                // selectable bedtime, School Mode, sound gating
    extern int sim_tones;
    hw_set_time(2026, 12, 11, 21, 59, 0);   // a Friday
    pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch());
    psettings.bedHour = 22; psettings.sleepHours = 9; psettings.soundOn = 1; psettings.growDays = 0;
    pet.full = pet.happy = pet.clean = 100; pet.energy = 100;
    ff(30, false); printf("21:59:30 sleeping=%d night=%d\n", pet.sleeping, pet_is_night());
    ff(60, false); printf("22:00:30 sleeping=%d night=%d\n", pet.sleeping, pet_is_night());
    hw_set_time(2026, 12, 12, 6, 59, 0); ff(30, false); printf("06:59:30 sleeping=%d\n", pet.sleeping);
    ff(60, false); printf("07:00:30 sleeping=%d full=%.0f\n", pet.sleeping, pet.full);
    // School Mode, Friday 08:00-15:00
    psettings.schoolOn = 1; psettings.schoolStart = 8; psettings.schoolEnd = 15; psettings.schoolWeekdays = 1;
    pet.full = pet.happy = pet.clean = 100; pet.energy = 100; pet.sleeping = false;
    hw_set_time(2026, 12, 18, 7, 59, 30); ff(60, false);   // a Friday
    printf("08:00:30 school=%d sleeping=%d\n", pet_is_school(), pet.sleeping);
    float f0 = pet.full, h0 = pet.happy;
    ff(3 * 3600, false);
    printf("after 3h school: food %.1f -> %.1f (normal would be -18), fun %.1f -> %.1f (normal -12) sleeping=%d stage=%d\n", f0, pet.full, h0, pet.happy, pet.sleeping, pet.stage);
    int before = sim_tones;
    bool a = snd_play(SND_FEED), b = snd_play(SND_ALARM), c2 = snd_play(SND_HATCH);
    printf("in school: feed=%d alarm=%d hatch=%d tones=%d (all must be 0)\n", a, b, c2, sim_tones - before);
    hw_set_time(2026, 12, 18, 14, 59, 30); ff(60, false);
    printf("15:00:30 school=%d sleeping=%d\n", pet_is_school(), pet.sleeping);
    before = sim_tones; bool d2 = snd_play(SND_FEED); printf("after school: feed=%d tones=%d\n", d2, sim_tones - before);
    pet.sleeping = true; before = sim_tones; bool e2 = snd_play(SND_ALERT); bool f2 = snd_play(SND_ALARM);
    printf("pet asleep: alert=%d (0) alarm=%d (1)\n", e2, f2); pet.sleeping = false;
    psettings.soundOn = 0; printf("sound off: feed=%d alarm=%d (0 0)\n", snd_play(SND_FEED), snd_play(SND_ALARM)); psettings.soundOn = 1;
    hw_set_time(2026, 12, 19, 9, 59, 30); pet.sleeping = false; ff(60, false);   // Saturday
    printf("Saturday 10:00 school=%d (0: weekdays only)\n", pet_is_school());
    // alerts through the UI
    psettings.schoolOn = 0; hw_set_time(2026, 12, 21, 12, 0, 0); ff(5, false); pet.full = pet.happy = pet.clean = pet.energy = 100; ui_start(); run(600); go(3); tap(205, 452); run(300);
    before = sim_tones; pet.full = 25; run(2200); printf("food 25%%: tones=%d (>=1)\n", sim_tones - before);
    before = sim_tones; pet.full = 8; run(2200); printf("food 8%%: tones=%d (>=1)\n", sim_tones - before);
    before = sim_tones; run(5000); printf("no repeat right away: tones=%d (0)\n", sim_tones - before);
  } else if (sc == "setpages") {
    sim_set_time(9, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); psettings.schoolOn = 1; ui_start(); run(600);
    go(4); shot(N(out, "list").c_str());
    tap(340, 348); printf("sound after switch tap=%d\n", psettings.soundOn); shot(N(out, "listoff").c_str()); tap(340, 348);
    tap(205, 410); shot(N(out, "pets").c_str());           // Pets
    tap(205, 119); shot(N(out, "sleep").c_str());          // Sleep
    tap(355, 245); tap(355, 245); tap(260, 245); shot(N(out, "sleep2").c_str());   // bedtime +, hours
    tap(75, 48); run(200);                                 // back to Pets
    tap(205, 187); shot(N(out, "school").c_str());         // School Mode
    tap(75, 48); run(200); shot(N(out, "pets2").c_str());
    tap(75, 48); run(200); tap(205, 348); shot(N(out, "sound").c_str());           // Sound
    printf("start=%d end=%d bed=%d hours=%d\n", psettings.schoolStart, psettings.schoolEnd, psettings.bedHour, psettings.sleepHours);
  } else if (sc == "face") {
    sim_set_time(14, 5, 9); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    go(4); tap(205, 224); shot(N(out, "page").c_str());          // Watch face page
    tap(205, 235); shot(N(out, "picked").c_str());               // choose the pet face
    tap(75, 48); run(200); shot(N(out, "list").c_str());
    go(2); run(1200); shot(N(out, "petface").c_str());
    pet.stage = STAGE_PRESENT; pet.hatchSecs = 0; pet.full = 20; ui_start(); run(800); shot(N(out, "present").c_str());
    pet.sleeping = true; run(1500); shot(N(out, "sleep").c_str());
  } else if (sc == "math") {
    sim_set_time(14, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    run(1500); pet.happy = 40; pet.energy = 80; kid_set_name("Kalynn");
    int gr = getenv("GRADE") ? atoi(getenv("GRADE")) : 3; math_set_grade(gr);
    go(3); run(500);
    tap(154, 466); run(400); shot(N(out, "choose").c_str());
    tap(205, 257); run(400); shot(N(out, "card").c_str());                // Math Time
    tap(205, 400); run(500); shot(N(out, "q1").c_str());                  // Start
    int btn[4][2] = {{122, 332}, {296, 332}, {122, 414}, {296, 414}};
    for (int i = 0; i < 10; i++) {
      tap(btn[(i * 3) % 4][0], btn[(i * 3) % 4][1]); run(300);
      if (i == 0) shot(N(out, "ans1").c_str());
      if (i == 1) shot(N(out, "ans2").c_str());
      run(1800);
    }
    run(500); shot(N(out, "result").c_str());
    printf("fun %.0f\n", pet.happy);
  } else if (sc == "game") {
    extern float sim_tilt;
    sim_set_time(14, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    run(1500); pet.happy = 40; pet.energy = 80;
    go(3); run(500);
    tap(154, 466); run(400); tap(205, 153); run(400); shot(N(out, "start").c_str());              // Play -> Pet Dash -> card
    tap(205, 270); run(500); shot(N(out, "ready").c_str());               // Play!
    run(1400); shot(N(out, "run0").c_str());
    // steer by tapping: lanes 0 / 1 / 2 each side for a while
    float f0 = pet.happy; int shots = 0;
    for (int i = 0; i < 160; i++) {
      run(100);
      if (i % 9 == 4) tap((i / 9) % 2 ? 330 : 80, 250);
      if (i % 40 == 20 && shots < 4) { char n[16]; snprintf(n, sizeof n, "run%d", ++shots); shot(N(out, n).c_str()); }
    }
    printf("after 16s: happy %.0f -> %.0f energy=%.0f\n", f0, pet.happy, pet.energy);
    run(30000); shot(N(out, "over").c_str());
    printf("after long run: happy=%.0f energy=%.0f\n", pet.happy, pet.energy);
  } else if (sc == "gametilt") {
    extern float sim_tiltv;
    sim_set_time(14, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    game_set_controls(1); run(1500); pet.energy = 90; go(3); run(500);
    tap(154, 466); run(300); tap(205, 270); run(2000);
    sim_tiltv = -0.6f; run(800); shot(N(out, "left").c_str());
    sim_tiltv = 0.6f; run(800); shot(N(out, "right").c_str());
    game_set_controls(2); run(800); shot(N(out, "flipped").c_str());      // flipped: +0.6 now steers left
  } else if (sc == "name") {
    ui_start(); run(800);
    swipe(300, 200, 60, 200); swipe(300, 200, 60, 200); swipe(300, 200, 60, 200);   // the dog
    tap(205, 478); run(400); shot(N(out, "editor").c_str());                         // Pick this one!
    tap(205, 148); run(200); shot(N(out, "surprise").c_str());                       // Surprise me
    tap(358, 222); tap(358, 222); tap(358, 222); tap(358, 222); tap(358, 222); tap(358, 222); tap(358, 222); tap(358, 222); tap(358, 222);  // backspace x9
    tap(65, 222); tap(70, 222); shot(N(out, "typed").c_str());                       // "q" "q"
    tap(350, 148); run(600);                                                          // Done
    printf("stage=%d name=%s type=%d\n", pet.stage, pet.name, pet.type);
    pet_hatch(hw_epoch()); ui_start(); run(1200); go(3); run(500); shot(N(out, "pettile").c_str());
    tap(205, 112); run(400); shot(N(out, "rename").c_str());                         // tap the name
  } else if (sc == "datetime") {
    sim_set_time(14, 5, 9); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    go(4); shot(N(out, "list").c_str());
    tap(205, 108); shot(N(out, "dt").c_str());
    tap(205, 137); shot(N(out, "time").c_str());
    tap(75, 48); run(200); shot(N(out, "back").c_str());
    tap(205, 217); shot(N(out, "date").c_str());
    tap(75, 48); run(200); tap(75, 48); run(200); shot(N(out, "list2").c_str());
  } else if (sc == "kid") {
    ui_start(); run(900); shot(N(out, "ask").c_str());                              // first run: "What's your name?"
    for (int i = 0; i < 3; i++) tap(65 + i * 0, 222);                               // "qqq" just to see typing works
    lv_obj_t* ta = NULL; (void)ta;
    tap(350, 148); run(500);                                                         // Done
    printf("kid=[%s]\n", kid_name());
    kid_set_name("Kalynn");
    swipe(300, 200, 60, 200); tap(205, 478); run(400); tap(350, 148); run(800);      // pick the alien, keep its name
    tap(205, 452); run(300);
    printf("stage=%d pet=%s\n", pet.stage, pet.name);
    go(2); shot(N(out, "face").c_str());
    go(4); shot(N(out, "set").c_str());
    tap(205, 160); shot(N(out, "edit").c_str());
  } else if (sc == "days") {
    sim_set_time(14, 5, 9); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    // events: a birthday, a school test and a "no school" day
    Event b = {}; strcpy(b.name, "Grandma"); b.type = EV_BIRTHDAY; b.mo = 12; b.d = 20; b.yearly = 1; events_add(b);
    Event s2 = {}; strcpy(s2.name, "Math test"); s2.type = EV_SCHOOL; s2.mo = 12; s2.d = 14; s2.yearly = 0; s2.year = 2026; events_add(s2);
    Event n = {}; strcpy(n.name, "Snow day"); n.type = EV_SCHOOL; n.mo = 12; n.d = 15; n.yearly = 0; n.year = 2026; n.noSchool = 1; events_add(n);
    ui_start(); run(600);
    goRaw(1); shot(N(out, "list").c_str());
    tap(366, 38); shot(N(out, "cfg").c_str());                                        // gear
    tap(75, 48); run(200);
    goRaw(2); shot(N(out, "cal").c_str());                                            // calendar with dots
    tap(205, 335); run(300); shot(N(out, "day").c_str());                             // tap Dec 14?
  } else if (sc == "events") {
    sim_set_time(14, 5, 9); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    auto T = [&](int x, int y) { tap(x, y); run(400); };
    goRaw(2); run(300); T(310, 233); shot(N(out, "day").c_str());                     // a day card
    T(205, 296); shot(N(out, "add").c_str());                                          // + Add event
    T(205, 118); shot(N(out, "kb").c_str());                                           // name keyboard
    T(40, 300); T(120, 300); shot(N(out, "kb2").c_str());                              // two letters
    T(340, 148); T(165, 178); T(205, 290);                                             // Done, School chip, No school
    shot(N(out, "filled").c_str());
    T(320, 47); shot(N(out, "saved").c_str());                                         // Save -> back to the day card
    printf("events=%d name=%s type=%d noSchool=%d\n", events_count(), events_at(events_count()-1)->name, events_at(events_count()-1)->type, events_at(events_count()-1)->noSchool);
  } else if (sc == "noschool") {
    extern int sim_tones;
    hw_set_time(2026, 12, 15, 9, 30, 0);                                               // a Tuesday
    pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch());
    psettings.schoolOn = 1; psettings.schoolStart = 8; psettings.schoolEnd = 15; psettings.schoolWeekdays = 1; psettings.growDays = 0;
    ff(30, false); printf("Tue 09:30 school=%d (1)\n", pet_is_school());
    Event n = {}; strcpy(n.name, "Snow day"); n.type = EV_SCHOOL; n.mo = 12; n.d = 15; n.yearly = 0; n.year = 2026; n.noSchool = 1; events_add(n);
    ff(30, false); printf("with a No-school event: school=%d sleeping=%d (0 0)\n", pet_is_school(), pet.sleeping);
    hw_set_time(2026, 12, 16, 9, 30, 0); ff(30, false); printf("next day school=%d (1)\n", pet_is_school());
  } else if (sc == "indicator") {
    sim_set_time(14, 0, 0); pet_adopt(type, hw_epoch()); ui_start(); run(600); go(3); tap(205, 452); run(300);
    ff(600, true); run(1100); shot(N(out, "ok").c_str());
    pet.full = 80; pet.clean = 70; run(1100); shot(N(out, "low").c_str());
    pet_hatch(hw_epoch()); pet.full = 20; ui_start(); run(600); go(3); run(1100); shot(N(out, "alive_low").c_str());
  } else if (sc == "excited") {
    sim_set_time(14, 0, 0); pet_adopt(type, hw_epoch()); ui_start(); run(600); go(3); tap(205, 452); run(300);
    ff(6000, true); run(1500); printf("pct=%d\n", pet_hatch_pct()); shot(N(out, "p55a").c_str()); run(380); shot(N(out, "p55b").c_str());
    ff(4000, true); run(2500); printf("pct=%d\n", pet_hatch_pct()); shot(N(out, "p92a").c_str()); run(700); shot(N(out, "p92b").c_str()); run(1000); shot(N(out, "p92c").c_str());
  } else if (sc == "hatch") {
    sim_set_time(9, 0, 0);
    pet_adopt(type, hw_epoch()); ui_start(); run(600); go(3); tap(205, 452); run(300);
    ff(3600, true); run(1100); printf("after 1h pct=%d\n", pet_hatch_pct()); shot(N(out, "h33").c_str());
    ff(7300, true); run(1100); printf("after 3h pct=%d ready=%d\n", pet_hatch_pct(), pet_hatch_ready());
    run(300); shot(N(out, "pop0").c_str()); run(1400); shot(N(out, "pop1").c_str());
    run(900); shot(N(out, "pop2").c_str()); run(1500); shot(N(out, "pop3").c_str());
    run(3500); shot(N(out, "pet").c_str()); printf("stage=%d\n", pet.stage);
  } else if (sc == "pet") {                  // living pet: day 1 dance, day 2 menu / teach / perform
    sim_set_time(9, 0, 0);
    pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); pet.full = 60; ui_start(); run(600); go(3);
    shot(N(out, "alive").c_str());
    tap(55, 466); run(250); shot(N(out, "eat0").c_str()); run(450); shot(N(out, "eat1").c_str()); run(500); shot(N(out, "eat2").c_str()); run(1500);
    run(10);
    tap(154, 466); run(700); shot(N(out, "dance").c_str()); run(2500);
    ff(86400 + 3600, true); run(1200);       // day 2
    printf("day=%d can_teach=%d\n", pet_day(), pet_can_teach());
    tap(154, 466); run(400); shot(N(out, "menu").c_str());
    // teach the first trick in the 'Teach' list (scroll down in the menu)
    tap(205, 168);                           // Teach: Spin
    int ts[] = {300, 700, 1500, 2300, 2900, 3400, 4200};
    uint32_t last = 0;
    for (int i = 0; i < 7; i++) { run(ts[i] - last); last = ts[i]; shot(N(out, (std::string("teach") + std::to_string(i)).c_str()).c_str()); }
    printf("knows spin=%d trickDay=%d can_teach=%d\n", pet_knows(TRICK_SPIN), pet.trickDay, pet_can_teach());
  } else if (sc == "trick") {
    sim_set_time(9, 0, 0);
    pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600); go(3);
    ff(86400 + 3600, true); run(1200);
    pet.tricks = 0xFF; pet.trickDay = 2; pet_save();
    tap(154, 466); run(300); shot(N(out, "menuall").c_str());
  } else if (sc == "end") {
    sim_set_time(9, 0, 0);
    pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); pet.tricks = 0x0B; ui_start(); run(600); go(3);
    psettings.growDays = 7; ff(7 * 86400 + 7200, true); run(1500); shot(N(out, "grown0").c_str()); run(900); shot(N(out, "grown1").c_str());
    printf("stage after 7 days = %d\n", pet.stage);
  } else if (sc == "away") {
    sim_set_time(9, 0, 0);
    pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600); go(3);
    pet.full = 0.004f; ff(5, false); run(1200); shot(N(out, "away0").c_str()); run(1500); shot(N(out, "away1").c_str());
    printf("stage=%d reason=%d\n", pet.stage, pet.awayStat);
  } else if (sc == "night") {
    sim_set_time(19, 59, 50);
    pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600); go(3);
    ff(20, false); printf("20:00 sleeping=%d\n", pet.sleeping); run(800); shot(N(out, "bed").c_str());
    pet.full = 100; ff(10 * 3600 - 30, false); printf("05:59 sleeping=%d full=%.0f\n", pet.sleeping, pet.full);
    ff(60, false); printf("06:00 sleeping=%d full=%.0f\n", pet.sleeping, pet.full);
  } else if (sc == "cal") {
    sim_set_time(9, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    go(1); shot(N(out, "cal").c_str());
    tap(205 + 52 * 0, 76 + 34 + 46 * 1 + 23); run(200);   // some date
    tap(330, 76 + 34 + 46 * 1 + 23); run(300); shot(N(out, "day").c_str());
  } else if (sc == "barinfo") {
    sim_set_time(14, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    run(1500); pet.full = 62; pet.happy = 40; pet.energy = 35; pet.clean = 80;
    go(3); run(500);
    for (int i = 0; i < 4; i++) {
      tap(60 + (i % 2) * 154 + 40, 36 + (i / 2) * 46); run(500);
      shot(N(out, std::to_string(i).c_str()).c_str());
      extern uint8_t sim_btn; sim_btn = 2; run(500);            // BOOT closes it
    }
  } else if (sc == "jacks") {
    extern uint16_t sim_jackbumps; extern float sim_motion;
    sim_set_time(14, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    go(3); run(500);
    tap(154, 466); run(500); shot(N(out, "choose").c_str());
    tap(205, 301); run(500); shot(N(out, "start").c_str());
    tap(205, 421); run(400);                                   // Start
    run(1200); shot(N(out, "count").c_str());
    run(2500);
    for (int i = 0; i < 25; i++) { sim_jackbumps += 2; sim_motion = 1.1f; run(400); }
    shot(N(out, "run").c_str());
    tap(205, 430); run(600); shot(N(out, "result").c_str());
    printf("fun=%.0f energy=%.0f\n", pet.happy, pet.energy);
  } else if (sc == "autooff") {
    extern int sim_bright;
    sim_set_time(14, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    go(3); run(500);
    run(20000); printf("20s idle: brightness=%d (dim)\n", sim_bright);
    run(50000); printf("70s idle: brightness=%d (0)\n", sim_bright);
    tap(154, 466); run(600); printf("after one tap: brightness=%d (>0), feed/play not triggered: happy=%.0f\n", sim_bright, pet.happy);
    shot(N(out, "awake").c_str());
  } else if (sc == "oldsave") {                // a save from before PetState grew still loads
    sim_set_time(14, 0, 0); pet_adopt(PET_CAT, hw_epoch()); pet_hatch(hw_epoch()); pet.tricks = 5; pet_set_name("Mimi"); pet_save();
    PetState big = pet; size_t shortLen = sizeof(PetState) - sizeof(pet.spare);
    hw_store_write("pet", &big, shortLen);                       // what an older build stored
    memset(&pet, 0, sizeof pet); pet_load();
    printf("old save: name=%s type=%d stage=%d tricks=%d (Mimi 3 2 5)\n", pet.name, pet.type, pet.stage, pet.tricks);
    uint8_t junk[8] = {1,2,3,4,5,6,7,8}; hw_store_write("pet", junk, 8); pet_load();
    printf("bad save: stage=%d (0 = none)\n", pet.stage);
  } else if (sc == "swipeback") {
    sim_set_time(9, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    go(4); run(300); tap(205, 286); run(500); shot(N(out, "page").c_str());          // Days Until page
    swipe(30, 300, 280, 310); run(500); shot(N(out, "list").c_str());                // swipe right -> Settings list, same tile
    tap(205, 286); run(500); extern uint8_t sim_btn; sim_btn = 2; run(600); shot(N(out, "boot").c_str());   // BOOT -> back to list
  } else if (sc == "dayspage") {
    sim_set_time(9, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    go(4); run(300); tap(205, 286); run(500); shot(N(out, "page").c_str());
    tap(205, 424); run(1200); shot(N(out, "there").c_str());
    goRaw(5); run(600); shot(N(out, "back").c_str());
  } else if (sc == "settings") {
    sim_set_time(9, 0, 0); pet_adopt(type, hw_epoch()); pet_hatch(hw_epoch()); ui_start(); run(600);
    go(4); shot(N(out, "list").c_str());
    tap(205, 116); run(400); shot(N(out, "time").c_str()); tap(80, 30); run(300);
    tap(205, 276); run(400); shot(N(out, "bright").c_str()); tap(80, 30); run(300);
    tap(205, 356); run(400); shot(N(out, "pets").c_str());
    tap(375, 150); tap(375, 150); tap(160, 320); run(300); shot(N(out, "pets2").c_str());
    printf("sleepHours=%d grow=%d\n", psettings.sleepHours, psettings.growDays);
  }
  return 0;
}
