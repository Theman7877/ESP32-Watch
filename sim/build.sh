#!/bin/bash
# Host simulator build:  sim/build.sh <path-to-lvgl-9.3.0-root>
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; LV="$1"; OUT="${2:-/tmp/petsim}"
mkdir -p "$OUT/obj"
CF="-O1 -g0 -DLV_CONF_INCLUDE_SIMPLE -I$HERE/../include -I$LV -I$LV/src -w"
if [ ! -f "$OUT/liblvgl.a" ]; then
  find "$LV/src" -name '*.c' | xargs -P"$(nproc)" -I{} sh -c 'o="'$OUT'/obj/$(echo {} | md5sum | cut -c1-12).o"; gcc '"$CF"' -c {} -o $o'
  ar rcs "$OUT/liblvgl.a" "$OUT"/obj/*.o
fi
g++ -std=c++17 -O1 $CF -I"$HERE/../src" "$HERE"/*.cpp "$HERE"/../src/{pet,art,sound,ui_main,ui_watch,ui_pet,ui_tools,ui_picker,ui_calendar,ui_settings,ui_game,ui_name,ui_days,ui_events,ui_math,ui_jacks}.cpp "$HERE"/../src/events.cpp "$OUT/liblvgl.a" -lm -o "$OUT/sim"
echo built "$OUT/sim"
