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
static void a_sc(void* o, int32_t v)  { lv_obj_set_style_transform_scale((lv_obj_t*)o, v, 0); }
static void a_noop(void*, int32_t)    {}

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
  a->type = t; a->tongue = NULL; a->eyeOpen = 256; a->mood = MOOD_OK; a->scale = scale;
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
static void* const FOOD_TAG = (void*)0xF00D;

PresentArt art_present_create(lv_obj_t* parent, PetType paperFor, PetType inside, float scale, int rise) {
  g_s = scale;
  const uint32_t P = pet_present_color(paperFor);
  const uint32_t RIB = 0xFFE27A;
  const float R = (float)rise;
  PresentArt pa;
  pa.rise = rise; pa.scale = scale;
  pa.root = container(parent, S(200), S(200 + R));
  lv_obj_add_flag(pa.root, LV_OBJ_FLAG_CLICKABLE);       // lets the caller attach tap handlers
  lv_obj_set_style_transform_pivot_x(pa.root, S(100), 0);
  lv_obj_set_style_transform_pivot_y(pa.root, S(200 + R), 0);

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

static void reset_root(lv_obj_t* r) {
  lv_anim_delete(r, NULL);
  lv_obj_set_style_translate_x(r, 0, 0);
  lv_obj_set_style_translate_y(r, 0, 0);
  lv_obj_set_style_transform_rotation(r, 0, 0);
  lv_obj_set_style_transform_scale_x(r, 256, 0);
  lv_obj_set_style_transform_scale_y(r, 256, 0);
  lv_obj_set_style_transform_pivot_x(r, lv_obj_get_width(r) / 2, 0);
  lv_obj_set_style_transform_pivot_y(r, lv_obj_get_height(r), 0);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_HIDDEN);
}

void art_present_reset(PresentArt* p) {
  reset_root(p->root);
  lv_anim_delete(p->lid, NULL);
  lv_obj_set_style_translate_y(p->lid, 0, 0);
  lv_obj_set_style_transform_rotation(p->lid, 0, 0);
  lv_obj_set_style_opa(p->lid, 255, 0);
  for (int32_t i = (int32_t)lv_obj_get_child_count(p->root) - 1; i >= 0; i--) {   // stray food
    lv_obj_t* ch = lv_obj_get_child(p->root, i);
    if (lv_obj_get_user_data(ch) == FOOD_TAG) lv_obj_delete(ch);
  }
}

struct OpenCtx { void (*done)(void*); void* user; };
static void open_done(lv_anim_t* a) {
  OpenCtx* c = (OpenCtx*)a->user_data;
  if (c->done) c->done(c->user);
  delete c;
}

// shake -> lid pops off -> pet springs up out of the box
void art_present_open(PresentArt* p, void (*done)(void*), void* user) {
  g_s = p->scale;
  lv_obj_t* lid = p->lid;
  lv_obj_t* root = p->root;
  lv_anim_t* sh = anim(root, a_rot, -70, 70, 70);
  lv_anim_set_reverse_duration(sh, 70);
  lv_anim_set_repeat_count(sh, 6);
  lv_anim_set_completed_cb(sh, [](lv_anim_t* x) { lv_obj_set_style_transform_rotation((lv_obj_t*)x->var, 0, 0); });
  lv_anim_start(sh);
  lv_anim_t* l1 = anim(lid, a_ty, 0, -S(p->rise + 160), 620, lv_anim_path_ease_out);
  lv_anim_set_delay(l1, 900); lv_anim_start(l1);
  lv_anim_t* l2 = anim(lid, a_rot, 0, 420, 620, lv_anim_path_ease_out);
  lv_anim_set_delay(l2, 900); lv_anim_start(l2);
  lv_anim_t* l3 = anim(lid, a_opa, 255, 0, 260);
  lv_anim_set_delay(l3, 1260); lv_anim_start(l3);
  int fromY = lv_obj_get_style_translate_y(p->pet->root, 0);
  lv_anim_delete(p->pet->root, NULL);
  lv_anim_t* pt = anim(p->pet->root, a_ty, fromY, -S(96), 750, lv_anim_path_overshoot);
  lv_anim_set_delay(pt, 1000);
  OpenCtx* ctx = new OpenCtx{done, user};
  lv_anim_set_user_data(pt, ctx);
  lv_anim_set_completed_cb(pt, open_done);
  lv_anim_start(pt);
}

static void delete_var_cb(lv_anim_t* a) { lv_obj_delete_async((lv_obj_t*)a->var); }

// lid lifts, a treat drops in behind the front of the box, lid closes, box gulps
void art_present_feed(PresentArt* p, int kind) {
  g_s = p->scale;
  const float R = (float)p->rise;
  lv_obj_t* lid = p->lid;
  lv_anim_t* a1 = anim(lid, a_ty, 0, -S(46), 240, lv_anim_path_overshoot); lv_anim_start(a1);
  lv_anim_t* a2 = anim(lid, a_rot, 0, -170, 240, lv_anim_path_overshoot);  lv_anim_start(a2);

  int fs = S(46);
  lv_obj_t* f = art_food(p->root, kind, fs);
  g_s = p->scale;
  lv_obj_set_user_data(f, FOOD_TAG);
  lv_obj_move_to_index(f, 1);                       // behind the box front, in front of the hidden pet
  lv_obj_set_pos(f, S(100) - fs / 2, S(R + 10));
  lv_obj_set_style_transform_pivot_x(f, fs / 2, 0);
  lv_obj_set_style_transform_pivot_y(f, fs / 2, 0);
  lv_anim_t* f1 = anim(f, a_y, S(R + 10), S(R + 150), 620, lv_anim_path_ease_in);
  lv_anim_set_delay(f1, 260);
  lv_anim_set_completed_cb(f1, delete_var_cb);
  lv_anim_start(f1);
  lv_anim_t* f2 = anim(f, a_sc, 256, 150, 620, lv_anim_path_linear);
  lv_anim_set_delay(f2, 260); lv_anim_start(f2);

  lv_anim_t* c1 = anim(lid, a_ty, -S(46), 0, 220, lv_anim_path_overshoot);
  lv_anim_set_delay(c1, 960); lv_anim_start(c1);
  lv_anim_t* c2 = anim(lid, a_rot, -170, 0, 220, lv_anim_path_overshoot);
  lv_anim_set_delay(c2, 960); lv_anim_start(c2);
  lv_anim_t* g1 = anim(p->root, a_sy, 256, 236, 110, lv_anim_path_ease_out);   // gulp
  lv_anim_set_reverse_duration(g1, 140);
  lv_anim_set_delay(g1, 1170);
  lv_anim_set_completed_cb(g1, [](lv_anim_t* x) { lv_obj_set_style_transform_scale_y((lv_obj_t*)x->var, 256, 0); });
  lv_anim_start(g1);
}

void art_present_wiggle(PresentArt* p, int strength) {
  int amp = 50 + strength * 6 / 10;                       // 5 deg .. 11 deg
  lv_anim_t* an = anim(p->root, a_rot, -amp, amp, 90);
  lv_anim_set_reverse_duration(an, 90);
  lv_anim_set_repeat_count(an, 4 + strength / 25);
  lv_anim_set_completed_cb(an, [](lv_anim_t* x) { lv_obj_set_style_transform_rotation((lv_obj_t*)x->var, 0, 0); });
  lv_anim_start(an);
}

void art_present_peek(PresentArt* p) {
  g_s = p->scale;
  lv_obj_t* r = p->pet->root;
  lv_anim_delete(r, NULL);
  lv_anim_t* up = anim(r, a_ty, S(215), S(52), 650, lv_anim_path_overshoot);
  lv_anim_set_completed_cb(up, [](lv_anim_t* x) {
    lv_obj_t* o = (lv_obj_t*)x->var;
    lv_anim_t* b = anim(o, a_ty, lv_obj_get_style_translate_y(o, 0), lv_obj_get_style_translate_y(o, 0) - 14, 520);
    lv_anim_set_reverse_duration(b, 520);
    lv_anim_set_repeat_count(b, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(b);
  });
  lv_anim_start(up);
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

// ------------------------------------------------------------ food
lv_obj_t* art_food(lv_obj_t* parent, int kind, int size_px) {
  lv_obj_t* f = container(parent, size_px, size_px);
  g_s = size_px / 100.0f;
  switch (kind) {
    case FOOD_APPLE:
      ell(f, 50, 56, 78, 74, 0xE53935);
      ell(f, 36, 42, 16, 10, 0xFF8A80, -30);
      box(f, 52, 16, 6, 20, 0x6D4C41, 3);
      ell(f, 66, 14, 28, 14, 0x43A047, 30);
      break;
    case FOOD_COOKIE:
      ell(f, 50, 50, 84, 84, 0xD9A066);
      ell(f, 50, 50, 70, 70, 0xE6B97F);
      ell(f, 34, 38, 12, 12, 0x5D4037); ell(f, 60, 34, 12, 12, 0x5D4037);
      ell(f, 44, 62, 12, 12, 0x5D4037); ell(f, 68, 58, 11, 11, 0x5D4037);
      break;
    default:   // candy cane
      box(f, 50, 56, 18, 78, 0xFFFFFF, 9, 28);
      for (int i = 0; i < 4; i++) box(f, 50 + (i - 1.5f) * -11, 56 + (i - 1.5f) * 20, 18, 9, 0xE53935, 4, 28);
      box(f, 62, 14, 40, 18, 0xFFFFFF, 9, -10);
      break;
  }
  lv_obj_set_style_transform_pivot_x(f, size_px / 2, 0);
  lv_obj_set_style_transform_pivot_y(f, size_px / 2, 0);
  return f;
}

static void a_mouth_open(void* o, int32_t v) {   // v = half-width of the smile arc, degrees
  lv_arc_set_bg_angles((lv_obj_t*)o, (uint32_t)(90 - v + 360) % 360, (uint32_t)(90 + v) % 360);
}

void art_pet_eat(PetArt* a, lv_obj_t* fx, int kind, int food_px) {
  lv_area_t ma, fa;
  lv_obj_get_coords(a->mouth, &ma);
  lv_obj_get_coords(fx, &fa);
  int mx = (ma.x1 + ma.x2) / 2 - fa.x1;
  int my = (ma.y1 + ma.y2) / 2 - fa.y1 + lv_obj_get_height(a->mouth) / 5;
  lv_obj_t* f = art_food(fx, kind, food_px);
  int sx = mx + 90, sy = my - 230;
  lv_obj_set_pos(f, sx - food_px / 2, sy - food_px / 2);
  lv_anim_t* ax = anim(f, a_x, sx - food_px / 2, mx - food_px / 2, 560, lv_anim_path_ease_in_out); lv_anim_start(ax);
  lv_anim_t* ay = anim(f, a_y, sy - food_px / 2, my - food_px / 2, 560, lv_anim_path_ease_in);
  lv_anim_set_completed_cb(ay, delete_var_cb);
  lv_anim_start(ay);
  lv_anim_t* as = anim(f, a_sc, 256, 20, 200, lv_anim_path_ease_in);
  lv_anim_set_delay(as, 420); lv_anim_start(as);
  // mouth opens wide as the treat arrives, then chews
  lv_anim_t* mo = anim(a->mouth, a_mouth_open, 65, 120, 260, lv_anim_path_ease_out);
  lv_anim_set_delay(mo, 250); lv_anim_start(mo);
  lv_anim_t* ch = anim(a->mouth, a_mouth_open, 120, 70, 150, lv_anim_path_ease_in_out);
  lv_anim_set_reverse_duration(ch, 150);
  lv_anim_set_delay(ch, 700);
  lv_anim_set_repeat_count(ch, 4);
  lv_anim_set_completed_cb(ch, [](lv_anim_t* x) { lv_arc_set_bg_angles((lv_obj_t*)x->var, 15, 165); });
  lv_anim_start(ch);
}

// ------------------------------------------------------------ dance and tricks
void art_reset(PetArt* a) {
  lv_anim_delete(a->mouth, NULL);
  reset_root(a->root);
}

uint32_t art_dance(PetArt* a) {
  art_reset(a);
  g_s = a->scale;
  lv_obj_t* r = a->root;
  lv_anim_t* s = anim(r, a_rot, -80, 80, 300);
  lv_anim_set_reverse_duration(s, 300); lv_anim_set_repeat_count(s, 4); lv_anim_start(s);
  lv_anim_t* b = anim(r, a_ty, 0, -S(14), 150, lv_anim_path_ease_out);
  lv_anim_set_reverse_duration(b, 150); lv_anim_set_repeat_count(b, 8); lv_anim_start(b);
  return 2400;
}

static void trick_done(lv_anim_t* x) { reset_root((lv_obj_t*)x->var); }

uint32_t art_trick(PetArt* a, Trick t, bool fumble) {
  art_reset(a);
  g_s = a->scale;
  lv_obj_t* r = a->root;
  uint32_t total = 0;
  auto centre = [&]() { lv_obj_set_style_transform_pivot_y(r, S(110), 0); };
  if (fumble) {                                       // a clumsy attempt: tips over, bounces back
    lv_anim_t* x = anim(r, a_rot, 0, 450, 230, lv_anim_path_ease_out);
    lv_anim_set_reverse_duration(x, 420); lv_anim_start(x);
    lv_anim_t* h = anim(r, a_ty, 0, -S(14), 230, lv_anim_path_ease_out);
    lv_anim_set_reverse_duration(h, 420); lv_anim_start(h);
    total = 700;
  } else switch (t) {
    case TRICK_SPIN: {
      lv_anim_t* x = anim(r, a_sx, 256, 24, 250); lv_anim_set_reverse_duration(x, 250);
      lv_anim_set_repeat_count(x, 2); lv_anim_start(x);
      lv_anim_t* h = anim(r, a_ty, 0, -S(26), 250, lv_anim_path_ease_out);
      lv_anim_set_reverse_duration(h, 250); lv_anim_set_repeat_count(h, 2); lv_anim_start(h);
      total = 1000; break; }
    case TRICK_BOW: {
      lv_anim_t* x = anim(r, a_rot, 0, 320, 450); lv_anim_set_reverse_duration(x, 450);
      lv_anim_set_reverse_delay(x, 500); lv_anim_start(x);
      total = 1400; break; }
    case TRICK_ROLL: {
      centre();
      lv_anim_t* x = anim(r, a_tx, 0, S(100), 650); lv_anim_set_reverse_duration(x, 650); lv_anim_start(x);
      lv_anim_t* y = anim(r, a_rot, 0, 3600, 650); lv_anim_set_reverse_duration(y, 650); lv_anim_start(y);
      total = 1300; break; }
    case TRICK_FLIP: {
      centre();
      lv_anim_t* h = anim(r, a_ty, 0, -S(80), 330, lv_anim_path_ease_out);
      lv_anim_set_reverse_duration(h, 330); lv_anim_start(h);
      lv_anim_t* y = anim(r, a_rot, 0, -3600, 660); lv_anim_start(y);
      total = 700; break; }
    case TRICK_MOONWALK: {
      lv_anim_t* x = anim(r, a_tx, 0, -S(80), 1000, lv_anim_path_linear);
      lv_anim_set_reverse_duration(x, 1000); lv_anim_start(x);
      lv_anim_t* h = anim(r, a_ty, 0, -S(5), 125, lv_anim_path_ease_out);
      lv_anim_set_reverse_duration(h, 125); lv_anim_set_repeat_count(h, 8); lv_anim_start(h);
      lv_anim_t* l = anim(r, a_rot, 0, -60, 200); lv_anim_set_reverse_delay(l, 1600);
      lv_anim_set_reverse_duration(l, 200); lv_anim_start(l);
      total = 2000; break; }
    case TRICK_HANDSTAND: {
      centre();
      lv_anim_t* y = anim(r, a_rot, 0, 1800, 400, lv_anim_path_ease_out);
      lv_anim_set_reverse_duration(y, 400); lv_anim_set_reverse_delay(y, 800); lv_anim_start(y);
      total = 1600; break; }
    case TRICK_JUMP: {
      lv_anim_t* h = anim(r, a_ty, 0, -S(70), 220, lv_anim_path_ease_out);
      lv_anim_set_reverse_duration(h, 220); lv_anim_set_repeat_count(h, 3); lv_anim_start(h);
      total = 1320; break; }
    case TRICK_CARTWHEEL: {
      centre();
      lv_anim_t* x = anim(r, a_tx, 0, S(90), 800); lv_anim_set_reverse_duration(x, 800); lv_anim_start(x);
      lv_anim_t* y = anim(r, a_rot, 0, 3600, 800); lv_anim_set_reverse_duration(y, 800); lv_anim_start(y);
      lv_anim_t* h = anim(r, a_ty, 0, -S(30), 400, lv_anim_path_ease_out);
      lv_anim_set_reverse_duration(h, 400); lv_anim_set_repeat_count(h, 2); lv_anim_start(h);
      total = 1600; break; }
    default: break;
  }
  lv_anim_t* e = anim(r, a_noop, 0, 1, total);          // tidy up when the trick is over
  lv_anim_set_completed_cb(e, trick_done);
  lv_anim_start(e);
  return total;
}

void art_grow(PetArt* a) {
  lv_anim_t* x = anim(a->root, a_sx, 256, 318, 800, lv_anim_path_overshoot); lv_anim_start(x);
  lv_anim_t* y = anim(a->root, a_sy, 256, 318, 800, lv_anim_path_overshoot); lv_anim_start(y);
}

static void hide_cb(lv_anim_t* x) { lv_obj_add_flag((lv_obj_t*)x->var, LV_OBJ_FLAG_HIDDEN); }

void art_flee(lv_obj_t* o, int dx, uint32_t ms) {
  lv_anim_t* x = anim(o, a_tx, 0, dx, ms, lv_anim_path_ease_in);
  lv_anim_set_completed_cb(x, hide_cb); lv_anim_start(x);
  lv_anim_t* h = anim(o, a_ty, 0, -26, 150, lv_anim_path_ease_out);
  lv_anim_set_reverse_duration(h, 150);
  lv_anim_set_repeat_count(h, ms / 300 + 1); lv_anim_start(h);
}

void art_notes(lv_obj_t* parent, int cx, int cy, int count) {
  static const uint32_t cols[] = {0xFF6B8B, 0xFFD43B, 0x4CC9F0, 0xB388FF};
  for (int i = 0; i < count; i++) {
    lv_obj_t* n = lv_label_create(parent);
    lv_label_set_text(n, LV_SYMBOL_AUDIO);
    lv_obj_set_style_text_font(n, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(n, lv_color_hex(cols[rand() % 4]), 0);
    lv_obj_set_pos(n, cx - 80 + rand() % 160, cy - 20 + rand() % 40);
    art_float_up(n, 70 + rand() % 50, 900 + i * 250);
  }
}

void art_zzz(lv_obj_t* parent, int cx, int cy) {
  lv_obj_t* z = lv_label_create(parent);
  lv_label_set_text(z, (rand() & 1) ? "Z" : "z");
  lv_obj_set_style_text_font(z, (rand() & 1) ? &lv_font_montserrat_36 : &lv_font_montserrat_28, 0);
  lv_obj_set_style_text_color(z, lv_color_hex(0x9EC5FF), 0);
  lv_obj_set_pos(z, cx - 10 + rand() % 40, cy);
  art_float_up(z, 90, 2000);
}

static void a_noop2(void*, int32_t) {}
void art_sparkle(lv_obj_t* parent, int cx, int cy, int size) {
  lv_obj_t* s = container(parent, size, size);
  g_s = size / 100.0f;
  box(s, 50, 50, 12, 100, 0xFFF2A8, 6);
  box(s, 50, 50, 100, 12, 0xFFF2A8, 6);
  box(s, 50, 50, 8, 60, 0xFFFFFF, 4, 45);
  box(s, 50, 50, 60, 8, 0xFFFFFF, 4, 45);
  lv_obj_set_pos(s, cx - size / 2, cy - size / 2);
  lv_obj_set_style_transform_pivot_x(s, size / 2, 0);
  lv_obj_set_style_transform_pivot_y(s, size / 2, 0);
  lv_obj_set_style_transform_scale(s, 0, 0);
  lv_anim_t* g = anim(s, a_sc, 0, 256, 260, lv_anim_path_overshoot);
  lv_anim_set_reverse_duration(g, 380);
  lv_anim_set_completed_cb(g, delete_var_cb);
  lv_anim_start(g);
  lv_anim_t* r = anim(s, a_rot, 0, 450, 640, lv_anim_path_linear); lv_anim_start(r);
  (void)a_noop2;
}
