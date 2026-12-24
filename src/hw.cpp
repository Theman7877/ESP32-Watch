// Device implementation of hw.h for the Waveshare ESP32-S3-Touch-AMOLED-2.06.
#include "hw.h"
#include "pin_config.h"
#include <Arduino.h>
#include <Wire.h>
#include "driver/i2s.h"
#include "es8311.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>
#include <Preferences.h>
#include <time.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include <Arduino_DriveBus_Library.h>
#include <SensorPCF85063.hpp>
#include <SensorQMI8658.hpp>
#include <XPowersLib.h>

// ---------------------------------------------------------------- display
static Arduino_DataBus* bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1,
                                                    LCD_SDIO2, LCD_SDIO3);
// NOTE: the registry (moononournation) CO5300 ctor takes an extra `ips` bool after the rotation;
// Waveshare's bundled fork does not. Copying their example args verbatim shifts w/h and the panel
// then only updates a thin strip. Keep `false` below.
static Arduino_CO5300* gfx = new Arduino_CO5300(bus, LCD_RESET, 0 /*rotation*/, false /*ips*/,
                                             LCD_WIDTH, LCD_HEIGHT, 22, 0, 0, 0);

// ---------------------------------------------------------------- touch
static std::shared_ptr<Arduino_IIC_DriveBus> iicBus =
    std::make_shared<Arduino_HWIIC>(IIC_SDA, IIC_SCL, &Wire);
static void touchIrq();
static std::unique_ptr<Arduino_IIC> touch(
    new Arduino_FT3x68(iicBus, FT3168_DEVICE_ADDRESS, DRIVEBUS_DEFAULT_VALUE, TP_INT, touchIrq));
static void touchIrq() { touch->IIC_Interrupt_Flag = true; }

static SensorPCF85063 rtc;
static SensorQMI8658  imu;
static XPowersPMU     pmu;
static Preferences    prefs;

static bool rtcOk = false, imuOk = false, pmuOk = false;

// ---------------------------------------------------------------- LVGL glue
static void flushCb(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  gfx->draw16bitRGBBitmap(a->x1, a->y1, (uint16_t*)px, lv_area_get_width(a), lv_area_get_height(a));
  lv_display_flush_ready(d);
}

// CO5300 wants even-aligned update windows.
static void roundCb(lv_event_t* e) {
  lv_area_t* a = (lv_area_t*)lv_event_get_param(e);
  a->x1 &= ~1; a->y1 &= ~1; a->x2 |= 1; a->y2 |= 1;
}

static void touchRead(lv_indev_t*, lv_indev_data_t* data) {
  static int32_t lx = 0, ly = 0;
  static bool down = false;
  static uint32_t lastTouchMs = 0;
  // The FT3168 sleeps in monitor mode and NACKs I2C until it raises INT, so only
  // talk to it after an interrupt (or while a finger is known to be down).
  if (touch->IIC_Interrupt_Flag || down) {
    touch->IIC_Interrupt_Flag = false;
    int n = (int)touch->IIC_Read_Device_Value(Arduino_IIC_Touch::Value_Information::TOUCH_FINGER_NUMBER);
    if (n > 0) {
      lx = (int32_t)touch->IIC_Read_Device_Value(Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_X);
      ly = (int32_t)touch->IIC_Read_Device_Value(Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_Y);
      down = true; lastTouchMs = millis();
    } else if (millis() - lastTouchMs > 60) {
      down = false;
    }
  }
  data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  data->point.x = lx;
  data->point.y = ly;
}

// ---------------------------------------------------------------- pedometer
static uint32_t steps = 0, stepsSaved = 0, lastStepMs = 0, stepDay = 0;
static float avgMag = 1.0f, lpMag = 1.0f;
static bool armed = true;
static uint32_t lastImuMs = 0, lastPmuMs = 0, lastStepSave = 0;
static int battPct = -1; static bool charging = false;

static float tiltVal = 0, lastAx = 0, lastAy = 0, lastAz = 0;
float hw_tilt() { return tiltVal; }

// Jumping jacks: while the game runs, each landing "bump" is detected here (125 Hz) and two bumps make one jack.
static bool jackOn = false, jackArmed = true;
static uint8_t jackSens = 1;
static uint32_t jackBumps = 0, jackLastMs = 0;
static float jackMotion = 0;
void hw_jacks_begin(uint8_t sens) { jackSens = sens > 2 ? 1 : sens; jackBumps = 0; jackMotion = 0; jackLastMs = 0; jackArmed = true; jackOn = true; }
void hw_jacks_end() { jackOn = false; }
uint16_t hw_jacks() { return (uint16_t)(jackBumps / 2); }
uint16_t hw_jack_bumps() { return (uint16_t)jackBumps; }
float hw_motion() { return jackMotion; }

static void pollSteps() {
  if (!imuOk || !imu.getDataReady()) return;
  float x, y, z;
  if (!imu.getAccelerometer(x, y, z)) return;
  float mag = sqrtf(x * x + y * y + z * z);
  lastAx = x; lastAy = y; lastAz = z;
  { float t = x / (avgMag > 0.01f ? avgMag : 1.0f); t = t < -1 ? -1 : (t > 1 ? 1 : t); tiltVal += (t - tiltVal) * 0.2f; }
  avgMag += (mag - avgMag) * 0.01f;            // slow baseline (~gravity, whatever the unit)
  lpMag  += (mag - lpMag) * 0.35f;             // light smoothing
  float n = (lpMag - avgMag) / (avgMag > 0.01f ? avgMag : 1.0f);
  uint32_t now = millis();
  if (jackOn) {
    static const float HI[3] = {0.9f, 0.6f, 0.4f};         // Low / Medium / High sensitivity
    float hi = HI[jackSens];
    jackMotion = n > jackMotion ? n : jackMotion * 0.97f;
    if (jackArmed && n > hi && now - jackLastMs > 250) { jackBumps++; jackLastMs = now; jackArmed = false; }
    else if (n < hi * 0.4f) jackArmed = true;
    return;                                                // jumping is not walking: no steps while the game runs
  }
  if (armed && n > 0.12f && now - lastStepMs > 280) { steps++; lastStepMs = now; armed = false; }
  else if (n < 0.03f) armed = true;
}

// ---------------------------------------------------------------- time
static uint32_t toEpoch(int y, int mo, int d, int h, int mi, int s) {
  struct tm t = {};
  t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi; t.tm_sec = s;
  return (uint32_t)mktime(&t);
}

WTime hw_now() {
  WTime w = {2026, 1, 1, 0, 0, 0, 0};
  if (rtcOk) {
    RTC_DateTime t = rtc.getDateTime();
    w.y = t.getYear(); w.mo = t.getMonth(); w.d = t.getDay();
    w.h = t.getHour(); w.mi = t.getMinute(); w.s = t.getSecond();
  }
  time_t e = (time_t)toEpoch(w.y, w.mo, w.d, w.h, w.mi, w.s);
  struct tm tmv; gmtime_r(&e, &tmv);
  w.wday = tmv.tm_wday;
  return w;
}
uint32_t hw_epoch() { WTime w = hw_now(); return toEpoch(w.y, w.mo, w.d, w.h, w.mi, w.s); }
static bool clockLost = false;
static uint32_t lastTimeMs = 0;
bool hw_clock_lost() { return clockLost; }
static void saveLastTime() {
  if (!rtcOk || clockLost) return;
  uint32_t e = hw_epoch();
  prefs.putUInt("lasttime", e);

}
void hw_set_time(int y, int mo, int d, int h, int mi, int s) {
  if (rtcOk) rtc.setDateTime(y, mo, d, h, mi, s);
  clockLost = false;
  saveLastTime();
}

static void seedRtcFromBuildTime() {
  static const char* months = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char mon[4] = {0}; int d, y, h, mi, s;
  sscanf(__DATE__, "%3s %d %d", mon, &d, &y);
  sscanf(__TIME__, "%d:%d:%d", &h, &mi, &s);
  int mo = (strstr(months, mon) - months) / 3 + 1;
  hw_set_time(y, mo, d, h, mi, s);
}

// ---------------------------------------------------------------- public API
void hw_init() {
  Serial.begin(115200);
  Wire.begin(IIC_SDA, IIC_SCL);
  Wire.setClock(400000);

  pmuOk = pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (pmuOk) {
    pmu.enableBattDetection(); pmu.enableBattVoltageMeasure(); pmu.enableVbusVoltageMeasure();
    pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
    pmu.clearIrqStatus();
    pmu.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);          // PWR button short press (long press = hardware power off)
  }
  pinMode(0, INPUT_PULLUP);                                  // BOOT button

  gfx->begin();
  gfx->setBrightness(180);
  gfx->fillScreen(RGB565_BLACK);

  // The FT3168 only answers I2C after a reset pulse on TP_RESET
  pinMode(TP_RESET, OUTPUT);
  digitalWrite(TP_RESET, LOW);  delay(20);
  digitalWrite(TP_RESET, HIGH); delay(150);
  int tries = 0;
  while (!touch->begin() && tries++ < 5) delay(100);
  Serial.printf("touch begin tries=%d\n", tries);
  touch->IIC_Write_Device_State(Arduino_IIC_Touch::Device::TOUCH_POWER_MODE,
                                Arduino_IIC_Touch::Device_Mode::TOUCH_POWER_MONITOR);

  rtcOk = rtc.begin(Wire, IIC_SDA, IIC_SCL);
  if (rtcOk && rtc.getDateTime().getYear() < 2025) {          // the clock chip lost power (battery ran flat): start from the last time we knew
    uint32_t last = prefs.getUInt("lasttime", 0);
    if (last > 1700000000UL) {
      time_t e = (time_t)last; struct tm tv; gmtime_r(&e, &tv);
      rtc.setDateTime(tv.tm_year + 1900, tv.tm_mon + 1, tv.tm_mday, tv.tm_hour, tv.tm_min, tv.tm_sec);
    } else seedRtcFromBuildTime();
    clockLost = true;                                          // the UI asks the user to set the real time
  }

  imuOk = imu.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (imuOk) {
    imu.configAccelerometer(SensorQMI8658::ACC_RANGE_4G, SensorQMI8658::ACC_ODR_125Hz,
                            SensorQMI8658::LPF_MODE_0);
    imu.enableAccelerometer();
  }

  prefs.begin("watch", false);
  stepDay = prefs.getUInt("stepday", 0);
  steps = stepsSaved = prefs.getUInt("steps", 0);

  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return millis(); });
  const uint32_t bufPx = LCD_WIDTH * 40;
  void* b1 = heap_caps_malloc(bufPx * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  void* b2 = heap_caps_malloc(bufPx * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  lv_display_t* disp = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
  lv_display_set_flush_cb(disp, flushCb);
  lv_display_set_buffers(disp, b1, b2, bufPx * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_add_event_cb(disp, roundCb, LV_EVENT_INVALIDATE_AREA, NULL);

  lv_indev_t* in = lv_indev_create();
  lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(in, touchRead);
}

static int powerMode = HW_POWER_ACTIVE;
static volatile bool audioBusy = false;
void hw_power(int mode) {
  if (mode == powerMode) return;
  powerMode = mode;
  setCpuFrequencyMhz(mode == HW_POWER_ACTIVE ? 240 : 80);     // APB stays 80 MHz, so I2C/SPI/I2S are unaffected
}
void hw_wait(uint32_t ms) {
  if (powerMode == HW_POWER_OFF && !audioBusy && !(pmuOk && pmu.isVbusIn())) {
    esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000);
    esp_light_sleep_start();
  } else {
    delay(ms);
  }
}

static uint8_t btnBits = 0;
uint8_t hw_buttons() { uint8_t b = btnBits; btnBits = 0; return b; }
static void pollButtons(uint32_t now) {
  static uint32_t lastMs = 0, bootDownAt = 0;
  static bool bootWas = false;
  if (now - lastMs < 30) return;
  lastMs = now;
  bool down = digitalRead(0) == LOW;
  if (down && !bootWas) bootDownAt = now ? now : 1;
  if (!down && bootWas && bootDownAt && now - bootDownAt > 40) btnBits |= HW_BTN_BOOT;   // counted on release, debounced
  if (!down) bootDownAt = 0;
  bootWas = down;
  static uint32_t lastPmuIrq = 0;
  if (pmuOk && now - lastPmuIrq >= 60) {
    lastPmuIrq = now;
    pmu.getIrqStatus();
    if (pmu.isPekeyShortPressIrq()) btnBits |= HW_BTN_PWR;
    pmu.clearIrqStatus();
  }
}

void hw_loop() {
  uint32_t now = millis();
  pollButtons(now);
  if (now - lastImuMs >= 4) { lastImuMs = now; pollSteps(); }

  if (now - lastPmuMs >= 5000 || lastPmuMs == 0) {
    lastPmuMs = now ? now : 1;
    if (pmuOk) { battPct = pmu.isBatteryConnect() ? pmu.getBatteryPercent() : -1; charging = pmu.isCharging(); }
  }

  if (rtcOk && !clockLost && now - lastTimeMs >= 600000) { lastTimeMs = now; saveLastTime(); }   // remember the time for after a dead battery

  // new day -> reset steps
  WTime t = hw_now();
  uint32_t day = (uint32_t)t.y * 10000 + t.mo * 100 + t.d;
  if (stepDay != day) { stepDay = day; steps = 0; prefs.putUInt("stepday", day); prefs.putUInt("steps", 0); stepsSaved = 0; }
  if (steps != stepsSaved && now - lastStepSave > 60000) {
    lastStepSave = now; stepsSaved = steps; prefs.putUInt("steps", steps);
  }

  // Host can set the clock over USB serial:  "T 2026-12-11 14:05:09\n"
  while (Serial.available()) {
    String l = Serial.readStringUntil('\n');
    int y, mo, d, h, mi, s;
    if (sscanf(l.c_str(), "T %d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &s) == 6) {
      hw_set_time(y, mo, d, h, mi, s);
      Serial.println("clock set");
    } else if (l[0] == 'A') {                                    // "A": print accelerometer (to check tilt direction)
      Serial.printf("accel x=%.2f y=%.2f z=%.2f tilt=%.2f\n", lastAx, lastAy, lastAz, tiltVal);
    } else if (l[0] == 'J') {                                    // "J": jumping-jack detector state (to tune the thresholds)
      Serial.printf("jacks=%u bumps=%u motion=%.2f\n", (unsigned)hw_jacks(), (unsigned)hw_jack_bumps(), hw_motion());
    } else if (l[0] == 'B') {                                    // "B": play a test melody (speaker check)
      static const uint16_t f[] = {523, 659, 784, 1047}, ms[] = {120, 120, 120, 220};
      hw_tones(f, ms, 4, 60);
      Serial.println("beep");
    }
  }
}

int  hw_battery_pct() { return battPct; }
bool hw_charging()    { return charging; }
void hw_brightness(uint8_t v) { gfx->setBrightness(v); }
uint32_t hw_steps()   { return steps; }

bool hw_store_read(const char* key, void* buf, size_t len) {
  return prefs.getBytesLength(key) == len && prefs.getBytes(key, buf, len) == len;
}
void hw_store_write(const char* key, const void* buf, size_t len) { prefs.putBytes(key, buf, len); }
size_t hw_store_read_prefix(const char* key, void* buf, size_t len) {
  size_t have = prefs.getBytesLength(key);
  if (!have) return 0;
  uint8_t* tmp = (uint8_t*)malloc(have);
  if (!tmp) return 0;
  size_t got = prefs.getBytes(key, tmp, have);
  if (got == have) memcpy(buf, tmp, have < len ? have : len); else have = 0;
  free(tmp);
  return have;
}

// ------------------------------------------------------------------ audio
// ES8311 codec + NS4150 amp (enable on GPIO46). The codec/I2S are brought up on first use, from the audio task.
#define AUDIO_RATE  16000
static struct { uint16_t f[HW_TONES_MAX], ms[HW_TONES_MAX]; int n; int vol; volatile uint32_t gen; } aq;
static TaskHandle_t audioTask = NULL;
static bool audioReady = false;

static bool audio_init() {
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = AUDIO_RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = 256;
  cfg.tx_desc_auto_clear = true;
  cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
  if (i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL) != ESP_OK) return false;
  i2s_pin_config_t pins = {};
  pins.mck_io_num = 16; pins.bck_io_num = 41; pins.ws_io_num = 45; pins.data_out_num = 40; pins.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_set_pin(I2S_NUM_0, &pins) != ESP_OK) return false;
  pinMode(46, OUTPUT); digitalWrite(46, LOW);
  es8311_handle_t es = es8311_create(0, ES8311_ADDRESS_0);
  if (!es) return false;
  es8311_clock_config_t clk = {false, false, true, AUDIO_RATE * 256, AUDIO_RATE};
  if (es8311_init(es, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) return false;
  es8311_sample_frequency_config(es, clk.mclk_frequency, clk.sample_frequency);
  es8311_voice_volume_set(es, 80, NULL);
  return true;
}

static void audio_run(void*) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    if (!audioReady) { audioReady = audio_init(); Serial.printf("audio init %s\n", audioReady ? "ok" : "FAILED"); }
    if (!audioReady) { audioBusy = false; continue; }
    uint32_t gen;
    do {
      gen = aq.gen;
      uint16_t f[HW_TONES_MAX], ms[HW_TONES_MAX]; int n = aq.n, vol = aq.vol;
      memcpy(f, aq.f, sizeof f); memcpy(ms, aq.ms, sizeof ms);
      digitalWrite(46, HIGH);                                   // amp on
      static int16_t buf[256 * 2];
      size_t wr;
      memset(buf, 0, sizeof buf);
      i2s_write(I2S_NUM_0, buf, sizeof buf, &wr, portMAX_DELAY);   // a moment of silence first: no pop
      float amp = 14000.0f * (vol / 100.0f) * (vol / 100.0f) + 600.0f, ph = 0;
      for (int i = 0; i < n && gen == aq.gen; i++) {
        int total = (int)((long)ms[i] * AUDIO_RATE / 1000), done = 0;
        while (done < total && gen == aq.gen) {
          int chunk = total - done < 256 ? total - done : 256;
          for (int k = 0; k < chunk; k++) {
            int pos = done + k;
            float env = 1.0f;                                    // 8 ms fade in/out avoids clicks
            int fade = AUDIO_RATE / 125;
            if (pos < fade) env = (float)pos / fade; else if (total - pos < fade) env = (float)(total - pos) / fade;
            int16_t s = 0;
            if (f[i]) { ph += 2.0f * (float)M_PI * f[i] / AUDIO_RATE; if (ph > 6.2831853f) ph -= 6.2831853f;
                        s = (int16_t)(amp * env * (sinf(ph) + 0.25f * sinf(3 * ph)) * 0.8f); }
            buf[2 * k] = buf[2 * k + 1] = s;
          }
          i2s_write(I2S_NUM_0, buf, chunk * 4, &wr, portMAX_DELAY);
          done += chunk;
        }
      }
      memset(buf, 0, sizeof buf);
      i2s_write(I2S_NUM_0, buf, sizeof buf, &wr, portMAX_DELAY);
      i2s_zero_dma_buffer(I2S_NUM_0);
      digitalWrite(46, LOW);
    } while (gen != aq.gen);
    audioBusy = false;                                      // replaced mid-play: start the new one
  }
}

void hw_tones(const uint16_t* freq, const uint16_t* ms, int n, int volume) {
  audioBusy = true;
  if (n > HW_TONES_MAX) n = HW_TONES_MAX;
  if (!audioTask) xTaskCreatePinnedToCore(audio_run, "audio", 6144, NULL, 2, &audioTask, 0);
  memcpy(aq.f, freq, n * 2); memcpy(aq.ms, ms, n * 2);
  aq.n = n; aq.vol = volume; aq.gen++;
  xTaskNotifyGive(audioTask);
}
