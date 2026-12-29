#include "pip_ui.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "pip_assets.h"
#include "pip_lemon.h"
#include "pip_set.h"
#define N 480
#define C 240
#define TAU 6.2831853f
#define LEMON 0xFFC400
#define LEMON_IN 0xFFEE8C
#define LIME 0x8BC34A
#define LIME_IN 0xD6F0A0
#define RIND 0xD9A400
#define TEXT 0xF2F5F8
#define SOFT 0xD0D7DE
#define MUTED 0x9DA7B5
#define LOW 0x2E270F
static uint16_t *Lit, *Dim, *Out;  // Out: the rows Top to End - 1
static uint16_t *Dome;
static uint8_t *Map;               // high four bits: piece 0 to 11 or 15, low: distance to its side in half points
static int Top, End, Fruit = -1;

static float lim(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static int most(int a, int b) { return a > b ? a : b; }
static int least(int a, int b) { return a < b ? a : b; }
static uint32_t mixc(uint32_t a, uint32_t b, float k) { int q = lim(k, 0, 1) * 256, r = (a >> 16 & 255) + (((int)(b >> 16 & 255) - (int)(a >> 16 & 255)) * q >> 8), g = (a >> 8 & 255) + (((int)(b >> 8 & 255) - (int)(a >> 8 & 255)) * q >> 8), c = (a & 255) + (((int)(b & 255) - (int)(a & 255)) * q >> 8); return r << 16 | g << 8 | c; }
static uint16_t c565(uint32_t c) { return (c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31); }
static inline uint16_t blend(uint16_t under, uint16_t over, int a) {  // a: 0 to 32
    uint32_t u = (under | (uint32_t)under << 16) & 0x07E0F81F, o = (over | (uint32_t)over << 16) & 0x07E0F81F; u = (u + (((o - u) * a) >> 5)) & 0x07E0F81F; return u | u >> 16;
}
static inline void dot(int x, int y, uint16_t c, float a) { if (x < 0 || x >= N || y < Top || y >= End || a <= 0) return; uint16_t *p = &Out[(y - Top) * N + x]; *p = a >= 1 ? c : blend(*p, c, a * 32); }
static void disc(float cx, float cy, float r, uint32_t col, float a) { uint16_t c = c565(col); for (int y = most(cy - r - 1, Top); y < least(cy + r + 2, End); y++) for (int x = cx - r - 1; x <= cx + r + 1; x++) dot(x, y, c, a * lim(r + .5f - sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy)), 0, 1)); }
static void glow(float cx, float cy, float r, uint32_t col, float a) { uint16_t c = c565(col); for (int y = most(cy - r, Top); y < least(cy + r + 1, End); y++) for (int x = cx - r; x <= cx + r; x++) { float d = (x - cx) * (x - cx) + (y - cy) * (y - cy); if (d < r * r) { float k = 1 - sqrtf(d) / r; dot(x, y, c, a * k * k); } } }

// One piece of the slice: middle angle (0 = top, clockwise), half its width, from r0 to r1. Slow: only for the sunrise.
static void piece(float cx, float cy, float mid, float half, float r0, float r1, uint32_t in, uint32_t out) {
    float sx = cx + sinf(mid) * (r0 + r1) / 2, sy = cy - cosf(mid) * (r0 + r1) / 2, reach = (r1 - r0) / 2 + half * r1 + 4;
    for (int y = most(sy - reach, Top); y < least(sy + reach, End); y++) for (int x = most(sx - reach, 0); x < least(sx + reach, N); x++) {
        float dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy; if (d2 < (r0 - 1) * (r0 - 1) || d2 > (r1 + 1) * (r1 + 1)) continue;
        float r = sqrtf(d2), g = atan2f(dx, -dy) - mid; if (g > TAU / 2) g -= TAU; if (g < -TAU / 2) g += TAU;
        float side = (half - fabsf(g)) * r - 3.2f, ends = fminf(r - r0, r1 - r), d = fminf(side, ends), q = 12; if (side < q && ends < q) d = q - hypotf(q - fmaxf(side, -9), q - ends);
        if (d <= -.5f) continue;
        uint32_t c = mixc(in, out, (r - r0) / (r1 - r0)); c = mixc(c, 0xFFFFFF, .05f + .05f * sinf(g * 61 + sinf(r * .13f) * 1.6f + mid * 7)); if (d < 3) c = mixc(c, 0xFFFFFF, .18f);
        dot(x, y, c565(c), d + .5f);
    }
}
enum { IN = 164 };  // where the slices begin: the time has the room inside
static void slice_picture(bool lime) {  // the timer's slice with its rind, full and empty: a quarter is worked out, the rest is that quarter turned
    memset(Lit, 0, N * N * 2); memset(Dim, 0, N * N * 2); uint32_t in = lime ? LIME_IN : LEMON_IN, out = lime ? LIME : LEMON; uint16_t rind = c565(lime ? 0x5D8A2C : RIND), low = c565(mixc(0, out, .13f));
    for (int dy = -234; dy <= 0; dy++) for (int dx = 0; dx < 235; dx++) {
        int d2 = dx * dx + dy * dy; uint16_t full, empty; if (d2 < (IN - 1) * (IN - 1) || d2 > 233 * 233) continue; float r = sqrtf(d2);
        if (r > 220) { full = empty = blend(0, rind, lim(5 - fabsf(r - 227), 0, 1) * 32); }
        else {
            float g = atan2f(dx, -dy), mid = ((int)(g / (TAU / 12)) + .5f) * TAU / 12; g -= mid; float side = (TAU / 24 - fabsf(g)) * r - 3.2f, ends = fminf(r - IN, 216 - r), d = fminf(side, ends), q = 12; if (side < q && ends < q) { float u = q - fmaxf(side, -9), v = q - ends; d = q - sqrtf(u * u + v * v); }
            if (d <= -.5f) continue;
            uint32_t c = mixc(mixc(in, out, (r - IN) / (216 - IN)), 0xFFFFFF, .05f + .05f * sinf(g * 61 + sinf(r * .13f) * 1.6f + mid * 7)); if (d < 3) c = mixc(c, 0xFFFFFF, .18f);
            int a = lim(d + .5f, 0, 1) * 32; full = blend(0, c565(c), a); empty = blend(0, low, a);
        }
        for (int k = 0, x = dx, y = dy; k < 4; k++) { int at = (C + y) * N + C + x, t = x; Lit[at] = full; Dim[at] = empty; x = -y; y = t; }
    }
}
static void dome(void) {  // the half slice behind the alarm, measured once
    int x, y;
    for (int i = 0; i < 12; i++) if (i < 3 || i > 8) piece(C, 366, (i + .5f) * TAU / 12, TAU / 24, 86, 150, LEMON_IN, LEMON);
    uint16_t rind = c565(RIND); for (y = most(Top, 200); y < least(End, 376); y++) for (x = C - 166; x < C + 167; x++) { float d2 = (x - C) * (x - C) + (y - 366) * (y - 366); if (d2 > 155 * 155 && d2 < 165 * 165) dot(x, y, rind, 4 - fabsf(sqrtf(d2) - 160)); }
}
void pip_ui_start(uint16_t *lit, uint16_t *dim, uint8_t *map, uint16_t *half) {
    Dome = half; for (int y = 200; y < 376; y += 16) { static uint16_t row[N * 16]; Out = row; Top = y; End = y + 16; memset(row, 0, sizeof row); dome(); for (int i = 0; i < 16; i++) memcpy(half + (y - 200 + i) * 336, row + i * N + C - 168, 336 * 2); }
    Lit = lit; Dim = dim; Map = map; Fruit = -1;
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { float dx = x - C, dy = y - C, r = sqrtf(dx * dx + dy * dy); if (r < 120 || r > 236) { map[y * N + x] = 0xF0; continue; } float g = atan2f(dx, -dy); if (g < 0) g += TAU; int i = g / (TAU / 12); if (i > 11) i = 11; float side = (TAU / 24 - fabsf(g - (i + .5f) * TAU / 12)) * r - 3.2f; map[y * N + x] = i << 4 | (int)lim(side * 2 + 1, 0, 15); }
}
static void reach(int y, int r0, int r1, int *in, int *out) { int d = (y - C) * (y - C); *out = d < r1 * r1 ? (int)sqrtf(r1 * r1 - d) + 1 : 0; *in = d < r0 * r0 ? (int)sqrtf(r0 * r0 - d) : 0; }  // in this row the ring lies from in to out, on both sides of the middle
static void ring_pieces(const pip_state_t *s) {  // the slice with as much juice as time is left, by the second, only a short timer runs smoothly; whole pieces are copied, one is measured
    float part = (s->total < 60 ? s->left : floorf(s->left + .999f)) / fmaxf(s->total, 1) * 12; int at = part; float level = IN + (216 - IN) * (part - at), l2 = level * level;
    for (int y = Top; y < End; y++) { uint16_t *o = Out + (y - Top) * N; const uint16_t *lit = Lit + y * N, *dim = Dim + y * N; const uint8_t *m = Map + y * N; int in, far; reach(y, IN - 1, 217, &in, &far); for (int x = C - far; x < C + far; x++) { if (x == C - in) x = C + in; int i = m[x] >> 4; if (i == 15) continue; bool on = i < at || (i == at && (x - C) * (x - C) + (y - C) * (y - C) < l2); o[x] = on ? lit[x] : dim[x]; } }
}
static void ring_bars(float r0, const float *r1, bool juicy, float a) {  // twelve pieces of different length, coloured from the prepared picture
    int longest = 0, l2[16] = {0}; const int z2 = r0 * r0; for (int i = 0; i < 12; i++) { l2[i] = r1[i] * r1[i]; longest = most(longest, r1[i] + 1); }
    for (int y = Top; y < End; y++) { uint16_t *o = Out + (y - Top) * N; const uint16_t *lit = (juicy ? Lit : Dim) + y * N; const uint8_t *m = Map + y * N; const int dy = (y - C) * (y - C); int in, far; reach(y, r0 - 1, longest, &in, &far);
        for (int x = C - far; x < C + far; x++) { if (x == C - in) x = C + in; int i = m[x] >> 4, d2 = dy + (x - C) * (x - C); if (d2 < z2 || d2 > l2[i]) continue; float r = sqrtf(d2), ends = fminf(r - r0, r1[i] - r), side = (m[x] & 15) * .5f; if (side < 7 && ends < 7) { float u = 7 - side, v = 7 - ends; ends = 7 - sqrtf(u * u + v * v); } if (ends > 0) o[x] = blend(o[x], lit[x], 32 * fminf(fminf(ends, side * 2), 1) * a); } }
}
// The lemon: pictures of the 3D figure, drawn ahead (tools/lemon3d). x, y = the middle of its feet.
typedef struct { uint32_t at; int16_t dx, dy, w, h; } pip_frame_t;
static const uint8_t *Lemon;
void pip_ui_lemon(const void *file) { const uint32_t *h = file; Lemon = h && h[0] == 0x314D454C && h[1] == LEM_CLIPS ? file : 0; }
static const pip_frame_t *frame(int pose) { const uint32_t *h = (const uint32_t *)Lemon; return (const pip_frame_t *)(Lemon + 8 + 520 * LEM_CLIPS) + h[2 + 2 * (pose >> 8)] + (pose & 255); }
static void lemon(int pose, int cx, int ground) {
    if (!Lemon || pose < 0) return; const pip_frame_t *f = frame(pose); const uint8_t *p = Lemon + f->at; const uint32_t *row = (const uint32_t *)p; const uint16_t *col = (const uint16_t *)(Lemon + 8 + 8 * LEM_CLIPS) + 256 * (pose >> 8); const int y0 = ground + f->dy, x0 = cx + f->dx;
    for (int y = most(y0, Top); y < least(y0 + f->h, End); y++) { const int16_t *q = (const int16_t *)(p + row[y - y0]); const uint8_t *v = (const uint8_t *)(q + 2) - q[0]; uint16_t *o = Out + (y - Top) * N + x0; for (int x = most(q[0], -x0); x < least(q[0] + q[1], N - x0); x++) if (v[x]) o[x] = col[v[x]]; }
}

static const pip_glyph_t *glyph(const pip_font_t *f, uint32_t c) { for (int i = 0; i < f->n; i++) if (f->g[i].c == c) return &f->g[i]; return f->g; }
static int wide(const pip_font_t *f, const char *s, int n) { int w = 0; for (int i = 0; i < n; i++) w += glyph(f, (uint8_t)s[i])->adv; return w; }
static void write_n(const pip_font_t *f, const char *s, int n, float cx, int top, uint32_t col) {
    if (top - 24 > End || top + 2 * f->line < Top) return;
    uint16_t c = c565(col); int x = cx - wide(f, s, n) / 2.f; for (int i = 0; i < n; i++) { const pip_glyph_t *g = glyph(f, (uint8_t)s[i]); for (int r = most(0, Top - top - g->dy); r < least(g->h, End - top - g->dy); r++) for (int k = 0; k < g->w; k++) { int v = f->px[g->at + r * (g->w / 2) + k / 2]; v = k & 1 ? v & 15 : v >> 4; if (v) dot(x + g->dx + k, top + g->dy + r, c, v / 15.f); } x += g->adv; }
}
static void write(const pip_font_t *f, const char *s, float cx, int top, uint32_t col) { write_n(f, s, strlen(s), cx, top, col); }
static void icon(char c, int cx, int cy, uint32_t col) { char s[2] = {c, 0}; if (cy + 24 > Top && cy - 24 < End) write_n(&f_icon, s, 1, cx, cy, col); }
static void left(const pip_font_t *f, const char *s, int x, int top, uint32_t col) { write(f, s, x + wide(f, s, strlen(s)) / 2.f, top, col); }
static void pill(int x0, int y0, int x1, int y1, uint32_t col) { const float r = (y1 - y0) / 2.f, cy = y0 + r; if (y1 < Top || y0 > End) return; uint16_t c = c565(col); for (int y = most(y0, Top); y < least(y1, End); y++) for (int x = x0; x < x1; x++) { float px = x + .5f, dx = px < x0 + r ? x0 + r - px : px > x1 - r ? px - x1 + r : 0, dy = y + .5f - cy; dot(x, y, c, r + .5f - sqrtf(dx * dx + dy * dy)); } }
static void wrap(const pip_font_t *f, const char *s, float cx, int mid, int width, int lines, uint32_t col) {  // the last lines, centred on mid
    int from[12], len[12], n = 0, all = strlen(s), i = 0;
    while (i < all && n < 12) { while (s[i] == ' ') i++; int e = i, last = i; while (e < all) { int k = e; while (k < all && s[k] != ' ') k++; if (wide(f, s + i, k - i) > width && last > i) break; last = k; e = k; while (e < all && s[e] == ' ') e++; } if (last <= i) break; from[n] = i; len[n++] = last - i; i = last; }
    int first = n > lines ? n - lines : 0, y = mid - (n - first) * f->line / 2; for (int k = first; k < n; k++, y += f->line) write_n(f, s + from[k], len[k], cx, y, col);
}

// Which picture shows now: clip << 8 | number, or -1. A change of this number is a change of the figure.
static int look(float t) { float k = fmodf(t + 2.2f, 8.4f); if (k < .06f || (k > .17f && k < .24f) || (k > 3.9f && k < 3.96f) || (k > 4.07f && k < 4.14f)) return 1; if (k < .18f || (k > 3.9f && k < 4.08f)) return 2; return k > 4.3f && k < 5.3f ? 3 : k > 5.3f && k < 6.5f ? 4 : k > 7.2f && k < 7.8f ? 5 : 0; }
static int pose(const pip_state_t *s) {
    #define POSE(first, n, then) (f < n ? first << 8 | f : then << 8 | (f - n) % LEN_##then##_)
    enum { LEN_LEM_LISTEN_ = LEN_LISTEN, LEN_LEM_THINK_ = LEN_THINK, LEN_LEM_JUMP_ = LEN_JUMP };
    const int f = s->t * LEM_FPS, l = look(s->t);
    switch (s->screen) {
    case PIP_LISTEN: return s->words[0] ? -1 : POSE(LEM_LISTEN0, LEN_LISTEN0, LEM_LISTEN);
    case PIP_AGAIN: return POSE(LEM_THINK0, LEN_THINK0, LEM_THINK);
    case PIP_DONE: return s->wake ? POSE(LEM_WAKE, LEN_WAKE, LEM_JUMP) : POSE(LEM_JUMP0, LEN_JUMP0, LEM_JUMP);
    case PIP_ALARM: return LEM_PEEK << 8 | f % LEN_PEEK;
    case PIP_IDLE: if (s->asleep) return LEM_SMALL << 8 | (8 + (int)(s->t * 1.5f) % 4);  // while a time runs the time is all there is
        return LEM_SMALL << 8 | l;
    default: return -1;
    }
}

static void clock_text(char *o, float left) { int s = left + .999f, h = s / 3600; if (h) sprintf(o, "%d:%02d:%02d", h, s / 60 % 60, s % 60); else sprintf(o, "%d:%02d", s / 60, s % 60); }
// Settings: the groups as eight tiles, or one group with rows of 76 from y = 88 and the control on the right (pip_set.c knows the same places)
static bool Hit(const pip_state_t *s, int x0, int y0, int x1, int y1) { return s->down && s->fx >= x0 && s->fx < x1 && s->fy >= y0 && s->fy < y1; }
static void knob(char c, int x, int y, bool hit) { disc(x, y, hit ? 30 : 27, hit ? LEMON : LOW, 1); icon(c, x, y, hit ? 0x1A1400 : LEMON_IN); }
static void settings(const pip_state_t *s) {
    if (s->page < 0) { left(&f_title, "Settings", 34, 24, TEXT); knob('x', 420, 46, Hit(s, 370, 0, 480, 88)); for (int i = 0; i < 8; i++) { const int x = 28 + i % 2 * 216, y = 92 + i / 2 * 94; if (y > End || y + 86 < Top) continue; pill(x, y, x + 208, y + 84, Hit(s, i % 2 ? 240 : 0, y, i % 2 ? 480 : 240, y + 94) ? 0x4A3E10 : 0x1C180A); icon(PIP_PAGE[i].icon, x + 34, y + 42, LEMON); left(&f_text, PIP_PAGE[i].name, x + 62, y + 10, TEXT); left(&f_small, s->text[i], x + 62, y + 44, MUTED); } return; }
    const pip_page_t *p = &PIP_PAGE[s->page]; knob('b', 60, 46, Hit(s, 0, 0, 110, 88)); left(&f_title, p->name, 102, 24, TEXT); knob('x', 420, 46, Hit(s, 370, 0, 480, 88));
    for (int i = 0; i < p->rows; i++) {
        const pip_row_t *r = &p->row[i]; const int cy = 126 + i * 76; const bool lo = Hit(s, 222, cy - 38, 342, cy + 38), hi = Hit(s, 342, cy - 38, 480, cy + 38); if (cy - 40 > End || cy + 40 < Top) continue; left(&f_text, r->name, 34, cy - (r->more ? 30 : 18), TEXT); if (r->more) left(&f_small, r->more, 34, cy + 4, MUTED);
        if (r->kind == PIP_ROW_DOTS) { knob('-', 262, cy, lo); knob('+', 420, cy, hi); if (!s->val[i]) write(&f_small, "Silent", 341, cy - 13, MUTED); else for (int k = 0; k < 5; k++) disc(301 + k * 20, cy, 6, k < s->val[i] ? LEMON : LOW, 1); }
        else if (r->kind == PIP_ROW_PICK) { knob(r->high - r->low > 7 ? '-' : '<', 262, cy, lo); knob(r->high - r->low > 7 ? '+' : '>', 420, cy, hi); write(&f_small, s->text[i], 341, cy - 13, LEMON); }
        else if (r->kind == PIP_ROW_TWO) { const int v = s->val[i]; pill(236, cy - 26, 446, cy + 26, (v ? lo : hi) ? 0x4A3E10 : LOW); pill(v ? 342 : 239, cy - 23, v ? 443 : 340, cy + 23, LEMON); write(&f_small, r->names[0], 290, cy - 13, v ? SOFT : 0x1A1400); write(&f_small, r->names[1], 392, cy - 13, v ? 0x1A1400 : SOFT); }
        else if (r->kind == PIP_ROW_LEVEL) { pill(236, cy - 9, 446, cy + 9, LOW); const int w = 18 + 192 * lim(s->level, 0, 1); pill(236, cy - 9, 236 + w, cy + 9, s->resting ? LEMON : 0x6B5A1E); }
        else if (r->kind == PIP_ROW_BUTTON) { pill(262, cy - 26, 446, cy + 26, lo || hi ? LEMON_IN : LEMON); write(&f_small, s->text[i], 354, cy - 13, 0x1A1400); } else write(&f_small, s->text[i], 354, cy - 13, SOFT);
    }
}
static int twelve(const pip_state_t *s) { return s->h24 ? s->hour : s->hour % 12 ? s->hour % 12 : 12; }
static void bars(const pip_state_t *s) {  // when it listens, three bars on each side that follow the voice; no gear on the clock: the KEY key opens the settings
    const int cy = 349; if (s->deaf == 2) { icon('m', C, cy, 0x5A6472); return; } if (!s->hears) return;
    for (int i = 0; i < 3; i++) for (int k = -1; k < 2; k += 2) { const int x = C + k * (5 + i * 10), h = 4 + 7 * lim(.18f * (1 + sinf(s->t * 5 - i * 1.1f)) / 2 + s->level * (.35f + .65f * fabsf(sinf(s->t * 9 + i * 2.1f + k))), 0, 1); if (cy + h < Top || cy - h > End) continue; for (int y = most(cy - h, Top); y < least(cy + h, End); y++) for (int j = -3; j < 3; j++) { const float e = fabsf(y + .5f - cy) - (h - 3), d = j + .5f; dot(x + j, y, c565(LEMON), 3.5f - sqrtf(d * d + (e > 0 ? e * e : 0))); } }
}
// The small line of the clock and of a running time. While somebody talks, and a moment longer, the words that were heard stand there instead.
static bool Lined(int screen) { return screen == PIP_IDLE || screen == PIP_TIMER || screen == PIP_POMODORO || screen == PIP_STOPWATCH; }
static void line(const pip_state_t *s, const char *t, int top, uint32_t col, int width) { if (s->words[0]) wrap(&f_small, s->words, C, 308, width, 2, SOFT); else write(&f_text, t, C, top, col); }
void pip_ui_heard(pip_state_t *s, const char *heard, bool talks, int64_t now, int64_t *until) {
    if (!Lined(s->screen)) return;
    if (talks) *until = now + PIP_HEARD_MS;
    if (now < *until) snprintf(s->words, sizeof s->words, "%s", heard); else s->words[0] = 0;
}
static void idle_place(const pip_state_t *s, int *x, int *y) { float m = s->minute / 60.f * TAU; *x = C + sinf(m) * 190; *y = C - cosf(m) * 184; }

void pip_ui_draw(uint16_t *out, int top, int rows, const pip_state_t *s) {
    char a[24], b[12]; float r1[12]; int x, y;
    if (s->screen == PIP_POMODORO || s->screen == PIP_TIMER || s->screen == PIP_LISTEN || s->screen == PIP_DONE || s->screen == PIP_IDLE) { int fruit = s->screen == PIP_POMODORO && s->resting; if (fruit != Fruit) { slice_picture(fruit); Fruit = fruit; } }
    Out = out; Top = top; End = top + rows; memset(out, 0, rows * N * 2);
    switch (s->screen) {
    case PIP_IDLE:
        for (int i = 0; i < 12; i++) r1[i] = 214;
        ring_bars(199, r1, false, 1); idle_place(s, &x, &y); lemon(pose(s), x, y + 48);
        if (s->hour < 0) write(&f_title, "Say a command", C, 216, TEXT); else { sprintf(a, "%d:%02d", twelve(s), s->minute); write(&f_huge, a, C, 168, TEXT); } if (s->words[0] || (s->hour >= 0 && !s->no_date)) line(s, s->label, 290, MUTED, 330); bars(s); break;
    case PIP_LISTEN:
        for (int i = 0; i < 12; i++) r1[i] = 172 + 42 * lim(s->level * (.12f + 1.1f * fabsf(sinf(s->t * 6.1f + i * 2.4f) * cosf(s->t * 3.3f + i))), 0, 1);
        ring_bars(164, r1, true, 1); if (s->words[0]) wrap(&f_text, s->words, C, C, 238, 5, TEXT); else lemon(pose(s), C, 350); break;
    case PIP_TIMER: case PIP_POMODORO:
        for (int i = most(Top, 0); i < End; i++) memcpy(Out + (i - Top) * N, Dim + i * N, N * 2);
        ring_pieces(s); clock_text(a, s->left); { const bool h = strlen(a) > 5; write(h ? &f_big : &f_time, a, C, h ? 204 : 165, s->paused ? MUTED : TEXT); } line(s, s->paused ? "paused" : s->label, 294, s->paused ? LEMON : MUTED, 256);
        if (s->screen == PIP_POMODORO) { int n = s->rounds > 0 ? s->rounds : 4, gap = n > 6 ? 13 : 26; for (int i = 0; i < n; i++) disc(C - (n - 1) * gap / 2.f + i * gap, 146, n > 6 ? 4 : 7, i < s->round ? LEMON : i == s->round ? LEMON_IN : 0x3A3216, 1); } bars(s); break;
    case PIP_DONE:
        for (int i = 0; i < 12; i++) r1[i] = 208 + 7 * sinf(s->t * 4);
        ring_bars(184 + 4 * sinf(s->t * 4), r1, true, 1); x = pose(s); lemon(x, C, 326 - (x >> 8 == LEM_JUMP ? LEM_HOP[x & 255] * 9 / 10 : 0)); write(&f_text, s->label, C, 338, TEXT); break;
    case PIP_ALARM: {
        for (y = most(Top, 200); y < least(End, 376); y++) memcpy(Out + (y - Top) * N + C - 168, Dome + (y - 200) * 336, 336 * 2);
        lemon(pose(s), C, 472); for (y = most(Top, 376); y < End; y++) memset(Out + (y - Top) * N, 0, N * 2); for (x = 40; x < 440; x++) { dot(x, 376, c565(RIND), 1); dot(x, 377, c565(RIND), 1); }
        sprintf(a, "%d:%02d", twelve(s), s->minute); int w = wide(&f_huge, a, strlen(a)); write(&f_huge, a, s->h24 ? C : C - 28, 46, TEXT); if (!s->h24) write(&f_title, s->hour < 12 ? "AM" : "PM", C - 28 + w / 2.f + 36, 98, LEMON); write(&f_text, s->label, C, 402, SOFT); break; }
    case PIP_STOPWATCH: {
        int sec = s->left; for (int i = 0; i < 60; i++) { float g = i * TAU / 60, gx = C + sinf(g) * 212, gy = C - cosf(g) * 212; if (gy > Top - 12 && gy < End + 12) disc(gx, gy, i % 5 ? 6 : 9, i <= sec % 60 ? mixc(LEMON_IN, LEMON, i / 60.f) : LOW, 1); }
        float g = sec % 60 * TAU / 60; if (!s->paused) glow(C + sinf(g) * 212, C - cosf(g) * 212, 26, LEMON, .5f);
        if (sec < 3600) sprintf(a, "%d:%02d", sec / 60, sec % 60); else sprintf(a, "%d:%02d:%02d", sec / 3600, sec / 60 % 60, sec % 60);
        const pip_font_t *f = sec < 3600 ? &f_huge : &f_big; int w = wide(f, a, strlen(a)), at = sec < 3600 ? 168 : 190; sprintf(b, ".%d", (int)((s->left - sec) * 10)); write(f, a, C - 20, at, s->paused ? MUTED : TEXT); write(&f_title, b, C - 20 + w / 2.f + 18, 222, LEMON); line(s, s->paused ? "paused" : s->label, 298, s->paused ? LEMON : MUTED, 330); bars(s); if (s->paused) { pill(166, 386, 314, 430, 0x2A3038); write(&f_small, "Close", C, 395, TEXT); } break; }
    case PIP_SETTINGS: settings(s); break;
    default: lemon(pose(s), C, 322); write(&f_title, s->label[0] ? s->label : "Say it again?", C, 336, TEXT); wrap(&f_small, s->words, C, 404, 380, 2, MUTED);
    }
}

static void mark(uint32_t *b, int from, int to) { for (int i = most(from, 0) / 16; i <= least(to, N - 1) / 16; i++) *b |= 1u << i; }
void pip_ui_changed(const pip_state_t *a, const pip_state_t *b, uint32_t *bands) {
    *bands = 0; int x, y;
    if (a->screen != b->screen || a->paused != b->paused || a->round != b->round || a->resting != b->resting || a->hour != b->hour || a->minute != b->minute || a->total != b->total || a->h24 != b->h24 || a->no_date != b->no_date || a->deaf != b->deaf || a->hears != b->hears || a->asleep != b->asleep || a->wake != b->wake || a->page != b->page || (b->screen == PIP_SETTINGS && (a->down != b->down || (b->down && (a->fx != b->fx || a->fy != b->fy)))) || memcmp(a->val, b->val, sizeof a->val) || memcmp(a->text, b->text, sizeof a->text) || strcmp(a->label, b->label) || (!Lined(b->screen) && strcmp(a->words, b->words)) || (b->screen != PIP_LISTEN && b->screen != PIP_DONE && (int)(a->left + (b->screen == PIP_STOPWATCH ? 0 : .999f)) != (int)(b->left + (b->screen == PIP_STOPWATCH ? 0 : .999f)))) { *bands = (1u << 30) - 1; return; }
    if ((b->screen == PIP_TIMER || b->screen == PIP_POMODORO) && b->total < 60 && a->left != b->left) { *bands = (1u << 30) - 1; return; }
    bool face = pose(a) != pose(b); if (b->hears) mark(bands, 337, 361); if (strcmp(a->words, b->words)) mark(bands, 272, 345);
    switch (b->screen) {
    case PIP_IDLE: idle_place(b, &x, &y); if (face) mark(bands, y - 56, y + 50); break;
    case PIP_LISTEN: case PIP_DONE: *bands = (1u << 30) - 1; break;
    case PIP_ALARM: if (face) mark(bands, 240, 376); break;
    case PIP_STOPWATCH: if ((int)(a->left * 10) != (int)(b->left * 10)) mark(bands, 222, 285); break;
    case PIP_SETTINGS: if (b->page >= 0) for (int i = 0; i < PIP_PAGE[b->page].rows; i++) if (PIP_PAGE[b->page].row[i].kind == PIP_ROW_LEVEL && a->level != b->level) mark(bands, 116 + i * 76, 136 + i * 76); break;
    case PIP_AGAIN: if (face) mark(bands, 90, 326); break;
    default: break;
    }
}
