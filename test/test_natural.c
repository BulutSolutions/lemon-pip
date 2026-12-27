// What people really say, one line each: state | meant | sentence | what must happen. cc -Isrc test/test_natural.c src/pip_*.c -lm && ./a.out < test/natural.txt
#include <stdio.h>
#include <string.h>
#include "../src/pip_words.h"
int main(void) {
    char l[400]; int bad = 0, all = 0; while (fgets(l, sizeof l, stdin)) {
        l[strcspn(l, "\n")] = 0; if (!l[0] || l[0] == '#') continue; char st[12], said[300], want[80] = ""; if (sscanf(l, "%11[^|]|%299[^|]|%79[^\n]", st, said, want) < 2) continue; all++;
        static pip_clock_t c; static pip_result_t r; char text[420], got[160]; pip_state_t s; pip_clock_start(&c); pip_clock_time(&c, 1, 1798237440);  /* Friday 22:24 */
        if (strchr(st, 't')) { pip_do_t d = PIP_DO("timer.start"); d.seconds = 600; pip_clock_do(&c, &d); } if (strchr(st, 'a')) pip_clock_alarm(&c, true, 7, 0); if (strchr(st, 'w')) { pip_do_t d = PIP_DO("stopwatch.start"); pip_clock_do(&c, &d); } if (strchr(st, 'r')) { pip_clock_time(&c, 601000, 1798237440 + 601); }
        const char *how = pip_words_hear(&c, said, strchr(st, 'p') != 0, NULL, &r, text, sizeof text); pip_clock_show(&c, &s); int on = 0; for (int i = 0; i < 4; i++) on += c.timer[i].on; const pip_count_t *t = &c.timer[c.front];
        if (!strcmp(how, "asked")) snprintf(got, sizeof got, "ask %s", c.title); else if (c.ring) strcpy(got, "rings"); else if (strchr(st, 'r')) strcpy(got, "quiet"); else if (s.screen == PIP_AGAIN) snprintf(got, sizeof got, "says %s: %s", c.title, c.note); else if (s.screen == PIP_TIMER) snprintf(got, sizeof got, "timer %d%s%s%s%s", (int)(t->total / 1000), t->running ? "" : " paused", t->name[0] ? " " : "", t->name, on > 1 ? " second" : ""); else if (s.screen == PIP_ALARM) snprintf(got, sizeof got, "alarm %d:%02d", s.hour, s.minute); else if (s.screen == PIP_STOPWATCH) strcpy(got, "stopwatch"); else if (s.screen == PIP_POMODORO) strcpy(got, "pomodoro"); else snprintf(got, sizeof got, "clock%s", c.alarm.on ? " alarm on" : "");
        if (strcmp(got, want)) { bad++; printf("%-4s %-52s -> %s%s%s   (%s)\n", st, said, got, want[0] ? "   WANTED " : "", want, how); }
    } printf("natural test: %d sentences, %d wrong\n", all, bad); return bad;
}
