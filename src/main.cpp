#include <Arduino.h>
#include <lvgl.h>
#include "hw.h"
#include "pet.h"
#include "ui.h"

void setup() {
  hw_init();
  pet_load();
  ui_start();
}

void loop() {
  hw_loop();
  lv_timer_handler();
  hw_wait(5);
}
