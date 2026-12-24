# ESP32 Pet Watch

A Tamagotchi-style smartwatch for the Waveshare ESP32-S3-Touch-AMOLED-2.06.
Pick an alien, elf, dog, cat or bunny, unwrap it from a present, then raise it
while it lives on your wrist next to a normal watch (analog + digital face,
stopwatch, timer, steps, battery, brightness, set-time).

## How the pet works
- **Pick an animal** (swipe), receive it as a **wrapped present**. Keep Food, Fun, Energy and Clean at 90%+ for about
  3 hours of care and it hatches (progress pauses whenever a bar drops below 90% or the pet is asleep).
- Feed: the lid lifts, a treat drops in, the lid closes (present) / the pet eats it (hatched). Sleep: "Zzz" float out of the
  box. **Every button overrides the last action**, including waking a sleeping pet.
- Play opens **Pet Dash**, a 3-lane dodger: every treat caught adds Fun, 3 hits ends the run (costs a little energy; silent school/sleep rules apply). Steer by tap or wrist tilt (Settings > Pets > Game). "Dance / tricks" on its start card keeps the old behaviour: day 1 dance, from day 2 a menu to perform known tricks or teach one new trick per day. Serial `A` prints the accelerometer.
- It lives 5 days (Settings > Pets: 3 days / 5 days / never), then grows up and moves on.
- **Any bar reaching 0 and it runs away** (it never dies). Overnight bars never fall below 40%, and it wakes up hungry (<= 40% food).
- Sleep: you choose the bedtime and the hours (Settings > Pets > Sleep, max 12 h; default 8 PM for 10 h).
- **School Mode** (Settings > Pets > School Mode): during the chosen hours (default 8 AM-3 PM, Mon-Fri) the pet naps,
  needs drain at a quarter speed, and **all sounds are off**.
- **Sound** (Settings > Sound): on/off, volume, test. Alerts: a soft beep when a bar drops under 30%, a louder one under 10%,
  repeated every 15 / 5 minutes. No pet alerts while it sleeps; the timer alarm still rings (but not in School Mode).
  Serial command `B` plays a test melody.

## Screens (swipe left/right)
Stopwatch/Timer | Days Until (gear = choose Thanksgiving, Christmas, Valentine's, 4th of July, my birthday, family birthdays) | Calendar (tap a date for details) | Watch face | Pet | Settings (Date & Time, My name, Watch face, Days Until > Take me there, Brightness, Sound, Pets)

Pets are currently drawn from LVGL shapes (`src/art.cpp`); real sprite art can be swapped in later.

## Build and flash
```
pip install platformio
pio run -t upload --upload-port /dev/ttyACM0
```
Set the clock over USB serial (115200): `T 2026-12-11 14:05:09`

## Desktop simulator (renders screenshots, no hardware needed)
```
sim/build.sh <path-to-lvgl-9.3.0> /tmp/petsim
/tmp/petsim/sim picker /tmp/shot      # or: unwrap, main
```

## Layout
- `src/hw.*` board drivers (display, touch, RTC, IMU, PMU), `src/pet.*` pet state, `src/art.*` artwork, `src/ui_*.cpp` screens
- `sim/` host simulator, `lib/Arduino_DriveBus` Waveshare touch driver

## Events
One event list (name, date, type Birthday/School/Holiday/Other, every year or once) feeds both the Calendar and Days Until.
Calendar: colored dots per type; tap a date > Add event, tap an event to edit/delete. Days Until: soonest first; the gear picks
which types and ready-made holidays to show, and opens the full event list. A School event marked "No school" pauses School Mode
that day. Old Days Until birthdays are migrated on first boot (NVS key "events", from "days").

## Math Time
Play now asks Pet Dash or Math Time. Math Time is 10 multiple-choice questions while the pet sits on screen blinking and
"thinking"; it cheers on right answers (+Fun each) and looks puzzled on wrong ones (the right answer shows in green).
Grade level (K-8) is in Settings > Math Game and drives the question types (K counting/adding up to grade 8 equations and roots). Key "mathgrade".

## Jumping Jacks
Play > Jumping Jacks: hold the watch in one hand and do jumping jacks (3-2-1 countdown, then the pet hops with every jack).
`hw_jacks()` in hw.cpp counts landing "bumps" from the accelerometer (125 Hz, steps are paused meanwhile); two bumps = one jack.
Sensitivity Low/Medium/High (keys "jacksens", best score "jackbest") sets the bump threshold. It ends on Finish, after 15 s without a jack,
or after 10 minutes. Every 2 jacks add 1 Fun (max +30); 10+ jacks cost the pet a little Energy. Serial command `J` prints bumps/motion to tune the thresholds.
