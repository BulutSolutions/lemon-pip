// One voice close by while others talk without a pause: the piece must begin with that voice and end soon after it.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../lib/tinyasr/include/tasr_seg.h"
// "talk": noise in syllables of 0.2 s with short dips; far all the time, near (12 dB louder) from a to b seconds, silence in it from p to q
static int run(int near, float far, float a, float b, float p, float q, float *from, float *to) {
    static int16_t buf[16000 * 15], in[320]; tasr_seg_t s; tasr_seg_init(&s, buf, 16000 * 15); s.hang = 25; s.noise_floor = 1.68e-6f; s.init = 1; s.near = near; srand(3); int pieces = 0; *from = *to = 0;
    for (int k = 0; k < 50 * 14; k++) { const float t = k / 50.f; float v = far * (k % 10 < 8 ? 1 : .3f); if (t >= a && t < b && !(t >= p && t < q)) v = .06f * (k % 10 < 8 ? 1 : .3f); if (v < .0003f) v = .0003f;
        for (int i = 0; i < 320; i++) in[i] = (int16_t)(32767 * v * ((rand() % 2001 - 1000) / 1000.f)); const int n = tasr_seg_feed(&s, in, 320);
        if (n) { const float end = t + .02f, start = end - n / 16000.f; if (end > b && !*to) { *from = start; *to = end; } pieces++; tasr_seg_next(&s); } }
    return pieces;
}
int main(void) { int bad = 0; float f, t;
    #define T(what, ok) do { if (!(ok)) { bad++; printf("%s: piece %.2f to %.2f\n", what, f, t); } } while (0)
    run(1, .015f, 5, 8, 0, 0, &f, &t); T("near voice over talk", f > 4.5f && f < 5.1f && t < 9.6f);
    run(0, .015f, 5, 8, 0, 0, &f, &t); T("switched off: one long piece", t == 0 || t - f > 10);
    run(1, 0, 5, 8, 0, 0, &f, &t); T("quiet room", f > 4.6f && f < 5 && t > 8.4f && t < 8.7f);
    run(1, .015f, 5, 9, 6.5f, 7.3f, &f, &t); T("a pause for thought does not end it", f < 5.1f && t > 9.5f);
    printf("piece test: %d wrong\n", bad); return bad; }
