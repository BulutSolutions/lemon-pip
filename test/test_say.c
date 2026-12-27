// What the lemon answers: state | meant | sentence | words. With a file name it also writes the sound of each answer there (16 kHz). cc -DPIP_SAY_TEXT -Isrc test/test_say.c src/pip_*.c -lm && ./a.out assets/voice.bin [DIR] < test/say.txt
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/pip_say.h"
#include "../src/pip_words.h"
#include "../src/pip_voice.h"
static uint32_t file[700000];
int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : 0; if (f) { fread(file, 1, sizeof file, f); fclose(f); } char l[400]; int bad = 0, all = 0;
    while (fgets(l, sizeof l, stdin)) {
        l[strcspn(l, "\n")] = 0; char st[12], said[200], want[220] = ""; if (l[0] == '#' || sscanf(l, "%11[^|]|%199[^|]|%219[^\n]", st, said, want) < 2) continue; all++; static pip_clock_t c; static pip_result_t r; char text[420], got[400] = ""; pip_clock_start(&c); pip_clock_time(&c, 1, 1798237440);
        if (strchr(st, 't') || strchr(st, 'n')) { pip_do_t d = PIP_DO("timer.start"); d.seconds = 600; if (strchr(st, 'n')) strcpy(d.name, "pasta"); pip_clock_do(&c, &d); } if (strchr(st, 'a')) pip_clock_alarm(&c, true, 7, 0); if (strchr(st, 'w')) { pip_do_t d = PIP_DO("stopwatch.start"); pip_clock_do(&c, &d); } if (strchr(st, 'f')) { pip_do_t d = PIP_DO("pomodoro.start"); pip_clock_do(&c, &d); }
        if (strchr(st, '+')) pip_clock_time(&c, 145001, 1798237440 + 145); const unsigned was = c.say_no;
        if (!strncmp(said, "WAIT ", 5)) pip_clock_time(&c, 1 + atoi(said + 5) * 1000ll, 1798237440 + atoi(said + 5)); else for (char *a = said, *b; a; a = b) { if ((b = strstr(a, " / "))) *b = 0, b += 3; if (!strcmp(a, "...")) { pip_words_giveup(&c); continue; } pip_words_hear(&c, a, strchr(st, 'p') != 0, NULL, &r, text, sizeof text); }  /* a / b: in two pieces, "...": silence */
        if (c.say_no != was) for (int i = 0; i < c.say_n; i++) { strcat(got, i ? " " : ""); strcat(got, SAY_TEXT[c.say[i]]); } if (strcmp(got, want)) { bad++; printf("%-3s %-44s -> %s   WANTED %s\n", st, said, got, want); }
        if (argc > 2 && c.say_no != was) { char p[300]; snprintf(p, sizeof p, "%s/%03d.raw", argv[2], all); FILE *o = fopen(p, "wb"); for (int i = 0; i < c.say_n; i++) { pip_piece_t s; int16_t b[160]; int n; if (!pip_piece_start(&s, file, c.say[i])) { printf("no sound\n"); return 1; } while ((n = pip_piece_fill(&s, b, 160))) fwrite(b, 2, n, o); } fclose(o); snprintf(p, sizeof p, "%s/%03d.txt", argv[2], all); o = fopen(p, "w"); fputs(got, o); fclose(o); }
    } printf("answers test: %d sentences, %d wrong\n", all, bad); return bad;
}
