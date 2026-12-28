// Orders in the middle of something: two timers, a paused one, something that rings, the stopwatch, pomodoro, and talks in several turns ("a / b"). state|sentence|expected (see test/state.txt)
#include <stdio.h>
#include <string.h>
#include "../src/pip_voice.h"
#include "../src/pip_words.h"
#define NOW 1798293600ll  // Saturday, 26 December 2026, 14:00
#define PUT(...) k += snprintf(o + k, cap - k, "%s", k ? " + " : ""), k += snprintf(o + k, cap - k, __VA_ARGS__)
static void timer(pip_clock_t *c, int s, const char *n) { pip_do_t d = PIP_DO("timer.start"); d.seconds = s; strcpy(d.name, n); pip_clock_do(c, &d); }
static void at(pip_clock_t *c, long long s) { pip_clock_time(c, 1000 + s * 1000, NOW + s); }
static long long left(const pip_clock_t *c, const pip_count_t *t) { return ((t->running ? t->at - c->now : t->left) + 500) / 1000; }
static bool says(const pip_clock_t *c, int p) { for (int i = 0; i < c->say_n; i++) if (c->say[i] == p) return true; return false; }
static void line(const pip_clock_t *c, const pip_clock_t *w, bool said, const char *st, char *o, int cap) {
    int k = 0, gone = 0, had = 0; o[0] = 0; const bool named = !strcmp(st, "two"), idle = !strcmp(st, "idle"); const char *d = c->did;
    if (w->ring && !c->ring && !c->alarm.nap) { bool more = false; for (int i = 0; i < PIP_TIMERS; i++) more |= c->timer[i].on; if (!more) PUT("silence"); } if (c->alarm.nap && !w->alarm.nap) PUT("snooze %lld", (long long)(c->alarm.nap - c->wall));
    for (int i = 0; i < PIP_TIMERS; i++) { had += w->timer[i].on; gone += w->timer[i].on && !c->timer[i].on; } if (named && had == 2 && gone == 2) PUT("cancel all"); else for (int i = 0; i < PIP_TIMERS; i++) {
        const pip_count_t *t = &c->timer[i], *b = &w->timer[i]; const char *n = named ? b->name : "", *sp = named ? " " : ""; if (idle) { if (t->on) PUT("timer %lld", left(c, t)); continue; }
        if (!t->on && b->on) { if (!w->ring) PUT("cancel%s%s", sp, n); } else if (t->on && !b->on) PUT("timer %lld%s%s", left(c, t), t->name[0] && named ? " " : "", named ? t->name : ""); else if (t->on && w->ring) PUT("timer %lld", left(c, t)); else if (t->on && strcmp(t->name, b->name)) PUT("timer %lld %s", left(c, t), t->name); else if (t->on && t->running != b->running) PUT("%s%s%s", t->running ? "resume" : "pause", sp, n); else if (t->on && left(c, t) != left(w, b)) { if (left(c, t) * 1000 == b->total) PUT("restart%s%s", sp, n); else PUT("left%s%s %lld", sp, n, left(c, t)); }
    }
    if (c->alarm.on && !w->ring && (!w->alarm.on || c->alarm.at != w->alarm.at || idle)) PUT("alarm %02d:%02d", (int)(c->alarm.at / 3600 % 24), (int)(c->alarm.at / 60 % 60)); if (!c->alarm.on && w->alarm.on && !w->ring) PUT("cancel alarm");
    if (w->watch.on) { if (!c->watch.on) PUT("close"); else if (!c->watch.running) PUT("stop"); else if (c->watch.had + (c->watch.running ? c->now - c->watch.since : 0) < 1000) PUT("reset"); else if (!strcmp(d, "stopwatch.lap")) PUT("lap"); else if (said && says(c, SAY_SO_FAR)) PUT("tell watch"); }
    if (w->pomo.on) { if (!c->pomo.on) PUT("stop"); else if (c->pomo.resting) PUT("skip"); else if (!c->pomo.running) PUT("pause"); else if (!strcmp(d, "pomodoro.query")) PUT("tell left"); }
    if (c->volume) PUT("volume"); if (!k && said && says(c, SAY_ALARM_AT)) PUT("tell alarm"); if (!k && said && (says(c, SAY_LEFT) || says(c, SAY_ENDS)) && !w->pomo.on) { if (named) PUT("tell %s", c->timer[c->front].name); else PUT("tell left"); } if (!k && said && says(c, SAY_ITS)) PUT("tell time"); if (!k) PUT("none");
}
int main(int argc, char **argv) {
    char l[600]; int n = 0, right = 0, deaf = 0, wrong = 0; const bool meant = argc < 2 || strcmp(argv[1], "room");
    while (fgets(l, sizeof l, stdin)) {
        l[strcspn(l, "\n")] = 0; char *a = strchr(l, '|'), *b = a ? strchr(a + 1, '|') : 0; if (l[0] == '#' || !b) continue; *a++ = 0; *b++ = 0; static pip_clock_t c, was; static pip_result_t r; char text[420], got[300], turn[500]; pip_clock_start(&c); at(&c, -900);
        if (!strcmp(l, "two")) { at(&c, -60); timer(&c, 600, "pasta"); timer(&c, 300, "eggs"); } if (!strcmp(l, "paused")) { at(&c, -60); timer(&c, 600, ""); at(&c, 0); pip_do_t d = PIP_DO("timer.pause"); pip_clock_do(&c, &d); } if (!strcmp(l, "ringing")) { at(&c, -600); timer(&c, 600, ""); }
        if (!strcmp(l, "waking")) pip_clock_alarm(&c, true, 14, 0); if (!strcmp(l, "alarm")) pip_clock_alarm(&c, true, 7, 0); if (!strcmp(l, "watch")) { at(&c, -60); pip_do_t d = PIP_DO("stopwatch.start"); pip_clock_do(&c, &d); } if (!strcmp(l, "pomo")) { at(&c, -60); pip_do_t d = PIP_DO("pomodoro.start"); pip_clock_do(&c, &d); }
        at(&c, 0); c.did[0] = 0; was = c; unsigned no = c.say_no; snprintf(turn, sizeof turn, "%s", a); for (char *p = turn, *q; p; p = q) { if ((q = strstr(p, " / "))) *q = 0, q += 3; no = c.say_no; c.volume = 0; pip_words_hear(&c, p, meant, 0, &r, text, sizeof text); }
        line(&c, &was, c.say_no != no, l, got, sizeof got); n++; char w[200]; snprintf(w, sizeof w, "%s", b); bool eq = !strcmp(got, w) || (!strcmp(w, "snooze") && !strncmp(got, "snooze ", 7)) || (!strcmp(got, "stop") && !strcmp(w, "pause") && c.watch.on) || (!strcmp(w, "timer 600") && !strcmp(got, "restart")); if (eq) right++; else if (!strcmp(got, "none")) deaf++; else wrong++; if (!eq) printf("%s %-7s %s\t did %s | wanted %s\n", !strcmp(got, "none") ? "deaf " : "WRONG", l, a, got, w);
    } printf("state test: %d sentences, %d right, %d not understood, %d wrong\n", n, right, deaf, wrong); return 0;
}
