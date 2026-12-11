#include "art.h"
#include <math.h>
#include <stdlib.h>

static float g_s = 1.0f;
static inline int S(float v) { return (int)lroundf(v * g_s); }

// ------------------------------------------------------------ anim wrappers
static void a_tx(void* o, int32_t v)  { lv_obj_set_style_translate_x((lv_obj_t*)o, v, 0); }
static void a_ty(void* o, int32_t v)  { lv_obj_set_style_translate_y((lv_obj_t*)o, v, 0); }
static void a_rot(void* o, int32_t v) { lv_obj_set_style_transform_rotation((lv_obj_t*)o, v, 0); }
static void a_sx(void* o, int32_t v)  { lv_obj_set_style_transform_scale_x((lv_obj_t*)o, v, 0); }
static void a_sy(void* o, int32_t v)  { lv_obj_set_style_transform_scale_y((lv_obj_t*)o, v, 0); }
static void a_opa(void* o, int32_t v) { lv_obj_set_style_opa((lv_obj_t*)o, v, 0); }
static void a_x(void* o, int32_t v)   { lv_obj_set_x((lv_obj_t*)o, v); }
static void a_y(void* o, int32_t v)   { lv_obj_set_y((lv_obj_t*)o, v); }

static lv_anim_t* anim(void* var, lv_anim_exec_xcb_t cb, int from, int to, uint32_t ms,
                       lv_anim_path_cb_t path = lv_anim_path_ease_in_out) {
  static lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, var);
  lv_anim_set_exec_cb(&a, cb);
  lv_anim_set_values(&a, from, to);
  lv_anim_set_duration(&a, ms);
  lv_anim_set_path_cb(&a, path);
  return &a;
}

// ------------------------------------------------------------ shape helpers
static lv_obj_t* box(lv_obj_t* p, float cx, float cy, float w, float h, uint32_t col,
                     int radius = LV_RADIUS_CIRCLE, float rotDeg = 0) {
  lv_obj_t* o = lv_obj_create(p);
  lv_obj_remove_style_all(o);
  int W = S(w), H = S(h);
  lv_obj_set_size(o, W, H);
  lv_obj_set_pos(o, S(cx) - W / 2, S(cy) - H / 2);
  lv_obj_set_style_bg_color(o, lv_color_hex(col), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, radius == LV_RADIUS_CIRCLE ? LV_RADIUS_CIRCLE : S(radius), 0);
  lv_obj_remove_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_style_transform_pivot_x(o, W / 2, 0);
  lv_obj_set_style_transform_pivot_y(o, H / 2, 0);
  if (rotDeg != 0) lv_obj_set_style_transform_rotation(o, (int)(rotDeg * 10), 0);
  return o;
}
static lv_obj_t* ell(lv_obj_t* p, float cx, float cy, float w, float h, uint32_t col, float rot = 0) {
  return box(p, cx, cy, w, h, col, LV_RADIUS_CIRCLE, rot);
}
static lv_obj_t* arc(lv_obj_t* p, float cx, float cy, float d, int a0, int a1, float width, uint32_t col) {
  lv_obj_t* a = lv_arc_create(p);
  int D = S(d);
  lv_obj_set_size(a, D, D);
  lv_obj_set_pos(a, S(cx) - D / 2, S(cy) - D / 2);
  lv_obj_remove_style(a, NULL, LV_PART_KNOB);
  lv_obj_remove_flag(a, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
  lv_obj_set_style_bg_opa(a, LV_OPA_TRANSP, 0);
  lv_obj_set_style_arc_width(a, S(width), LV_PART_MAIN);
  lv_obj_set_style_arc_color(a, lv_color_hex(col), LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(a, true, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(a, LV_OPA_TRANSP, LV_PART_INDICATOR);
  lv_arc_set_bg_angles(a, a0, a1);
  return a;
}
static lv_obj_t* container(lv_obj_t* p, int w, int h) {
  lv_obj_t* o = lv_obj_create(p);
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, w, h);
  lv_obj_remove_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  return o;
}

// ------------------------------------------------------------ faces
static const uint32_t INK = 0x2B2233;

static void eyes(PetArt* a, lv_obj_t* p, float y, float dx, float w, float h, uint32_t col = INK,
                 float tilt = 0) {
  for (int i = 0; i < 2; i++) {
    float sx = i ? 1 : -1;
    lv_obj_t* e = ell(p, 100 + sx * dx, y, w, h, col, sx * tilt);
    lv_obj_t* hi = ell(e, 0, 0, w * 0.32f, w * 0.32f, 0xFFFFFF);
    // highlight sits top-left inside the eye (coordinates relative to e, scaled space)
    lv_obj_set_pos(hi, S(w * 0.18f), S(h * 0.16f));
    a->eye[i] = e;
  }
}
static void mouth(PetArt* a, lv_obj_t* p, float cx, float cy) {
  a->mouth = arc(p, cx, cy, 26, 25, 155, 4.5f, INK);
}

static void build_alien(PetArt* a, lv_obj_t* r) {
  const uint32_t G = 0x7ED957, GD = 0x5DBB3F;
  // antennae
  for (int i = 0; i < 2; i++) {
    float sx = i ? 1 : -1;
    box(r, 100 + sx * 28, 28, 5, 34, GD, 3, sx * 14);
    ell(r, 100 + sx * 34, 14, 16, 16, 0xFFE066);
  }
  ell(r, 100, 164, 62, 52, GD);                       // body
  ell(r, 76, 190, 26, 12, GD); ell(r, 124, 190, 26, 12, GD);   // feet
  ell(r, 100, 96, 124, 108, G);                       // head
  ell(r, 70, 74, 24, 12, 0xA8EE8A, -25);              // shine
  eyes(a, r, 98, 29, 30, 40, 0x1B1426, 18);
  ell(r, 100, 125, 7, 5, GD);                         // tiny nostril-ish dot
  mouth(a, r, 100, 124);
  ell(r, 56, 118, 14, 9, 0xF59FB5); ell(r, 144, 118, 14, 9, 0xF59FB5);
}

static void build_elf(PetArt* a, lv_obj_t* r) {
  const uint32_t SK = 0xF6D5B8, RED = 0xD62828, GRN = 0x2E8B57;
  ell(r, 100, 170, 72, 52, GRN);                      // tunic
  box(r, 100, 176, 72, 9, 0xFFD166, 4);               // belt
  box(r, 100, 176, 12, 12, 0xFFFFFF, 3);              // buckle
  ell(r, 82, 192, 26, 12, 0x8B2E2E); ell(r, 118, 192, 26, 12, 0x8B2E2E);
  // pointy ears
  box(r, 48, 106, 34, 14, SK, 7, -28); box(r, 152, 106, 34, 14, SK, 7, 28);
  box(r, 48, 106, 20, 7, 0xF2A99A, 4, -28); box(r, 152, 106, 20, 7, 0xF2A99A, 4, 28);
  ell(r, 100, 108, 94, 90, SK);                       // head
  // hat
  box(r, 100, 70, 98, 18, 0xFFFFFF, 9);
  box(r, 100, 56, 78, 28, RED, 14);
  box(r, 100, 40, 54, 26, RED, 13);
  box(r, 100, 25, 32, 24, RED, 12);
  ell(r, 112, 11, 20, 20, 0xFFFFFF);
  eyes(a, r, 102, 22, 14, 18);
  ell(r, 66, 120, 16, 10, 0xF59FB5); ell(r, 134, 120, 16, 10, 0xF59FB5);
  ell(r, 100, 111, 9, 7, 0xEBB59E);                   // nose
  mouth(a, r, 100, 117);
}

static void build_dog(PetArt* a, lv_obj_t* r) {
  const uint32_t TAN = 0xC8975A, DK = 0x6B4423, CR = 0xF2DEC0;
  box(r, 158, 150, 14, 44, TAN, 7, 35);               // tail
  ell(r, 100, 166, 84, 56, TAN);                      // body
  ell(r, 78, 190, 28, 14, CR); ell(r, 122, 190, 28, 14, CR);
  ell(r, 44, 98, 36, 70, DK, 14); ell(r, 156, 98, 36, 70, DK, -14);   // floppy ears
  ell(r, 100, 96, 100, 94, TAN);                      // head
  ell(r, 126, 78, 36, 34, DK);                        // eye patch
  ell(r, 100, 118, 58, 42, CR);                       // snout
  eyes(a, r, 86, 24, 14, 18);
  ell(r, 100, 106, 24, 15, 0x1E1E1E);                 // nose
  ell(r, 95, 103, 8, 4, 0x777777);
  a->tongue = box(r, 100, 138, 14, 20, 0xF28B9B, 7);
  lv_obj_add_flag(a->tongue, LV_OBJ_FLAG_HIDDEN);
  mouth(a, r, 100, 121);
}

static void build_cat(PetArt* a, lv_obj_t* r) {
  const uint32_t OR = 0xF4A261, ORD = 0xD9803F;
  lv_obj_t* tail = arc(r, 150, 150, 70, 270, 120, 13, OR);   // curled tail
  (void)tail;
  ell(r, 100, 166, 80, 54, OR);                       // body
  ell(r, 80, 190, 26, 13, 0xFFE9D6); ell(r, 120, 190, 26, 13, 0xFFE9D6);
  box(r, 62, 56, 42, 42, OR, 7, 45); box(r, 138, 56, 42, 42, OR, 7, 45);          // ears
  box(r, 62, 58, 22, 22, 0xF59FB5, 4, 45); box(r, 138, 58, 22, 22, 0xF59FB5, 4, 45);
  ell(r, 100, 102, 104, 92, OR);                      // head
  for (int i = -1; i <= 1; i++) box(r, 100 + i * 14, 66, 6, i == 0 ? 18 : 14, ORD, 3);  // stripes
  eyes(a, r, 96, 25, 15, 20);
  ell(r, 100, 108, 12, 8, 0xF2788F);                  // nose
  for (int i = 0; i < 2; i++) {
    float sx = i ? 1 : -1;
    for (int k = -1; k <= 1; k++) box(r, 100 + sx * 48, 116 + k * 7, 34, 2.5f, 0xFFF3E6, 2, sx * k * 9);
  }
  mouth(a, r, 100, 117);
}

static void build_bunny(PetArt* a, lv_obj_t* r) {
  const uint32_t W = 0xFBF4F1, PK = 0xF7B7C7;
  ell(r, 70, 46, 34, 88, W, -9); ell(r, 130, 46, 34, 88, W, 9);                   // ears
  ell(r, 70, 48, 16, 62, PK, -9); ell(r, 130, 48, 16, 62, PK, 9);
  ell(r, 100, 170, 82, 48, W);                        // body
  ell(r, 150, 176, 28, 28, 0xFFFFFF);                 // cotton tail
  ell(r, 78, 192, 28, 13, W); ell(r, 122, 192, 28, 13, W);
  ell(r, 100, 112, 98, 90, W);                        // head
  eyes(a, r, 106, 24, 14, 19);
  ell(r, 64, 126, 16, 10, PK); ell(r, 136, 126, 16, 10, PK);
  ell(r, 100, 115, 13, 9, 0xF2788F);                  // nose
  mouth(a, r, 100, 124);
  box(r, 95, 139, 9, 13, 0xFFFFFF, 3); box(r, 105, 139, 9, 13, 0xFFFFFF, 3);      // teeth
  lv_obj_set_style_border_width(lv_obj_get_child(r, -1), 1, 0);
  lv_obj_set_style_border_color(lv_obj_get_child(r, -1), lv_color_hex(0xD9CFCB), 0);
  lv_obj_set_style_border_width(lv_obj_get_child(r, -2), 1, 0);
  lv_obj_set_style_border_color(lv_obj_get_child(r, -2), lv_color_hex(0xD9CFCB), 0);
}

// ------------------------------------------------------------ public: pets
static void on_art_delete(lv_event_t* e) { delete (PetArt*)lv_event_get_user_data(e); }

PetArt* art_pet_create(lv_obj_t* parent, PetType t, float scale) {
  g_s = scale;
  PetArt* a = new PetArt();
  a->type = t; a->tongue = NULL; a->eyeOpen = 256; a->mood = MOOD_OK;
  a->root = container(parent, S(200), S(200));
  lv_obj_add_event_cb(a->root, on_art_delete, LV_EVENT_DELETE, a);
  switch (t) {
    case PET_ALIEN: build_alien(a, a->root); break;
    case PET_ELF:   build_elf(a, a->root);   break;
    case PET_DOG:   build_dog(a, a->root);   break;
    case PET_CAT:   build_cat(a, a->root);   break;
    case PET_BUNNY: build_bunny(a, a->root); break;
    default: break;
  }
  a->zzz = lv_label_create(a->root);
  lv_label_set_text(a->zzz, "z Z");
  lv_obj_set_style_text_font(a->zzz, &lv_font_montserrat_28, 0);
  lv_obj_set_style_text_color(a->zzz, lv_color_hex(0x9EC5FF), 0);
  lv_obj_set_pos(a->zzz, S(150), S(8));
  lv_obj_add_flag(a->zzz, LV_OBJ_FLAG_HIDDEN);
  for (int i = 0; i < 2; i++) {
    lv_obj_set_style_transform_pivot_x(a->eye[i], lv_obj_get_width(a->eye[i]) / 2, 0);
    lv_obj_set_style_transform_pivot_y(a->eye[i], lv_obj_get_height(a->eye[i]) / 2, 0);
  }
  lv_obj_set_style_transform_pivot_x(a->root, S(100), 0);
  lv_obj_set_style_transform_pivot_y(a->root, S(200), 0);
  return a;
}

void art_set_mood(PetArt* a, Mood m) {
  a->mood = m;
  switch (m) {
    case MOOD_HAPPY: lv_arc_set_bg_angles(a->mouth, 15, 165); break;
    case MOOD_OK:    lv_arc_set_bg_angles(a->mouth, 50, 130); break;
    case MOOD_SAD:   lv_arc_set_bg_angles(a->mouth, 205, 335); break;
    case MOOD_SLEEP: lv_arc_set_bg_angles(a->mouth, 60, 120); break;
  }
  if (a->tongue) {
    if (m == MOOD_HAPPY) lv_obj_remove_flag(a->tongue, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(a->tongue, LV_OBJ_FLAG_HIDDEN);
  }
  int open = (m == MOOD_SLEEP) ? 24 : (m == MOOD_SAD ? 200 : 256);
  a->eyeOpen = open;
  for (int i = 0; i < 2; i++) lv_obj_set_style_transform_scale_y(a->eye[i], open, 0);
  if (m == MOOD_SLEEP) lv_obj_remove_flag(a->zzz, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(a->zzz, LV_OBJ_FLAG_HIDDEN);
}

void art_blink(PetArt* a) {
  if (a->mood == MOOD_SLEEP) return;
  for (int i = 0; i < 2; i++) {
    lv_anim_t* an = anim(a->eye[i], a_sy, a->eyeOpen, 20, 90);
    lv_anim_set_reverse_duration(an, 110);
    lv_anim_start(an);
  }
}

void art_idle_bob(PetArt* a, int amp, int base) {
  lv_anim_delete(a->root, a_ty);
  lv_anim_t* an = anim(a->root, a_ty, base, base - amp, 1100);
  lv_anim_set_reverse_duration(an, 1100);
  lv_anim_set_repeat_count(an, LV_ANIM_REPEAT_INFINITE);
  lv_anim_start(an);
}

void art_jump(PetArt* a, int h, int times) {
  lv_anim_delete(a->root, a_ty);
  lv_anim_t* an = anim(a->root, a_ty, 0, -h, 220, lv_anim_path_ease_out);
  lv_anim_set_completed_cb(an, [](lv_anim_t* x) { lv_obj_set_style_translate_y((lv_obj_t*)x->var, 0, 0); });
  lv_anim_set_reverse_duration(an, 220);
  lv_anim_set_repeat_count(an, times);
  lv_anim_start(an);
}

void art_wiggle(PetArt* a) {
  lv_anim_t* an = anim(a->root, a_rot, -60, 60, 90);
  lv_anim_set_reverse_duration(an, 90);
  lv_anim_set_repeat_count(an, 4);
  lv_anim_start(an);
}

// ------------------------------------------------------------ public: present

PresentArt art_present_create(lv_obj_t* parent, PetType paperFor, PetType inside, float scale) {
  g_s = scale;
  const uint32_t P = pet_present_color(paperFor);
  const uint32_t RIB = 0xFFE27A;
  const float R = PRESENT_RISE;
  PresentArt pa;
  pa.root = container(parent, S(200), S(200 + R));
  lv_obj_add_flag(pa.root, LV_OBJ_FLAG_CLICKABLE);       // lets the caller attach tap handlers
  lv_obj_remove_flag(pa.root, LV_OBJ_FLAG_SCROLLABLE);

  // hidden pet, drawn first so the box front covers it
  pa.pet = art_pet_create(pa.root, inside, scale);
  lv_obj_set_pos(pa.pet->root, 0, S(R));
  lv_obj_set_style_translate_y(pa.pet->root, S(215), 0);

  g_s = scale;
  box(pa.root, 100, R + 152, 150, 90, P, 8);                       // box body
  box(pa.root, 100, R + 152, 24, 90, RIB, 0);                      // vertical ribbon
  box(pa.root, 100, R + 111, 150, 6, 0x000000, 0);                 // dark gap under lid
  lv_obj_set_style_bg_opa(lv_obj_get_child(pa.root, -1), LV_OPA_40, 0);

  pa.lid = container(pa.root, S(200), S(70));
  lv_obj_set_pos(pa.lid, 0, S(R + 60));
  lv_obj_set_style_transform_pivot_x(pa.lid, S(100), 0);
  lv_obj_set_style_transform_pivot_y(pa.lid, S(50), 0);
  box(pa.lid, 100, 56, 168, 32, P, 8);
  lv_obj_set_style_bg_color(lv_obj_get_child(pa.lid, -1), lv_color_lighten(lv_color_hex(P), 40), 0);
  box(pa.lid, 100, 56, 24, 32, RIB, 0);
  box(pa.lid, 78, 30, 48, 30, RIB, LV_RADIUS_CIRCLE, -24);         // bow loops
  box(pa.lid, 122, 30, 48, 30, RIB, LV_RADIUS_CIRCLE, 24);
  box(pa.lid, 78, 30, 26, 14, 0xE3B22E, LV_RADIUS_CIRCLE, -24);
  box(pa.lid, 122, 30, 26, 14, 0xE3B22E, LV_RADIUS_CIRCLE, 24);
  box(pa.lid, 100, 36, 22, 22, 0xF5CC4F, LV_RADIUS_CIRCLE);
  return pa;
}

struct OpenCtx { void (*done)(void*); void* user; };
static void open_done(lv_anim_t* a) {
  OpenCtx* c = (OpenCtx*)a->user_data;
  if (c->done) c->done(c->user);
  delete c;
}

// shake -> lid pops off -> pet springs up out of the box
void art_present_open(PresentArt* p, float scale, void (*done)(void*), void* user) {
  g_s = scale;
  lv_obj_t* lid = p->lid;
  lv_obj_t* root = p->root;
  // 1) shake the whole present
  lv_obj_set_style_transform_pivot_x(root, S(100), 0);
  lv_obj_set_style_transform_pivot_y(root, S(200 + PRESENT_RISE), 0);
  lv_anim_t* sh = anim(root, a_rot, -70, 70, 70);
  lv_anim_set_reverse_duration(sh, 70);
  lv_anim_set_repeat_count(sh, 6);
  lv_anim_set_completed_cb(sh, [](lv_anim_t* x) { lv_obj_set_style_transform_rotation((lv_obj_t*)x->var, 0, 0); });
  lv_anim_start(sh);
  // 2) lid flies off after the shake (~900 ms)
  lv_anim_t* l1 = anim(lid, a_ty, 0, -S(PRESENT_RISE + 160), 620, lv_anim_path_ease_out);
  lv_anim_set_delay(l1, 900); lv_anim_start(l1);
  lv_anim_t* l2 = anim(lid, a_rot, 0, 420, 620, lv_anim_path_ease_out);
  lv_anim_set_delay(l2, 900); lv_anim_start(l2);
  lv_anim_t* l3 = anim(lid, a_opa, 255, 0, 260);
  lv_anim_set_delay(l3, 1260); lv_anim_start(l3);
  // 3) pet springs out
  lv_anim_t* pt = anim(p->pet->root, a_ty, S(215), -S(96), 750, lv_anim_path_overshoot);
  lv_anim_set_delay(pt, 1000);
  OpenCtx* ctx = new OpenCtx{done, user};
  lv_anim_set_user_data(pt, ctx);
  lv_anim_set_completed_cb(pt, open_done);
  lv_anim_start(pt);
}

// ------------------------------------------------------------ public: bits and bobs
lv_obj_t* art_heart(lv_obj_t* parent, int size, uint32_t color) {
  lv_obj_t* h = container(parent, size, size);
  float f = size / 100.0f;
  g_s = f;
  ell(h, 30, 34, 52, 52, color);
  ell(h, 70, 34, 52, 52, color);
  box(h, 50, 56, 46, 46, color, 6, 45);
  return h;
}

static void confetti_done(lv_anim_t* a) { lv_obj_delete_async((lv_obj_t*)a->var); }

void art_confetti(lv_obj_t* parent, int cx, int cy, int count) {
  static const uint32_t cols[] = {0xFF5A5F, 0xFFD166, 0x06D6A0, 0x4CC9F0, 0xB388FF, 0xFF8FB1};
  for (int i = 0; i < count; i++) {
    int w = 8 + rand() % 8, h = 14 + rand() % 8;
    lv_obj_t* c = lv_obj_create(parent);
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, w, h);
    lv_obj_set_style_bg_color(c, lv_color_hex(cols[rand() % 6]), 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c, 2, 0);
    lv_obj_remove_flag(c, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_pos(c, cx, cy);
    int dx = (rand() % 360) - 180;
    int peak = cy - 120 - rand() % 160;
    uint32_t up = 450 + rand() % 250, dn = 900 + rand() % 500;
    lv_anim_t* ax = anim(c, a_x, cx, cx + dx, up + dn, lv_anim_path_ease_out);
    lv_anim_start(ax);
    lv_anim_t* ay = anim(c, a_y, cy, peak, up, lv_anim_path_ease_out);
    lv_anim_start(ay);
    lv_anim_t* ay2 = anim(c, a_y, peak, cy + 300, dn, lv_anim_path_ease_in);
    lv_anim_set_delay(ay2, up);
    lv_anim_set_completed_cb(ay2, confetti_done);
    lv_anim_start(ay2);
    lv_anim_t* ar = anim(c, a_rot, 0, 3600 * ((rand() & 1) ? 1 : -1), up + dn, lv_anim_path_linear);
    lv_anim_start(ar);
  }
}

void art_float_up(lv_obj_t* o, int dy, uint32_t ms) {
  lv_anim_t* a1 = anim(o, a_ty, 0, -dy, ms, lv_anim_path_ease_out);
  lv_anim_start(a1);
  lv_anim_t* a2 = anim(o, a_opa, 255, 0, ms, lv_anim_path_ease_in);
  lv_anim_set_completed_cb(a2, confetti_done);
  lv_anim_start(a2);
}
