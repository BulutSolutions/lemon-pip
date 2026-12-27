#include "pip_bell.h"
#include <math.h>
#include <string.h>
typedef struct { const char *name; int notes, tail; struct { short ms, hz; } n[8]; float fade, ratio, second, rise, sweep; } bell_t;  // second: a softer tone ratio times higher; rise: ms; sweep: how much a note climbs in 100 ms
static const bell_t B[PIP_BELLS] = {
    {"Lemon", 4, 9000, {{0, 523}, {160, 659}, {320, 784}, {480, 1047}}, .99965f, 2, .12f, 20, 0},
    {"Bells", 3, 22000, {{0, 523}, {600, 392}, {1200, 659}}, .99985f, 2.76f, .22f, 8, 0},
    {"Kalimba", 6, 6000, {{0, 659}, {150, 784}, {300, 1047}, {520, 784}, {670, 1047}, {820, 1319}}, .9993f, 3, .18f, 3, 0},
    {"Birds", 7, 3000, {{0, 1900}, {110, 2100}, {220, 1900}, {620, 2200}, {730, 1900}, {840, 2300}, {950, 2100}}, .9978f, 2, .05f, 15, .35f},
};
static const bell_t *of(int i) { return &B[i < 0 || i >= PIP_BELLS ? 0 : i]; }
const char *pip_bell_name(int i) { return of(i)->name; }
static const float EVEN[PIP_BELLS] = {1, 1.2f, .95f, 5};  // so that all bells are about equally loud from the small speaker, by the board's own microphone
// the same steps as the voice (pip_set_voice), a little above it
float pip_bell_loud(int volume, int times) { static const float V[] = {0, 1520, 3040, 5500, 9400, 15200}; return V[volume < 0 ? 0 : volume > 5 ? 5 : volume] * (times > 3 ? 1 : .5f + times / 6.f); }
void pip_bell_start(pip_bell_t *b, int sound, bool brief, float loud) { memset(b, 0, sizeof *b); b->kind = sound; b->loud = loud * EVEN[sound < 0 || sound >= PIP_BELLS ? 0 : sound]; b->notes = brief ? 2 : of(sound)->notes; b->all = of(sound)->n[b->notes - 1].ms * 16 + of(sound)->tail; }
bool pip_bell_fill(pip_bell_t *b, int16_t *to, int n) {
    const bell_t *k = of(b->kind);
    for (int i = 0; i < n; i++, b->at++) {
        float v = 0; for (int q = 0; q < b->notes; q++) {
            const int since = b->at - k->n[q].ms * 16; if (since < 0) continue; if (!since) b->amp[q] = 1; if (b->amp[q] < .001f) continue;
            b->turn[q] += k->n[q].hz * (1 + k->sweep * since / 1600.f) / 16000; if (b->turn[q] >= 1000) b->turn[q] -= 1000;
            const float up = since / (k->rise * 16); v += (sinf(6.2831853f * (b->turn[q] - (int)b->turn[q])) + k->second * sinf(6.2831853f * fmodf(b->turn[q] * k->ratio, 1)) * b->amp[q]) * b->amp[q] * (up < 1 ? up : 1); b->amp[q] *= k->fade;
        }
        const int tail = b->all - b->at; v *= b->loud * .6f * (tail < 0 ? 0 : tail < 1600 ? tail / 1600.f : 1); to[i] = v > 30000 ? 30000 : v < -30000 ? -30000 : v;
    }
    return b->at < b->all;
}
