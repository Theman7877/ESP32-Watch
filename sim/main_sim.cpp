// Renders the UI to PNG-able PPM files on a PC. Usage: sim <scenario> [out_prefix]
#include <lvgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "../src/hw.h"
#include "../src/pet.h"
#include "../src/ui.h"

void sim_set_time(int, int, int);
void sim_set_battery(int, bool);
void sim_clear_store();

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

int main(int argc, char** argv) {
  std::string sc = argc > 1 ? argv[1] : "main";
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
  if (sc == "picker") {
    ui_start();
    run(800); shot((out + "_0.ppm").c_str());
    for (int i = 1; i < 5; i++) { swipe(300, 200, 60, 200); shot((out + "_" + std::to_string(i) + ".ppm").c_str()); }
  } else if (sc == "unwrap") {
    ui_start();
    run(600);
    swipe(300, 200, 60, 200); swipe(300, 200, 60, 200);   // pick the dog
    tap(205, 480);                                        // Unwrap
    int ts[] = {300, 700, 1100, 1500, 1900, 2400, 3200};
    uint32_t last = 0;
    for (int i = 0; i < 7; i++) { run(ts[i] - last); last = ts[i]; shot((out + "_" + std::to_string(i) + ".ppm").c_str()); }
  } else if (sc == "main") {
    pet_adopt((PetType)(argc > 3 ? atoi(argv[3]) : PET_BUNNY), hw_epoch());
    ui_start();
    run(800); shot((out + "_watch.ppm").c_str());
    swipe(350, 250, 50, 250); shot((out + "_pet.ppm").c_str());
    tap(100, 466);   // feed (now fed already? may refuse)
    run(300); shot((out + "_feed.ppm").c_str());
    swipe(350, 250, 50, 250); shot((out + "_settings.ppm").c_str());
    swipe(50, 250, 350, 250); swipe(50, 250, 350, 250); swipe(50, 250, 350, 250); shot((out + "_tools.ppm").c_str());
  }
  return 0;
}
