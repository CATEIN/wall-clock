// Wall Clock: a simple metal wall clock hanging on a wall, drawn as a small 3D model and seen
// from an angle that the settings choose.
//
// The model (units: the clock's outer radius is 1; +x right, +y up, +z out of the wall):
//   wall          the plane z = 0
//   rim           a cylinder of radius R_OUT from the wall (z = 0) out to Z_FRONT
//   front ring    the rim's front edge, between R_IN and R_OUT at Z_FRONT
//   face          a disc of radius R_IN set back from the front, at Z_FACE
//   hands         flat shapes just above the face, each a little higher than the one below
// The camera orbits the clock's centre: yaw turns it left/right, pitch up/down, at distance D.
// Everything is painted back to front, and faces turned away from the camera are skipped.
//
// settings/page.html draws the same model for its preview; keep the two in step.

#include <pebble.h>

#define N_SEG 60              // segments per circle (one per minute, so the ticks line up)

#define R_OUT 1.0f
#define R_IN 0.92f
#define Z_FRONT 0.14f
#define Z_FACE 0.07f

// Light comes from the upper left, in front of the wall. LX, LY: its direction (for shading the
// rim); SH_X, SH_Y: how far a shadow moves per unit of height above the surface it falls on.
#define LX -0.5f
#define LY 0.6f
#define SH_X 0.81f
#define SH_Y -0.97f

#define SETTINGS_KEY 1
#define SETTINGS_VERSION 2

typedef struct {
  uint8_t version;
  uint8_t wall, rim, face, marks, hands, second;  // GColor argb bytes
  int8_t yaw, pitch;                              // degrees, -70..70
  uint8_t zoom;                                   // percent, 50..150
  int8_t pan_x, pan_y;                            // percent of the screen, -40..40
  uint8_t persp;                                  // perspective strength, 1..10
  uint8_t numerals;                               // 0 none, 1 12/3/6/9, 2 all
  uint8_t ticks, seconds, shadow;                 // 0/1
  // Shuffle: every so many minutes, pick new values for the chosen parts of the look.
  uint8_t shuffle_every;                          // minutes: 0 off, 1, 5, 30, 60
  uint8_t shuffle_what;                           // SHUFFLE_* bits
  int8_t yaw_min, yaw_max, pitch_min, pitch_max;  // ranges to pick from
  uint8_t zoom_min, zoom_max;
  int8_t pan_x_min, pan_x_max, pan_y_min, pan_y_max;
  uint8_t persp_min, persp_max;
  uint8_t presets;                                // bit i: colour preset i can be picked
} Settings;

#define SHUFFLE_ANGLE 1
#define SHUFFLE_SIZE 2
#define SHUFFLE_POSITION 4
#define SHUFFLE_PERSPECTIVE 8
#define SHUFFLE_COLORS 16

// Colour presets for the shuffle (the settings page has the same list):
// wall, rim, face, marks, hands, second.
#ifdef PBL_COLOR
static const uint8_t PRESETS[][6] = {
  { 0xEF, 0xC0, 0xFF, 0xC0, 0xC0, 0xF0 },  // Classic
  { 0xEB, 0xEA, 0xFF, 0xD5, 0xD5, 0xF4 },  // Silver
  { 0xC1, 0xD5, 0xC0, 0xFF, 0xFF, 0xF8 },  // Night
  { 0xFE, 0xC0, 0xFF, 0xC0, 0xC0, 0xF0 },  // School
  { 0xD6, 0xE4, 0xFE, 0xC0, 0xC0, 0xE0 },  // Brass
  { 0xEE, 0xFF, 0xFF, 0xC6, 0xC6, 0xF4 },  // Mint
};
#else
static const uint8_t PRESETS[][6] = {
  { 0xFF, 0xC0, 0xFF, 0xC0, 0xC0, 0xC0 },  // Light
  { 0xC0, 0xFF, 0xC0, 0xFF, 0xFF, 0xFF },  // Dark
};
#endif
#define N_PRESETS ((int)ARRAY_LENGTH(PRESETS))

static Settings s_cfg;  // as chosen in the settings
static Settings s_cur;  // what is drawn: s_cfg with the shuffled parts replaced
static Window *s_window;
static Layer *s_layer;
static float s_sin[N_SEG], s_cos[N_SEG];

typedef struct { float x, y, z; } V3;

static struct {
  float cyw, syw, cpt, spt;  // cos/sin of yaw and pitch
  float d, f, cx, cy;        // camera distance, focal length (px), screen centre
  float k0;                  // pixels per unit at the clock's centre
} s_cam;

#define MAX_PTS (2 * N_SEG + 2)
static GPoint s_pts[MAX_PTS];

// ---------------------------------------------------------------------------------------------
// Settings

static void default_settings(void) {
  s_cfg = (Settings){
    .version = SETTINGS_VERSION,
    .wall = PBL_IF_COLOR_ELSE(0xEF, 0xFF),  // celeste / white
    .rim = 0xC0,                            // black
    .face = 0xFF,                           // white
    .marks = 0xC0,
    .hands = 0xC0,
    .second = PBL_IF_COLOR_ELSE(0xF0, 0xC0),  // red / black
    .yaw = 30, .pitch = 12,
    .zoom = 100,
    .pan_x = 0, .pan_y = 0,
    .persp = 5,
    .numerals = 2,
    .ticks = 1, .seconds = 0, .shadow = 1,
    .shuffle_every = 5,
    .shuffle_what = SHUFFLE_ANGLE | SHUFFLE_SIZE | SHUFFLE_POSITION | SHUFFLE_PERSPECTIVE |
                    SHUFFLE_COLORS,
    .yaw_min = -50, .yaw_max = 50, .pitch_min = -30, .pitch_max = 30,
    .zoom_min = 70, .zoom_max = 110,
    .pan_x_min = -15, .pan_x_max = 15, .pan_y_min = -15, .pan_y_max = 15,
    .persp_min = 3, .persp_max = 8,
    .presets = (1 << N_PRESETS) - 1,
  };
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void sanitize(void) {
  s_cfg.yaw = clampi(s_cfg.yaw, -70, 70);
  s_cfg.pitch = clampi(s_cfg.pitch, -70, 70);
  s_cfg.zoom = clampi(s_cfg.zoom, 50, 150);
  s_cfg.pan_x = clampi(s_cfg.pan_x, -40, 40);
  s_cfg.pan_y = clampi(s_cfg.pan_y, -40, 40);
  s_cfg.persp = clampi(s_cfg.persp, 1, 10);
  s_cfg.numerals = clampi(s_cfg.numerals, 0, 2);
  uint8_t e = s_cfg.shuffle_every;
  s_cfg.shuffle_every = (e == 1 || e == 5 || e == 30 || e == 60) ? e : 0;
  s_cfg.shuffle_what &= 31;
  s_cfg.presets &= (1 << N_PRESETS) - 1;
  if (!s_cfg.presets) s_cfg.presets = (1 << N_PRESETS) - 1;
#define RANGE(lo, hi, a, b) do {     int x_ = clampi(lo, a, b), y_ = clampi(hi, a, b);     lo = x_ < y_ ? x_ : y_; hi = x_ < y_ ? y_ : x_; } while (0)
  RANGE(s_cfg.yaw_min, s_cfg.yaw_max, -70, 70);
  RANGE(s_cfg.pitch_min, s_cfg.pitch_max, -70, 70);
  RANGE(s_cfg.zoom_min, s_cfg.zoom_max, 50, 150);
  RANGE(s_cfg.pan_x_min, s_cfg.pan_x_max, -40, 40);
  RANGE(s_cfg.pan_y_min, s_cfg.pan_y_max, -40, 40);
  RANGE(s_cfg.persp_min, s_cfg.persp_max, 1, 10);
#undef RANGE
}

static int pick(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

// A new look: the settings, with each part chosen for the shuffle picked at random from its range.
static void shuffle(void) {
  s_cur = s_cfg;
  if (!s_cfg.shuffle_every) return;
  uint8_t what = s_cfg.shuffle_what;
  if (what & SHUFFLE_ANGLE) {
    s_cur.yaw = pick(s_cfg.yaw_min, s_cfg.yaw_max);
    s_cur.pitch = pick(s_cfg.pitch_min, s_cfg.pitch_max);
  }
  if (what & SHUFFLE_SIZE) s_cur.zoom = pick(s_cfg.zoom_min, s_cfg.zoom_max);
  if (what & SHUFFLE_POSITION) {
    s_cur.pan_x = pick(s_cfg.pan_x_min, s_cfg.pan_x_max);
    s_cur.pan_y = pick(s_cfg.pan_y_min, s_cfg.pan_y_max);
  }
  if (what & SHUFFLE_PERSPECTIVE) s_cur.persp = pick(s_cfg.persp_min, s_cfg.persp_max);
  if (what & SHUFFLE_COLORS) {
    int allowed[N_PRESETS], n = 0;
    for (int i = 0; i < N_PRESETS; i++) {
      if (s_cfg.presets & (1 << i)) allowed[n++] = i;
    }
    const uint8_t *c = PRESETS[allowed[rand() % n]];
    s_cur.wall = c[0]; s_cur.rim = c[1]; s_cur.face = c[2];
    s_cur.marks = c[3]; s_cur.hands = c[4]; s_cur.second = c[5];
  }
}

static void load_settings(void) {
  default_settings();
  Settings saved;
  if (persist_exists(SETTINGS_KEY) &&
      persist_read_data(SETTINGS_KEY, &saved, sizeof(saved)) == (int)sizeof(saved) &&
      saved.version == SETTINGS_VERSION) {
    s_cfg = saved;
  }
  sanitize();
}

// ---------------------------------------------------------------------------------------------
// Colours

static GColor color(uint8_t argb) {
#ifdef PBL_COLOR
  return (GColor){ .argb = argb | 0xC0 };
#else
  GColor c = { .argb = argb };
  return (c.r * 3 + c.g * 6 + c.b) >= 15 ? GColorWhite : GColorBlack;
#endif
}

// Each channel moved by d steps (of the four Pebble levels). Black and white watches can't shade.
static GColor shade(GColor c, int d) {
#ifdef PBL_COLOR
  int r = clampi(c.r + d, 0, 3), g = clampi(c.g + d, 0, 3), b = clampi(c.b + d, 0, 3);
  return (GColor){ .argb = 0xC0 | r << 4 | g << 2 | b };
#else
  (void)d;
  return c;
#endif
}

static int lum(GColor c) { return c.r + c.g + c.b; }

// ---------------------------------------------------------------------------------------------
// Camera

static float trig_f(int32_t v) { return v / (float)TRIG_MAX_RATIO; }

static int32_t deg_angle(int deg) {
  int32_t a = DEG_TO_TRIGANGLE(deg);
  return a < 0 ? a + TRIG_MAX_ANGLE : a;
}

static void setup_camera(GRect b) {
  int32_t ya = deg_angle(s_cur.yaw), pa = deg_angle(s_cur.pitch);
  s_cam.cyw = trig_f(cos_lookup(ya));
  s_cam.syw = trig_f(sin_lookup(ya));
  s_cam.cpt = trig_f(cos_lookup(pa));
  s_cam.spt = trig_f(sin_lookup(pa));
  s_cam.d = 10.8f - 0.8f * s_cur.persp;
  int w = b.size.w, h = b.size.h, m = w < h ? w : h;
  s_cam.k0 = PBL_IF_ROUND_ELSE(0.40f, 0.44f) * m * s_cur.zoom / 100.0f;
  s_cam.f = s_cam.k0 * s_cam.d;
  s_cam.cx = w / 2.0f + s_cur.pan_x * w / 100.0f;
  s_cam.cy = h / 2.0f - s_cur.pan_y * h / 100.0f;
}

// World to camera space. Positive yaw looks from the right, positive pitch from above.
static V3 rot(V3 p) {
  float x1 = p.x * s_cam.cyw - p.z * s_cam.syw;
  float z1 = p.x * s_cam.syw + p.z * s_cam.cyw;
  float y2 = p.y * s_cam.cpt - z1 * s_cam.spt;
  float z2 = p.y * s_cam.spt + z1 * s_cam.cpt;
  return (V3){ x1, y2, z2 };
}

static int16_t rnd(float v) { return (int16_t)(v < 0 ? v - 0.5f : v + 0.5f); }

static GPoint proj(V3 p) {
  V3 c = rot(p);
  float k = s_cam.f / (s_cam.d - c.z);
  return GPoint(rnd(s_cam.cx + c.x * k), rnd(s_cam.cy - c.y * k));
}

// Whether a surface at p with normal n faces the camera.
static bool facing(V3 p, V3 n) {
  V3 c = rot(p), m = rot(n);
  return -m.x * c.x - m.y * c.y + m.z * (s_cam.d - c.z) > 0;
}

static V3 ring_pt(int i, float r, float z) {
  i %= N_SEG;
  return (V3){ r * s_sin[i], r * s_cos[i], z };
}

// ---------------------------------------------------------------------------------------------
// Drawing helpers

static void fill(GContext *ctx, int n, GColor c, bool smooth) {
  GPath path = { .num_points = n, .points = s_pts, .rotation = 0, .offset = GPointZero };
  graphics_context_set_fill_color(ctx, c);
  gpath_draw_filled(ctx, &path);
#ifdef PBL_COLOR
  if (smooth) {  // an antialiased edge in the same colour
    graphics_context_set_stroke_color(ctx, c);
    graphics_context_set_stroke_width(ctx, 1);
    gpath_draw_outline(ctx, &path);
  }
#else
  (void)smooth;  // (outlines punch holes in 1-bit fills, so black and white watches skip them)
#endif
}

// A flat disc parallel to the wall.
static void disc(GContext *ctx, float x, float y, float z, float r, int step, GColor c) {
  int n = 0;
  for (int i = 0; i < N_SEG; i += step) {
    s_pts[n++] = proj((V3){ x + r * s_sin[i], y + r * s_cos[i], z });
  }
  fill(ctx, n, c, true);
}

static void line3(GContext *ctx, V3 a, V3 b, int width, GColor c) {
  graphics_context_set_stroke_color(ctx, c);
  graphics_context_set_stroke_width(ctx, width);
  graphics_draw_line(ctx, proj(a), proj(b));
}

static int px(float units, int lo) {
  int w = rnd(units * s_cam.k0);
  return w < lo ? lo : w;
}

// A band of the rim's cylinder (radius r, from z0 to z1; normals outward when dir is 1, inward
// when -1). Each run of segments that face the camera with the same shade is filled as one strip,
// so there are no seams between segments.
static void rim_wall(GContext *ctx, float r, float z0, float z1, int dir, GColor lit,
                     GColor dark) {
  uint8_t state[N_SEG];  // 0 hidden, 1 lit, 2 dark
  for (int i = 0; i < N_SEG; i++) {
    int j = (i + 1) % N_SEG;
    V3 n = { dir * (s_sin[i] + s_sin[j]), dir * (s_cos[i] + s_cos[j]), 0 };
    V3 mid = { dir * n.x * 0.5f * r, dir * n.y * 0.5f * r, (z0 + z1) * 0.5f };
    state[i] = !facing(mid, n) ? 0 : (n.x * LX + n.y * LY > 0) ? 1 : 2;
  }
  int start = -1;  // a segment where a run begins
  for (int i = 0; i < N_SEG; i++) {
    if (state[i] != state[(i + N_SEG - 1) % N_SEG]) { start = i; break; }
  }
  for (int k = 0; k < N_SEG;) {
    int a = ((start < 0 ? 0 : start) + k) % N_SEG, len = 1;
    // a ring that is all one state can't be one strip; cut it in half
    int max_len = start < 0 ? N_SEG / 2 : N_SEG - k;
    while (len < max_len && state[(a + len) % N_SEG] == state[a]) len++;
    if (state[a]) {
      int n = 0;
      for (int i = a; i <= a + len; i++) s_pts[n++] = proj(ring_pt(i, r, z1));
      for (int i = a + len; i >= a; i--) s_pts[n++] = proj(ring_pt(i, r, z0));
      fill(ctx, n, state[a] == 1 ? lit : dark, false);
#ifndef PBL_COLOR
      // 1-bit fills leave specks in thin strips: line the strip across its width too
      for (int i = a; i <= a + len; i++) {
        line3(ctx, ring_pt(i, r, z1), ring_pt(i, r, z0), 2, state[a] == 1 ? lit : dark);
      }
#endif
    }
    k += len;
  }
}

// ---------------------------------------------------------------------------------------------
// Numerals: a small stroke font, so the numbers lie flat on the face and turn with it.
// Points are in tenths on a 20 x 40 box (y up); PEN_UP breaks a stroke, END ends the digit.

#define PEN_UP 99
#define END 127

static const int8_t DIGIT_0[] = { 6,0, 14,0, 20,8, 20,32, 14,40, 6,40, 0,32, 0,8, 6,0, END };
static const int8_t DIGIT_1[] = { 4,32, 10,40, 10,0, END };
static const int8_t DIGIT_2[] = { 0,32, 6,40, 14,40, 20,32, 20,26, 0,0, 20,0, END };
static const int8_t DIGIT_3[] = { 0,34, 6,40, 14,40, 20,34, 20,27, 14,21, 7,21, PEN_UP,
                                  14,21, 20,15, 20,6, 14,0, 6,0, 0,6, END };
static const int8_t DIGIT_4[] = { 15,0, 15,40, 0,12, 20,12, END };
static const int8_t DIGIT_5[] = { 19,40, 2,40, 0,21, 8,25, 14,25, 20,19, 20,6, 14,0, 6,0, 0,6,
                                  END };
static const int8_t DIGIT_6[] = { 18,36, 12,40, 7,40, 0,30, 0,8, 6,0, 14,0, 20,7, 20,16, 14,23,
                                  6,23, 0,16, END };
static const int8_t DIGIT_7[] = { 0,40, 20,40, 8,0, END };
static const int8_t DIGIT_8[] = { 10,22, 3,26, 3,35, 8,40, 12,40, 17,35, 17,26, 10,22, 1,16, 1,6,
                                  7,0, 13,0, 19,6, 19,16, 10,22, END };
static const int8_t DIGIT_9[] = { 2,4, 8,0, 13,0, 20,10, 20,32, 14,40, 6,40, 0,33, 0,24, 6,17,
                                  14,17, 20,24, END };
static const int8_t *const DIGITS[] = { DIGIT_0, DIGIT_1, DIGIT_2, DIGIT_3, DIGIT_4,
                                        DIGIT_5, DIGIT_6, DIGIT_7, DIGIT_8, DIGIT_9 };

#define NUM_R 0.62f   // numeral centres
#define NUM_H 0.20f   // numeral height
#define DIGIT_GAP 8   // tenths between the two digits of 10, 11, 12

static void draw_numeral(GContext *ctx, int n, int width, GColor c) {
  int digits[2], nd = 0;
  if (n >= 10) digits[nd++] = n / 10;
  digits[nd++] = n % 10;
  float sc = NUM_H / 40.0f;
  float cx = NUM_R * s_sin[(n * 5) % N_SEG], cy = NUM_R * s_cos[(n * 5) % N_SEG];
  int x0 = -(nd * 20 + (nd - 1) * DIGIT_GAP) / 2;
  graphics_context_set_stroke_color(ctx, c);
  graphics_context_set_stroke_width(ctx, width);
  for (int d = 0; d < nd; d++) {
    const int8_t *g = DIGITS[digits[d]];
    bool have = false;
    GPoint prev = GPointZero;
    for (int i = 0; g[i] != END;) {
      if (g[i] == PEN_UP) { have = false; i++; continue; }
      GPoint p = proj((V3){ cx + (x0 + g[i]) * sc, cy + (g[i + 1] - 20) * sc, Z_FACE });
      if (have) graphics_draw_line(ctx, prev, p);
      prev = p;
      have = true;
      i += 2;
    }
    x0 += 20 + DIGIT_GAP;
  }
}

// ---------------------------------------------------------------------------------------------
// Hands: outlines in the hand's own frame (u along the hand, v across it).

typedef struct { float u, v; } Pt2;

static const Pt2 HOUR_HAND[] = { { -0.12f, -0.042f }, { 0.50f, -0.030f },
                                 { 0.50f, 0.030f }, { -0.12f, 0.042f } };
static const Pt2 MINUTE_HAND[] = { { -0.14f, -0.034f }, { 0.80f, -0.018f },
                                   { 0.80f, 0.018f }, { -0.14f, 0.034f } };

static void hand_shape(const Pt2 *shape, int n, int32_t angle, float dx, float dy, float z) {
  float sa = trig_f(sin_lookup(angle)), ca = trig_f(cos_lookup(angle));
  for (int i = 0; i < n; i++) {
    float u = shape[i].u, v = shape[i].v;
    s_pts[i] = proj((V3){ u * sa + v * ca + dx, u * ca - v * sa + dy, z });
  }
}

static void draw_hand(GContext *ctx, const Pt2 *shape, int n, int32_t angle, float z,
                      GColor c, bool shadow, GColor shadow_c) {
  if (shadow) {
    float h = z - Z_FACE;
    hand_shape(shape, n, angle, SH_X * h, SH_Y * h, Z_FACE);
    fill(ctx, n, shadow_c, false);
  }
#ifdef PBL_COLOR
  hand_shape(shape, n, angle, 0, 0, z);
  fill(ctx, n, c, true);
#else
  // 1-bit fills drop thin slanted shapes, so here a hand is a thick line down its middle.
  float sa = trig_f(sin_lookup(angle)), ca = trig_f(cos_lookup(angle));
  float u0 = shape[0].u, u1 = shape[1].u;
  float w = shape[n - 1].v - shape[0].v;  // width at the tail
  line3(ctx, (V3){ u0 * sa, u0 * ca, z }, (V3){ u1 * sa, u1 * ca, z }, px(w * 0.8f, 2), c);
#endif
}

static void second_line(GContext *ctx, int32_t angle, float dx, float dy, float z, int w,
                        GColor c) {
  float sa = trig_f(sin_lookup(angle)), ca = trig_f(cos_lookup(angle));
  line3(ctx, (V3){ -0.20f * sa + dx, -0.20f * ca + dy, z },
        (V3){ 0.84f * sa + dx, 0.84f * ca + dy, z }, w, c);
}

// ---------------------------------------------------------------------------------------------
// The scene

static void update_proc(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  setup_camera(b);
  graphics_context_set_antialiased(ctx, true);

  GColor wall = color(s_cur.wall), rim = color(s_cur.rim), face = color(s_cur.face);
  GColor marks = color(s_cur.marks), hands = color(s_cur.hands), second = color(s_cur.second);
  bool can_shade = PBL_IF_COLOR_ELSE(true, false);
  bool shadows = can_shade && s_cur.shadow;

  // Rim shades: a dark rim catches the light by getting lighter, a light one shades darker.
  bool dark_rim = lum(rim) <= 4;
  GColor side_lit = shade(rim, dark_rim ? 1 : -1);
  GColor side_dark = shade(rim, dark_rim ? 0 : -2);
  GColor highlight = shade(rim, dark_rim ? 2 : 1);

  // Wall and the clock's shadow on it: the hull of the rim's back edge and its front edge
  // moved along the light.
  graphics_context_set_fill_color(ctx, wall);
  graphics_fill_rect(ctx, b, 0, GCornerNone);
  if (shadows) {
    float ox = SH_X * Z_FRONT, oy = SH_Y * Z_FRONT;
    for (int i = 0; i < N_SEG; i++) {
      bool moved = ox * s_sin[i] + oy * s_cos[i] > 0;
      V3 p = ring_pt(i, R_OUT, 0);
      if (moved) { p.x += ox; p.y += oy; }
      s_pts[i] = proj(p);
    }
    fill(ctx, N_SEG, shade(wall, -1), true);
  }

  // Outside of the rim.
  rim_wall(ctx, R_OUT, 0, Z_FRONT, 1, side_lit, side_dark);

  // Face, then the inside of the rim that shows above it.
  disc(ctx, 0, 0, Z_FACE, R_IN, 1, face);
  rim_wall(ctx, R_IN, Z_FACE, Z_FRONT, -1, side_lit, side_dark);

  // Ticks and numerals.
  if (s_cur.ticks) {
    int minor = px(0.012f, 1), major = px(0.032f, 1);
    for (int i = 0; i < N_SEG; i++) {
      bool hour = i % 5 == 0;
      line3(ctx, ring_pt(i, hour ? 0.77f : 0.83f, Z_FACE), ring_pt(i, 0.87f, Z_FACE),
            hour ? major : minor, marks);
    }
  }
  if (s_cur.numerals) {
    int w = px(PBL_IF_COLOR_ELSE(0.026f, 0.018f), 1);
    for (int n = 1; n <= 12; n++) {
      if (s_cur.numerals == 2 || n % 3 == 0) draw_numeral(ctx, n, w, marks);
    }
  }

  // Hands.
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  int sec = s_cur.seconds ? t->tm_sec : 0;
  int32_t a_hour = ((t->tm_hour % 12) * 60 + t->tm_min) * TRIG_MAX_ANGLE / 720;
  int32_t a_min = (t->tm_min * 60 + sec) * TRIG_MAX_ANGLE / 3600;
  GColor face_shadow = shade(face, -1);
  float z_hour = Z_FACE + 0.012f, z_min = Z_FACE + 0.022f, z_sec = Z_FACE + 0.032f;
  draw_hand(ctx, HOUR_HAND, 4, a_hour, z_hour, hands, shadows, face_shadow);
  draw_hand(ctx, MINUTE_HAND, 4, a_min, z_min, hands, shadows, face_shadow);
  disc(ctx, 0, 0, z_min, 0.045f, 5, hands);
  if (s_cur.seconds) {
    int32_t a_sec = t->tm_sec * TRIG_MAX_ANGLE / 60;
    int w = px(0.012f, 1);
    if (shadows) {
      float h = z_sec - Z_FACE;
      second_line(ctx, a_sec, SH_X * h, SH_Y * h, Z_FACE, w, face_shadow);
    }
    second_line(ctx, a_sec, 0, 0, z_sec, w, second);
    disc(ctx, 0, 0, z_sec, 0.028f, 5, second);
  }

  // Front of the rim, in four quarter bands (overlapping by a segment, so no seam shows), over
  // anything it hides.
  for (int q = 0; q < 4; q++) {
    int n = 0, i0 = q * (N_SEG / 4);
    for (int i = i0; i <= i0 + N_SEG / 4 + 1; i++) s_pts[n++] = proj(ring_pt(i, R_OUT, Z_FRONT));
    for (int i = i0 + N_SEG / 4 + 1; i >= i0; i--) s_pts[n++] = proj(ring_pt(i, R_IN, Z_FRONT));
    fill(ctx, n, rim, true);
  }
  if (!can_shade) {  // 1-bit fills leave gaps along shared edges: trace the rim's edges
    int w = px(0.02f, 1);
    for (int i = 0; i < N_SEG; i++) {
      line3(ctx, ring_pt(i, R_OUT, Z_FRONT), ring_pt(i + 1, R_OUT, Z_FRONT), w, rim);
      line3(ctx, ring_pt(i, R_IN, Z_FRONT), ring_pt(i + 1, R_IN, Z_FRONT), 1, rim);
    }
  }
  if (can_shade) {  // a glint along the lit outer edge
    for (int i = 0; i < N_SEG; i++) {
      int j = i + 1;
      float lit = (s_sin[i] + s_sin[j % N_SEG]) * LX + (s_cos[i] + s_cos[j % N_SEG]) * LY;
      if (lit > 0.9f) {
        line3(ctx, ring_pt(i, R_OUT - 0.012f, Z_FRONT), ring_pt(j, R_OUT - 0.012f, Z_FRONT), 1,
              highlight);
      }
    }
  }
}

// ---------------------------------------------------------------------------------------------
// Time and settings messages

static void tick_handler(struct tm *t, TimeUnits changed) {
  int every = s_cfg.shuffle_every;
  if (every && (changed & MINUTE_UNIT) && (t->tm_hour * 60 + t->tm_min) % every == 0) shuffle();
  layer_mark_dirty(s_layer);
}

static void subscribe_ticks(void) {
  tick_timer_service_unsubscribe();
  tick_timer_service_subscribe(s_cfg.seconds ? SECOND_UNIT : MINUTE_UNIT, tick_handler);
}

static void read_u8(DictionaryIterator *it, uint32_t key, uint8_t *dst) {
  Tuple *tp = dict_find(it, key);
  if (tp) *dst = (uint8_t)tp->value->int32;
}

static void read_i8(DictionaryIterator *it, uint32_t key, int8_t *dst) {
  Tuple *tp = dict_find(it, key);
  if (tp) *dst = (int8_t)tp->value->int32;
}

static void inbox_received(DictionaryIterator *it, void *context) {
  (void)context;
  read_u8(it, MESSAGE_KEY_WALL, &s_cfg.wall);
  read_u8(it, MESSAGE_KEY_RIM, &s_cfg.rim);
  read_u8(it, MESSAGE_KEY_FACE, &s_cfg.face);
  read_u8(it, MESSAGE_KEY_MARKS, &s_cfg.marks);
  read_u8(it, MESSAGE_KEY_HANDS, &s_cfg.hands);
  read_u8(it, MESSAGE_KEY_SECOND, &s_cfg.second);
  read_i8(it, MESSAGE_KEY_YAW, &s_cfg.yaw);
  read_i8(it, MESSAGE_KEY_PITCH, &s_cfg.pitch);
  read_u8(it, MESSAGE_KEY_ZOOM, &s_cfg.zoom);
  read_i8(it, MESSAGE_KEY_PAN_X, &s_cfg.pan_x);
  read_i8(it, MESSAGE_KEY_PAN_Y, &s_cfg.pan_y);
  read_u8(it, MESSAGE_KEY_PERSPECTIVE, &s_cfg.persp);
  read_u8(it, MESSAGE_KEY_NUMERALS, &s_cfg.numerals);
  read_u8(it, MESSAGE_KEY_TICKS, &s_cfg.ticks);
  read_u8(it, MESSAGE_KEY_SECONDS, &s_cfg.seconds);
  read_u8(it, MESSAGE_KEY_SHADOW, &s_cfg.shadow);
  read_u8(it, MESSAGE_KEY_SHUFFLE_EVERY, &s_cfg.shuffle_every);
  read_u8(it, MESSAGE_KEY_SHUFFLE_WHAT, &s_cfg.shuffle_what);
  read_i8(it, MESSAGE_KEY_YAW_MIN, &s_cfg.yaw_min);
  read_i8(it, MESSAGE_KEY_YAW_MAX, &s_cfg.yaw_max);
  read_i8(it, MESSAGE_KEY_PITCH_MIN, &s_cfg.pitch_min);
  read_i8(it, MESSAGE_KEY_PITCH_MAX, &s_cfg.pitch_max);
  read_u8(it, MESSAGE_KEY_ZOOM_MIN, &s_cfg.zoom_min);
  read_u8(it, MESSAGE_KEY_ZOOM_MAX, &s_cfg.zoom_max);
  read_i8(it, MESSAGE_KEY_PAN_X_MIN, &s_cfg.pan_x_min);
  read_i8(it, MESSAGE_KEY_PAN_X_MAX, &s_cfg.pan_x_max);
  read_i8(it, MESSAGE_KEY_PAN_Y_MIN, &s_cfg.pan_y_min);
  read_i8(it, MESSAGE_KEY_PAN_Y_MAX, &s_cfg.pan_y_max);
  read_u8(it, MESSAGE_KEY_PERSP_MIN, &s_cfg.persp_min);
  read_u8(it, MESSAGE_KEY_PERSP_MAX, &s_cfg.persp_max);
  read_u8(it, MESSAGE_KEY_PRESETS, &s_cfg.presets);
  sanitize();
  shuffle();
  s_cfg.version = SETTINGS_VERSION;
  persist_write_data(SETTINGS_KEY, &s_cfg, sizeof(s_cfg));
  subscribe_ticks();
  layer_mark_dirty(s_layer);
}

// ---------------------------------------------------------------------------------------------

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, update_proc);
  layer_add_child(root, s_layer);
}

static void window_unload(Window *window) {
  (void)window;
  layer_destroy(s_layer);
}

static void init(void) {
  for (int i = 0; i < N_SEG; i++) {
    int32_t a = i * TRIG_MAX_ANGLE / N_SEG;
    s_sin[i] = trig_f(sin_lookup(a));
    s_cos[i] = trig_f(cos_lookup(a));
  }
  srand(time(NULL));
  load_settings();
  shuffle();

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){ .load = window_load,
                                                         .unload = window_unload });
  window_stack_push(s_window, true);

  app_message_register_inbox_received(inbox_received);
  app_message_open(512, 64);
  subscribe_ticks();
}

static void deinit(void) {
  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
