#include "pip_clock.h"
#include "pip_say.h"
#include <stdio.h>
#include <string.h>
#define DAY 86400
static bool is(const char *a, const char *b) { return !strcmp(a, b); }
static void copy(char *to, const char *from, int cap) { snprintf(to, cap, "%s", from); }
static const char *const TRY[] = {"ten minute timer", "wake me up at six forty", "what time is it", "start a pomodoro", "remind me in an hour", "count down from ten", "what can you do"}; enum { TRIES = 7 };  // each is in test/natural.txt
static void view(pip_clock_t *c, int screen, int seconds) { c->view = screen; c->view_until = seconds ? c->now + seconds * 1000 : 0; c->shown_since = c->now; }
static int64_t left_of(const pip_count_t *t, int64_t now) { int64_t v = t->running ? t->at - now : t->left; return v < 0 ? 0 : v; }
static void span(char *o, int cap, int s) {  // "25 minutes", "1 h 30 min"
    if (s % 3600 == 0 && s) snprintf(o, cap, "%d hour%s", s / 3600, s == 3600 ? "" : "s"); else if (s >= 3600) snprintf(o, cap, "%d h %d min", s / 3600, s / 60 % 60); else if (s % 60 == 0) snprintf(o, cap, "%d minute%s", s / 60, s == 60 ? "" : "s"); else if (s < 60) snprintf(o, cap, "%d second%s", s, s == 1 ? "" : "s"); else snprintf(o, cap, "%d min %d s", s / 60, s % 60);
}
void pip_clock_start(pip_clock_t *c) { memset(c, 0, sizeof *c); c->view = PIP_IDLE; c->rule.snooze_s = 540; c->rule.work_s = 1500; c->rule.short_s = 300; c->rule.long_s = 900; c->rule.rounds = 4; }
pip_date_t pip_clock_date(int64_t t) { const int64_t z = t / DAY + 719468; const int era = z / 146097, doe = z - (int64_t)era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153, m = mp < 10 ? mp + 3 : mp - 9; return (pip_date_t){yoe + era * 400 + (m <= 2), m, doy - (153 * mp + 2) / 5 + 1}; }
int64_t pip_clock_days(pip_date_t d) { const int y = d.year - (d.month <= 2), era = y / 400, yoe = y - era * 400, doy = (153 * (d.month + (d.month > 2 ? -3 : 9)) + 2) / 5 + d.day - 1; return era * 146097LL + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468; }
static bool weekend(int64_t t) { const int d = (t / DAY + 4) % 7; return d == 0 || d == 6; }  // 0 = Sunday
static int64_t workday(const pip_clock_t *c, int64_t at) { while (c->rule.repeat == 1 && weekend(at)) at += DAY; return at; }

static int soonest(const pip_clock_t *c) { int k = -1; for (int i = 0; i < PIP_TIMERS; i++) if (c->timer[i].on && (k < 0 || (c->timer[i].running && !c->timer[k].running) || (c->timer[i].running == c->timer[k].running && left_of(&c->timer[i], c->now) < left_of(&c->timer[k], c->now)))) k = i; return k; }
static void home(pip_clock_t *c) {  // what stays on the screen when nothing new happens
    int k = soonest(c); if (k >= 0) { if (!c->timer[c->front].on) c->front = k; view(c, PIP_TIMER, 0); } else if (c->pomo.on) view(c, PIP_POMODORO, 0); else if (c->watch.on) view(c, PIP_STOPWATCH, 0); else view(c, PIP_IDLE, 0);
}
static void quiet(pip_clock_t *c) { c->ring = 0; home(c); }
static void hush(pip_clock_t *c) { const bool woke = c->ring == 2; quiet(c); if (woke) pip_say_morning(c); }  // by the user
static void ring(pip_clock_t *c, int what, const char *title) { c->ring = what; c->ring_until = c->now + (what == 2 ? 300 : 60) * 1000;  /* nobody there: a timer gives up after a minute, the alarm after five */ copy(c->title, title, sizeof c->title); view(c, PIP_DONE, 0); }
static void alarm_at(pip_clock_t *c, int64_t at) { c->alarm.on = true; c->alarm.at = at; c->alarm.nap = 0; c->changes++; }
void pip_clock_alarm(pip_clock_t *c, bool on, int h, int m) { const int64_t now = c->wall ? c->wall : DAY; int64_t at = now - now % DAY + h * 3600 + m * 60; while (at <= now) at += DAY; alarm_at(c, workday(c, at)); c->alarm.on = on && c->wall; }
void pip_clock_keep(const pip_clock_t *c, pip_kept_t *k) { memset(k, 0, sizeof *k); k->mark = 0x50495031; k->alarm = c->alarm.on; k->at = c->alarm.at; k->nap = c->alarm.nap; for (int i = 0; i < PIP_TIMERS; i++) { const pip_count_t *t = &c->timer[i]; if (!t->on) continue; k->timer[i].on = t->remind ? 2 : 1; k->timer[i].running = t->running; k->timer[i].left = left_of(t, c->now); k->timer[i].total = t->total; k->timer[i].ends = c->wall + (left_of(t, c->now) + 500) / 1000; memcpy(k->timer[i].name, t->name, sizeof t->name); } }
void pip_clock_back(pip_clock_t *c, const pip_kept_t *k) {
    if (k->mark != 0x50495031 || !c->wall) return; c->alarm.on = k->alarm; c->alarm.at = k->at; c->alarm.nap = k->nap > c->wall ? k->nap : 0;
    if (c->alarm.on && c->alarm.at < c->wall - 600) { if (c->rule.repeat) pip_clock_alarm(c, true, k->at / 3600 % 24, k->at / 60 % 60); else c->alarm.on = false; }
    for (int i = 0; i < PIP_TIMERS; i++) { if (!k->timer[i].on || k->timer[i].total <= 0) continue; const int64_t l = k->timer[i].running ? (k->timer[i].ends - c->wall) * 1000 : k->timer[i].left; if (l < -600000) continue; pip_count_t *t = &c->timer[i]; t->on = true; t->running = k->timer[i].running; t->left = l < 0 ? 0 : l; t->total = k->timer[i].total; t->at = c->now + t->left; memcpy(t->name, k->timer[i].name, sizeof t->name); t->name[31] = 0; t->remind = k->timer[i].on == 2; c->front = i; }  // ended less than ten minutes ago: still rings
    home(c);
}

static void pomo_step(pip_clock_t *c, int64_t from) {  // work -> break -> work ... -> long break -> end
    if (!c->pomo.resting) { c->pomo.resting = true; c->pomo.total = c->pomo.round + 1 >= c->pomo.rounds ? c->pomo.rest : c->pomo.brk; }
    else { c->pomo.resting = false; c->pomo.total = c->pomo.work; if (++c->pomo.round >= c->pomo.rounds) { c->pomo.on = false; ring(c, 1, "Well done!"); pip_say_ring(c, ""); return; } }
    c->pomo.left = c->pomo.total; c->pomo.at = from + c->pomo.total; c->pomo.running = !c->rule.by_hand;
}
void pip_clock_time(pip_clock_t *c, int64_t now, int64_t wall) {
    c->now = now; c->wall = wall;
    for (int i = 0; i < PIP_TIMERS; i++) { pip_count_t *t = &c->timer[i]; if (t->on && t->running && now >= t->at) { char s[48]; t->on = false; c->changes++; c->rang_ms = t->total; copy(c->rang_name, t->remind ? "" : t->name, sizeof c->rang_name); c->ring_note = t->remind; if (t->name[0]) { snprintf(s, sizeof s, t->remind ? "%s" : "%s is done!", t->name); if (s[0] >= 'a' && s[0] <= 'z') s[0] -= 32; } else copy(s, "Time's up!", sizeof s); ring(c, 1, s); pip_say_ring(c, t->name); } }
    for (int guard = 0; guard < 64 && c->pomo.on && c->pomo.running && now >= c->pomo.at; guard++) { pomo_step(c, c->pomo.at); if (c->pomo.on) { if (c->ring != 1 && c->ring != 2) { c->ring = 3; c->ring_until = now + 4000; pip_say_ring(c, ""); } if (c->view != PIP_DONE) view(c, PIP_POMODORO, 0); } }
    if (c->watch.on && !c->watch.running && now - c->watch.since > 300000) { c->watch.on = false; if (c->view == PIP_STOPWATCH) home(c); }  // stands still for five minutes: the clock comes back
    if (c->alarm.nap && wall >= c->alarm.nap) { c->alarm.nap = 0; c->changes++; ring(c, 2, "Good morning!"); }
    if (c->alarm.on && wall && wall >= c->alarm.at) { const int64_t was = c->alarm.at; if (c->rule.repeat) { int64_t at = was; while (at <= wall) at += DAY; alarm_at(c, workday(c, at)); } else { c->alarm.on = false; c->changes++; } if (wall - was < 600) ring(c, 2, was / 3600 % 24 < 12 ? "Good morning!" : "It's time!"); }
    if (c->ring && now >= c->ring_until) { if (c->ring == 3) c->ring = 0; else quiet(c); }
    if (c->view_until && now >= c->view_until) home(c);
}

static int find(const pip_clock_t *c, const pip_do_t *d) {  // the timer that is meant: by name, else the one on the screen, else the next to end
    if (d->name[0]) { for (int i = 0; i < PIP_TIMERS; i++) if (c->timer[i].on && is(c->timer[i].name, d->name)) return i; return -1; }
    return c->view == PIP_TIMER && c->timer[c->front].on ? c->front : soonest(c);
}
static bool none(pip_clock_t *c, const char *why) { copy(c->note, why, sizeof c->note); view(c, PIP_AGAIN, 4); copy(c->title, "Hmm", sizeof c->title); return false; }
static void run(pip_count_t *t, int64_t now, bool on) { t->left = left_of(t, now); t->running = on; t->at = now + t->left; }
static void longer(pip_count_t *t, int64_t left, int64_t now) {  // the whole time grows or shrinks with what is left
    const int64_t max = 7ll * DAY * 1000; if (left < 0) left = 0; if (left > max) left = max; int64_t all = t->total + left - left_of(t, now); t->total = all < left ? left : all > max ? max : all; t->left = left; t->at = now + left;
}
static void begin(pip_clock_t *c, int i, int32_t ms, const char *name) { pip_count_t *t = &c->timer[i]; memset(t, 0, sizeof *t); t->on = t->running = true; t->total = t->left = ms; t->at = c->now + ms; copy(t->name, name, sizeof t->name); c->front = i; view(c, PIP_TIMER, 0); }
static void clear_all(pip_clock_t *c) { for (int i = 0; i < PIP_TIMERS; i++) c->timer[i].on = false; c->pomo.on = c->watch.on = false; c->ring = 0; }

bool pip_clock_do(pip_clock_t *c, const pip_do_t *d) {
    const char *w = d->intent; if (c->ring) c->ring = 0; c->fix_until = 0; c->fix_ask = false; c->said_day = 0; c->changes++; copy(c->did, w, sizeof c->did); c->many = d->all;
    if (!strncmp(w, "timer.", 6)) {
        const char *v = w + 6; int i;
        if (is(v, "start")) {
            if (d->seconds <= 0 || d->seconds > 7 * DAY) return none(c, "I need a time for that");
            for (i = 0; i < PIP_TIMERS && c->timer[i].on; i++) { }
            if (d->name[0]) for (int k = 0; k < PIP_TIMERS; k++) if (c->timer[k].on && is(c->timer[k].name, d->name)) i = k;
            if (i == PIP_TIMERS) return none(c, "four timers are running already");
            begin(c, i, d->seconds * 1000, d->name); c->fresh = 1; c->fresh_timer = i; c->fresh_until = c->now + 45000; if (d->remind) { c->timer[i].remind = true; copy(c->did, d->at ? "remind.at" : "remind.in", sizeof c->did); if (d->at) { c->fix_until = c->wall + 25; c->fix_timer = i; c->fix_ask = false; } } else { c->last_ms = d->seconds * 1000; copy(c->last_name, d->name, sizeof c->last_name); } return true;
        }
        if (is(v, "again")) { if (c->last_ms <= 0) return none(c, "no timer is running"); pip_do_t a = PIP_DO("timer.start"); a.seconds = c->last_ms / 1000; copy(a.name, c->last_name, sizeof a.name); return pip_clock_do(c, &a); }
        if (d->all) {
            bool any = false; for (i = 0; i < PIP_TIMERS; i++) { pip_count_t *t = &c->timer[i]; if (!t->on) continue; any = true; if (is(v, "stop")) t->on = false; else if (is(v, "pause")) run(t, c->now, false); else if (is(v, "resume")) run(t, c->now, true); else if (is(v, "reset") || is(v, "restart")) begin(c, i, t->total, (char[32]){0}); else if ((is(v, "add") || is(v, "subtract")) && d->seconds > 0) { int64_t l = left_of(t, c->now) + (is(v, "add") ? 1000 : -1000) * (int64_t)d->seconds; longer(t, l, c->now); } }
            if (!any) return none(c, "no timer is running"); home(c); return true;
        }
        i = find(c, d); if (i < 0) { if (is(v, "set") && d->seconds > 0) { for (i = 0; i < PIP_TIMERS && c->timer[i].on; i++) { } if (i < PIP_TIMERS) { begin(c, i, d->seconds * 1000, d->name); return true; } } return none(c, d->name[0] ? "there is no such timer" : "no timer is running"); }
        pip_count_t *t = &c->timer[i]; c->front = i; view(c, PIP_TIMER, 0);
        if (is(v, "stop")) { t->on = false; home(c); }
        else if (is(v, "pause")) run(t, c->now, false); else if (is(v, "resume")) run(t, c->now, true);
        else if (is(v, "reset") || is(v, "restart")) { bool on = is(v, "restart") || t->running; t->left = t->total; t->running = on; t->at = c->now + t->left; }
        else if (is(v, "set")) { if (d->seconds <= 0 || d->seconds > 7 * DAY) return none(c, "I need a time for that"); t->total = t->left = d->seconds * 1000; t->at = c->now + t->left; }
        else if (is(v, "add") || is(v, "subtract")) {
            if (d->seconds <= 0) return none(c, "I need a time for that");
            int64_t l = left_of(t, c->now) + (is(v, "add") ? 1000 : -1000) * (int64_t)d->seconds; longer(t, l, c->now);
        }
        return true;
    }
    if (!strncmp(w, "stopwatch.", 10) || is(w, "countup.start")) {
        const char *v = is(w, "countup.start") ? "start" : w + 10; int64_t has = !c->watch.on ? 0 : c->watch.had + (c->watch.running ? c->now - c->watch.since : 0);
        if (is(v, "start")) { c->watch.on = true; if (d->from_s >= 0) has = d->from_s * 1000ll; else if (c->watch.running) has = 0; c->watch.running = true; }  // a stopped one goes on, a running one starts anew
        else if (!c->watch.on) return none(c, "the stopwatch is not running");
        else if (is(v, "close") || (is(v, "stop") && !c->watch.running)) { copy(c->did, "stopwatch.close", sizeof c->did); c->watch.had = c->watch.running ? has : 0; c->watch.on = c->watch.running = false; home(c); return true; }  // stopped twice = away with it; "had" is told once more
        else if (is(v, "stop") || is(v, "pause")) c->watch.running = false; else if (is(v, "resume")) c->watch.running = true; else if (is(v, "reset")) { has = 0; if (!c->watch.running) { c->watch.on = false; c->watch.had = 0; home(c); return true; } }
        c->watch.had = has; c->watch.since = c->now; view(c, PIP_STOPWATCH, 0); return true;
    }
    if (!strncmp(w, "alarm.", 6)) {
        const char *v = w + 6;
        if (is(v, "snooze")) { if (!c->wall) return none(c, "I don't know the time yet"); c->alarm.nap = c->wall + (d->seconds > 0 ? d->seconds : c->rule.snooze_s); view(c, PIP_ALARM, 6); return true; }
        if (is(v, "set")) {
            if (!c->wall) return none(c, "I don't know the time yet"); if (d->hour < 0) return none(c, "at what time?");
            int64_t today = c->wall - c->wall % DAY; int h = d->hour, m = d->minute < 0 ? 0 : d->minute; if (d->half) h = h % 12 + (d->half == 2 ? 12 : 0); int64_t at = today + h * 3600 + m * 60;
            if (d->day == 2) at += DAY; else while (at <= c->wall) at += d->half || h > 12 || h == 0 ? DAY : DAY / 2;  // half not said: the next time the clock shows it
            if (d->day == 1 && at >= today + DAY) return none(c, "that time is over today");
            if (d->repeat >= 0) { c->rule.repeat = d->repeat; c->said_day = d->at ? 3 : d->repeat; } if (d->at) at = d->at;
            alarm_at(c, d->day || d->at ? at : workday(c, at)); view(c, PIP_ALARM, 6); c->fresh = 2; c->fresh_until = c->now + 45000; if (h > 0 && h < 24) { c->fix_until = c->wall + 25; c->fix_timer = -1; c->fix_ask = d->guess && !d->half && !d->day && c->alarm.at - c->wall > 6 * 3600; } return true;
        }
        if (is(v, "flip")) {  // d->half: 1 morning, 2 evening, 0 the other one
            const int k = c->fix_timer; copy(c->did, k < 0 ? "alarm.set" : "remind.at", sizeof c->did); int64_t *a = &c->alarm.at, x = k < 0 ? *a : c->wall + (left_of(&c->timer[k], c->now) + 500) / 1000; const int h = x / 3600 % 24, to = d->half ? d->half == 2 : h < 12; if ((h >= 12) != to) x += to ? DAY / 2 : -DAY / 2; while (x <= c->wall) x += DAY; if (x - c->wall > DAY && !c->said_day) x -= DAY;
            if (k < 0) { alarm_at(c, workday(c, x)); view(c, PIP_ALARM, 6); } else { pip_count_t *t = &c->timer[k]; t->total = t->left = (x - c->wall) * 1000; t->at = c->now + t->left; view(c, PIP_TIMER, 0); } return true;
        }
        if (!c->alarm.on && !c->alarm.nap) return none(c, "no alarm is set");
        if (is(v, "later")) { alarm_at(c, c->alarm.at + (d->seconds > 0 ? d->seconds : 600)); copy(c->did, "alarm.set", sizeof c->did); view(c, PIP_ALARM, 6); return true; }
        if (is(v, "cancel")) { c->alarm.on = false; c->rule.repeat = 0; c->alarm.nap = 0; home(c); } else view(c, PIP_ALARM, 6);
        return true;
    }
    if (!strncmp(w, "pomodoro.", 9)) {
        const char *v = w + 9;
        if (is(v, "start")) { if (c->pomo.on && !c->pomo.running && d->work_s < 0) { c->pomo.running = true; c->pomo.at = c->now + c->pomo.left; } else { c->pomo.on = c->pomo.running = true; c->pomo.resting = false; c->pomo.round = 0; c->pomo.rounds = d->rounds > 0 && d->rounds < 13 ? d->rounds : c->rule.rounds; c->pomo.work = (d->work_s > 0 ? d->work_s : c->rule.work_s) * 1000; c->pomo.brk = (d->short_s > 0 ? d->short_s : c->rule.short_s) * 1000; c->pomo.rest = (d->long_s > 0 ? d->long_s : c->rule.long_s) * 1000; c->pomo.total = c->pomo.left = c->pomo.work; c->pomo.at = c->now + c->pomo.work; } }
        else if (!c->pomo.on) return none(c, "no pomodoro is running");
        else if (is(v, "pause")) { if (c->pomo.running) c->pomo.left = c->pomo.at - c->now; c->pomo.running = false; } else if (is(v, "resume")) { if (!c->pomo.running) c->pomo.at = c->now + c->pomo.left; c->pomo.running = true; }
        else if (is(v, "stop")) { c->pomo.on = false; home(c); return true; } else if (is(v, "skip")) { pomo_step(c, c->now); if (!c->pomo.on) return true; }
        view(c, PIP_POMODORO, 0); return true;
    }
    if (is(w, "clock.query_time") || is(w, "clock.date")) { view(c, PIP_IDLE, 6); return true; }
    if (is(w, "generic.repeat")) { copy(c->did, "again", sizeof c->did); home(c); return true; }
    if (is(w, "generic.cancel")) return pip_clock_phrase(c, "stop");
    home(c); return true;
}
bool pip_clock_phrase(pip_clock_t *c, const char *p) {
    static const char *const STOP[] = {"stop", "stop it", "okay stop", "never mind", "cancel", "quiet", "cancel it", "be quiet", "cancel that", "shut up", "turn it off", "dismiss", "that's enough", "thank you", "thanks", "okay", "i'm up", "i'm awake"}, *const ALL[] = {"cancel everything", "stop everything", "clear everything", "cancel all", "stop all"}, *const SKIP[] = {"skip", "skip it", "skip this", "skip this break", "skip the break", "skip break", "skip this round", "next", "next round"}, *const POMO[] = {"let's do a pomodoro", "lets do a pomodoro", "do a pomodoro", "pomodoro", "let's focus", "lets focus", "focus time", "start focus", "start focusing"};
    #define ANY(l) ({ bool y = false; for (unsigned i = 0; i < sizeof l / sizeof *l; i++) y |= is(p, l[i]); y; })
    static const char *const YES[] = {"yes", "yes please", "yeah", "yep", "sure", "okay", "please", "please do", "do it", "correct", "right", "that's right", "of course", "yes start", "start", "yes it is"}, *const NO[] = {"no", "nope", "no thanks", "no thank you", "not now", "no no"}, *const HEARD[] = {"okay i heard you", "i heard you", "alright", "all right", "i'm awake now", "i am up", "i am awake", "enough", "okay okay", "stop please", "please stop", "please be quiet"};
    if (c->ring && c->ring != 3 && ANY(HEARD)) { quiet(c); return true; }
    if (c->now < c->ask_until && c->view == PIP_AGAIN) { if (ANY(YES)) { c->ask_until = 0; const pip_do_t d = c->asked; return pip_clock_do(c, &d); } if (ANY(NO)) { c->ask_until = 0; home(c); return true; } }
    if (ANY(ALL)) { clear_all(c); c->alarm.on = false; c->alarm.nap = 0; c->changes++; copy(c->did, "clear", sizeof c->did); home(c); return true; }
    if (ANY(POMO)) { pip_do_t d = PIP_DO("pomodoro.start"); return pip_clock_do(c, &d); }
    if (ANY(SKIP) && c->pomo.on && (!c->ring || c->ring == 3)) { pip_do_t d = PIP_DO("pomodoro.skip"); return pip_clock_do(c, &d); }
    static const char *const HOLD[] = {"pause", "pause it", "hold on"}, *const ON[] = {"resume", "resume it", "continue", "go on", "keep going"}, *const LEFT[] = {"how long is left", "time left", "how much is left", "how long"};
    const char *part = c->view == PIP_POMODORO ? "pomodoro." : c->view == PIP_STOPWATCH ? "stopwatch." : c->view == PIP_TIMER ? "timer." : 0, *verb = ANY(HOLD) ? "pause" : ANY(ON) ? "resume" : (ANY(LEFT) || (!strncmp(p, "how much time", 13) && strlen(p) < 22 && strstr(p, " left"))) && c->view != PIP_STOPWATCH ? c->view == PIP_POMODORO ? "query" : "query_remaining" : 0;
    if (part && verb) { char w[32]; snprintf(w, sizeof w, "%s%s", part, verb); pip_do_t d = PIP_DO(w); return pip_clock_do(c, &d); }  // the thing on the screen is meant
    if (ANY(STOP)) {
        if (c->ring && c->ring != 3) { quiet(c); return true; }
        if (is(p, "thank you") || is(p, "thanks") || is(p, "okay")) return true;  // polite, nothing to do
        const char *w = c->view == PIP_TIMER ? "timer.stop" : c->view == PIP_POMODORO ? "pomodoro.stop" : c->view == PIP_STOPWATCH ? "stopwatch.stop" : c->view == PIP_ALARM && (c->alarm.on || c->alarm.nap) ? "alarm.cancel" : 0;
        if (w) { pip_do_t d = PIP_DO(w); return pip_clock_do(c, &d); } home(c); return true;
    }
    return false;
}
bool pip_clock_runs(const pip_clock_t *c) { return c->view == PIP_TIMER || c->view == PIP_POMODORO || c->view == PIP_STOPWATCH; }
void pip_clock_tell(pip_clock_t *c, const char *title, const char *note) { c->ask_until = 0; if (pip_clock_runs(c)) return; copy(c->title, title, sizeof c->title); copy(c->note, note, sizeof c->note); view(c, PIP_AGAIN, 4); }
void pip_clock_again(pip_clock_t *c, const char *words) { if (pip_clock_runs(c)) { c->unsure = c->now + 3000; return; } (void)words; copy(c->title, "Say it again?", sizeof c->title); snprintf(c->note, sizeof c->note, "Try \"%s\"", TRY[c->now / 1000 % TRIES]); view(c, PIP_AGAIN, 5); }
void pip_clock_ask(pip_clock_t *c, const pip_do_t *d) {
    char t[24]; if (d->seconds > 0) { span(t, sizeof t, d->seconds); if (d->name[0]) snprintf(c->title, sizeof c->title, "%c%s, %s?", d->name[0] >= 'a' && d->name[0] <= 'z' ? d->name[0] - 32 : d->name[0], d->name + 1, t); else snprintf(c->title, sizeof c->title, "%s?", t); } else snprintf(c->title, sizeof c->title, "Alarm at %d:%02d?", d->hour, d->minute < 0 ? 0 : d->minute);
    copy(c->note, "Say yes, or tap", sizeof c->note); c->asked = *d; c->ask_until = c->now + 7000; view(c, PIP_AGAIN, 7);
}
static bool asked(pip_clock_t *c) { if (c->now >= c->ask_until || c->view != PIP_AGAIN) return false; c->ask_until = 0; return true; }
void pip_clock_tap(pip_clock_t *c) {
    if (c->ring && c->ring != 3) { hush(c); return; } if (asked(c)) { const pip_do_t d = c->asked; pip_clock_do(c, &d); return; }
    const char *w = c->view == PIP_TIMER ? (c->timer[c->front].running ? "timer.pause" : "timer.resume") : c->view == PIP_POMODORO ? (c->pomo.running ? "pomodoro.pause" : "pomodoro.resume") : c->view == PIP_STOPWATCH ? (c->watch.running ? "stopwatch.pause" : "stopwatch.resume") : 0;
    if (w) { pip_do_t d = PIP_DO(w); pip_clock_do(c, &d); } else home(c);
}
void pip_clock_show(const pip_clock_t *c, pip_state_t *s) {
    static const char *const D[] = {"Thursday", "Friday", "Saturday", "Sunday", "Monday", "Tuesday", "Wednesday"}, *const M[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}; char x[24];
    s->screen = c->view; s->t = (c->now - c->shown_since) / 1000.f; s->left = s->total = 0; s->paused = s->round = s->resting = s->wake = 0; s->label[0] = 0; s->hour = c->wall / 3600 % 24; s->minute = c->wall / 60 % 60; copy(s->words, c->note, sizeof s->words);
    switch (c->view) {
    case PIP_IDLE: if (!c->wall) { s->hour = -1; break; } { const pip_date_t d = pip_clock_date(c->wall); snprintf(s->label, sizeof s->label, "%s, %s %d", D[c->wall / DAY % 7], M[d.month - 1], d.day); if (c->now % 60000 > 52000) snprintf(s->label, sizeof s->label, "\"%s\"", TRY[c->now / 60000 % TRIES]); /* now and then what one can say */ } break;
    case PIP_TIMER: { const pip_count_t *t = &c->timer[c->front]; int more = 0; for (int i = 0; i < PIP_TIMERS; i++) more += i != c->front && c->timer[i].on; s->left = left_of(t, c->now) / 1000.f; s->total = t->total / 1000.f; s->paused = !t->running; span(x, sizeof x, t->total / 1000); if (t->name[0]) snprintf(s->label, sizeof s->label, "%s", t->name); else if (more) snprintf(s->label, sizeof s->label, "and %d more", more); else snprintf(s->label, sizeof s->label, "of %s", x); break; }
    case PIP_POMODORO: s->left = (c->pomo.running ? c->pomo.at - c->now : c->pomo.left) / 1000.f; s->total = c->pomo.total / 1000.f; s->round = c->pomo.round; s->rounds = c->pomo.rounds; s->resting = c->pomo.resting; s->paused = !c->pomo.running; copy(s->label, c->pomo.resting ? "break" : "focus", sizeof s->label); break;
    case PIP_STOPWATCH: s->left = (c->watch.had + (c->watch.running ? c->now - c->watch.since : 0)) / 1000.f; s->paused = !c->watch.running; copy(s->label, "stopwatch", sizeof s->label); break;
    case PIP_ALARM: { const int64_t at = c->alarm.nap ? c->alarm.nap : c->alarm.at; int in = at - c->wall; s->hour = at / 3600 % 24; s->minute = at / 60 % 60; if (in >= 3600) snprintf(s->label, sizeof s->label, "in %d hour%s %d min", in / 3600, in < 7200 ? "" : "s", in / 60 % 60); else snprintf(s->label, sizeof s->label, "in %d min", (in + 59) / 60); break; }
    case PIP_DONE: copy(s->label, c->title, sizeof s->label); s->wake = c->ring == 2; break;
    case PIP_AGAIN: copy(s->label, c->title, sizeof s->label); break;
    }
    if (s->left < 0) s->left = 0; if (c->now < c->unsure && pip_clock_runs(c)) copy(s->label, "Say it again?", sizeof s->label);
}
