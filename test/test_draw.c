// Does drawing only the changed bands give the same picture as drawing everything? Every screen for 24 seconds, 25 pictures a second. cc -O2 -fsanitize=address -Isrc test/test_draw.c src/pip_ui.c src/pip_set.c src/pip_clock.c src/pip_words.c src/pip_text.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/pip_ui.h"
static uint16_t lit[480 * 480], dim[480 * 480], a[480 * 480], b[480 * 480]; static uint8_t map[480 * 480]; static uint16_t half[336 * 176];
int main(int n, char **v) {
    FILE *f = fopen(n > 1 ? v[1] : "assets/lemon.bin", "rb"); if (!f) return puts("no assets/lemon.bin"), 1; fseek(f, 0, SEEK_END); long z = ftell(f); void *p = malloc(z); rewind(f); if (fread(p, 1, z, f) != (size_t)z) return 1; pip_ui_lemon(p); pip_ui_start(lit, dim, map, half); int bad = 0; long bands = 0, frames = 0;
    for (int k = 0; k < 2 * PIP_SCREENS; k++) {
        pip_state_t was, is; memset(&was, 0, sizeof was); was.screen = -1; const int sc = k % PIP_SCREENS; if (sc == PIP_SETTINGS) continue;
        for (int i = 0; i < 600; i++) {
            memset(&is, 0, sizeof is); is.screen = sc; is.t = i * .04f; is.hour = 10; is.minute = i / 100 * 10; is.total = k < PIP_SCREENS ? 1500 : 25; is.left = sc == PIP_STOPWATCH ? (int)(is.t * 10) / 10.f : is.total - is.t; is.asleep = is.wake = k >= PIP_SCREENS; if (i % 100 > 30 && i % 100 < 80) snprintf(is.words, sizeof is.words, "%.*s", (i % 100 - 30) * 2, "so what time are we going to leave for the airport tomorrow then or is it too early to say"), is.hears = i % 100 < 60; is.hears = i % 200 > 120; is.level = is.hears || sc == PIP_LISTEN || sc == PIP_SETTINGS ? .5f + .5f * (i % 7) / 7 : 0; strcpy(is.label, "Say it again?"); uint32_t m; pip_ui_changed(&was, &is, &m); if (was.screen < 0) m = (1u << 30) - 1;
            for (int q = 0; q < 30; q++) if (m >> q & 1) { pip_ui_draw(a + q * 16 * 480, q * 16, 16, &is); bands++; } pip_ui_draw(b, 0, 480, &is); frames++; if (memcmp(a, b, sizeof a)) { if (!bad++) printf("screen %d differs at %.2f s\n", sc, is.t); memcpy(a, b, sizeof a); } was = is;
        }
    }
    printf("%ld pictures, %.1f of 30 bands each, %d wrong\n", frames, (double)bands / frames, bad); return bad > 0;
}
