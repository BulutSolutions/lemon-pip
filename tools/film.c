// Plays a list of spoken commands on the real clock code and writes what the board would show and say: 25 pictures a second (480x480 RGB565) to standard output,
// the sound (16 kHz, 16 bit) and the times of every sentence to files. Lines of the list: SAY seconds words | WAIT seconds | JUMP seconds | AT unix-time
// cc -O2 -include stdlib.h -Isrc tools/film.c src/pip_*.c -lm -o film; ./film LIST SOUND.raw TIMES.txt > pictures.raw
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/pip_bell.h"
#include "../src/pip_say.h"
#include "../src/pip_set.h"
#include "../src/pip_ui.h"
#define PIP_SAY_TEXT
#include "../src/pip_voice.h"
#include "../src/pip_words.h"
#define FPS 25
#define PART (16000 / FPS)
static uint16_t lit[480 * 480], dim[480 * 480], a[480 * 480], half[336 * 176]; static uint8_t map[480 * 480];
static pip_clock_t c; static pip_set_t set; static pip_state_t is; static int64_t now, wall = 1798293600; static double film; static void *voice; static FILE *sound, *times;
static int16_t queue[24]; static int queued, playing = -1; static pip_piece_t piece; static pip_bell_t bell; static bool rings; static double quiet_until; static int rung; static unsigned said;
static void *file(const char *n) { FILE *f = fopen(n, "rb"); if (!f) exit(1); fseek(f, 0, SEEK_END); long z = ftell(f); void *p = malloc(z + 3); rewind(f); if (fread(p, 1, z, f) != (size_t)z) exit(1); fclose(f); return p; }
static bool talks(void) { return playing >= 0 || film < quiet_until; }
static void hear_out(void) {  // one picture's worth of sound
    int16_t o[PART]; memset(o, 0, sizeof o); int n = 0;
    if (c.say_no != said) { said = c.say_no; queued = c.say_n; memcpy(queue, c.say, sizeof queue); playing = 0; quiet_until = film + .3; rings = false; pip_piece_start(&piece, voice, queue[0]); fprintf(times, "%.2f\tCLOCK\t", film + .3); for (int i = 0; i < queued; i++) fprintf(times, "%s%s", i ? " " : "", SAY_TEXT[queue[i]]); fprintf(times, "\n"); }
    if (playing >= 0 && film >= quiet_until) { while (n < PART && playing >= 0) { const int k = pip_piece_fill(&piece, o + n, PART - n); n += k; if (!k) { if (++playing < queued) pip_piece_start(&piece, voice, queue[playing]); else { playing = -1; quiet_until = film + .4; } } } }
    else if (c.ring && playing < 0 && film >= quiet_until) { if (!rings) { rings = true; pip_bell_start(&bell, c.ring == 2 ? 2 : 1, false, .5f); fprintf(times, "%.2f\tBELL\t%d\n", film, c.ring); } if (!pip_bell_fill(&bell, o, PART)) { rings = false; quiet_until = film + .5; } }
    else if (!c.ring) rings = false;
    fwrite(o, 2, PART, sound);
}
static void show(double step, float listen, float loud) {
    now += step * 1000; pip_clock_time(&c, now, wall + now / 1000); pip_clock_show(&c, &is); is.hears = 0; is.level = 0; is.deaf = 0; is.no_date = 0;
    if (listen >= 0) { if (pip_clock_runs(&c)) is.hears = 1; else { is.screen = PIP_LISTEN; is.t = .4f + listen; is.label[0] = is.words[0] = 0; is.paused = 0; } is.level = loud; }
    pip_ui_draw(a, 0, 480, &is); fwrite(a, 1, sizeof a, stdout); hear_out(); film += 1. / FPS;
}
int main(int argc, char **v) {
    if (argc < 4) return 2; pip_ui_lemon(file("assets/lemon.bin")); voice = file("assets/voice.bin"); pip_ui_start(lit, dim, map, half); set = PIP_SET_FIRST; pip_clock_start(&c); pip_set_rules(&set, &c); FILE *f = fopen(v[1], "r"); sound = fopen(v[2], "wb"); times = fopen(v[3], "w"); char l[300];
    while (f && fgets(l, sizeof l, f)) {
        l[strcspn(l, "\n")] = 0; char *w = strchr(l, ' '); if (!w) continue; *w++ = 0; const double s = atof(w);
        if (!strcmp(l, "AT")) { wall = atoll(w) - now / 1000; pip_clock_time(&c, now, wall + now / 1000); }
        else if (!strcmp(l, "WAIT")) { for (double t = 0; t < s; t += 1. / FPS) show(1. / FPS, -1, 0); }
        else if (!strcmp(l, "JUMP")) { for (int i = 0; i < 30; i++) show(s / 30, -1, 0); }
        else if (!strcmp(l, "SAY")) {
            char *text = strchr(w, ' ') + 1; fprintf(times, "%.2f\tYOU\t%s\t%.2f\n", film, text, s); for (double t = 0; t < s + .5; t += 1. / FPS) show(1. / FPS, t, t < s ? .35f + .5f * fabsf(sinf(t * 7) * sinf(t * 2.3f)) : .05f);
            static pip_result_t r; static char x[420]; const char *how = pip_words_hear(&c, text, true, 0, &r, x, sizeof x); if (c.volume) pip_set_order(&set, &c);
            if (!strcmp(how, "more")) { for (double t = 0; t < 1.2; t += 1. / FPS) show(1. / FPS, t, .05f); pip_words_giveup(&c); }
            fprintf(times, "%.2f\tDID\t%s\n", film, how); for (int i = 0; i < 250 && (i < 8 || talks()); i++) show(1. / FPS, !strcmp(how, "more") ? i * .04f : -1, .05f);
        }
    }
    fclose(sound); fclose(times); return 0;
}
