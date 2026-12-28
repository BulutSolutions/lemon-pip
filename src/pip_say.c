#include "pip_say.h"
#include <string.h>
#include "pip_voice.h"
static bool is(const char *a, const char *b) { return !strcmp(a, b); }
static void begin(pip_clock_t *c) { c->say_n = 0; }
static void add(pip_clock_t *c, int piece) { if (c->say_n < (int)(sizeof c->say / sizeof *c->say)) c->say[c->say_n++] = piece; }
static void end(pip_clock_t *c) { if (c->say_n) c->say_no++; }
static void one(pip_clock_t *c, int piece) { begin(c); add(c, piece); end(c); }
static void span(pip_clock_t *c, int64_t ms) {  // "one hour, twenty minutes"; seconds only below ten minutes
    int s = (ms + 999) / 1000, h; if (s < 1) s = 1; if (s >= 600 && s % 60) s = s / 60 * 60; h = s / 3600; if (h > 24) h = 24; if (h) add(c, SAY_H1 + h - 1); if (s / 60 % 60) add(c, SAY_M1 + s / 60 % 60 - 1); if (s % 60) add(c, SAY_S1 + s % 60 - 1);
}
static void at(pip_clock_t *c, int64_t local, bool half) { const int h = local / 3600 % 24, m = local / 60 % 60; add(c, SAY_T1 + (h + 11) % 12); add(c, m ? SAY_U1 + m - 1 : half ? -1 : SAY_OCLOCK); if (c->say[c->say_n - 1] < 0) c->say_n--; if (half) add(c, h < 12 ? SAY_AM : SAY_PM); }
void pip_say_volume(pip_clock_t *c, int level) { begin(c); add(c, SAY_OKAY); if (level) add(c, SAY_T1 + level - 1); end(c); }
void pip_say_ask(pip_clock_t *c, const char *t) { one(c, strstr(t, "alarm") || strstr(t, "wake me") || strstr(t, "remind me") ? SAY_WHEN : strstr(t, "timer") || strstr(t, "countdown") || strstr(t, "count down") ? SAY_HOW_LONG : SAY_AGAIN); }
int pip_say_join(int16_t *say, int n) { return n > 1 && say[n - 1] == SAY_NOW ? n - 1 : n; }
void pip_say_help(pip_clock_t *c) { one(c, SAY_HELP); }
void pip_say_cannot(pip_clock_t *c) { one(c, SAY_CANNOT); }
void pip_say_morning(pip_clock_t *c) { begin(c); if (c->wall / 3600 % 24 < 12) add(c, SAY_MORNING); add(c, SAY_ITS); at(c, c->wall, false); end(c); }
void pip_say_ring(pip_clock_t *c, const char *name) {
    static const char *const N[] = {"egg", "pasta", "pizza", "tea", "rice", "coffee", "bread", "cake", "chicken", "soup", "steak", "laundry"};
    if (c->ring_note && c->ring == 1) { c->ring_note = false; one(c, SAY_REMIND); return; }
    if (c->ring == 2) return;  // the bell wakes, not the voice
    if (c->ring == 3) { one(c, c->pomo.resting ? SAY_BREAK : SAY_WORK); return; }
    if (is(c->title, "Well done!")) { one(c, SAY_ROUNDS); return; }
    begin(c); add(c, SAY_UP); for (int i = 0; i < 12; i++) if (is(name, N[i])) { begin(c); add(c, SAY_R_EGG + i); } end(c);
}
static const struct { const char *why; int piece; } WHY[] = {{"no timer is running", SAY_NO_TIMER}, {"there is no such timer", SAY_NO_NAME}, {"I need a time for that", SAY_HOW_LONG}, {"four timers are running already", SAY_FULL}, {"the stopwatch is not running", SAY_NO_WATCH}, {"I don't know the time yet", SAY_NO_TIME}, {"at what time?", SAY_WHEN}, {"that time is over today", SAY_OVER}, {"no alarm is set", SAY_NO_ALARM}, {"no pomodoro is running", SAY_NO_POMO}};
void pip_say_answer(pip_clock_t *c, const char *how, bool meant) {
    const char *d = c->did; const pip_count_t *t = &c->timer[c->front]; const int64_t left = t->running ? t->at - c->now : t->left;
    if (is(how, "help")) { pip_say_help(c); return; }
    if (!d[0]) { if (meant && (is(how, "no") || is(how, "unclear") || is(how, "one word"))) one(c, SAY_AGAIN); return; }
    if (is(d, "again")) { if (c->say_n) c->say_no++; return; }
    if (c->view == PIP_AGAIN && is(c->title, "Hmm")) { for (unsigned i = 0; i < sizeof WHY / sizeof *WHY; i++) if (is(c->note, WHY[i].why)) one(c, WHY[i].piece); return; }
    begin(c);
    if (is(d, "clear")) add(c, SAY_CLEAR);
    else if (is(d, "timer.start") || is(d, "timer.restart")) { if (t->on) { span(c, t->total); add(c, SAY_NOW); } }
    else if (is(d, "timer.set")) { add(c, SAY_OKAY); span(c, t->total); }
    else if (is(d, "timer.add") || is(d, "timer.subtract")) { add(c, SAY_OKAY); span(c, left); add(c, SAY_LEFT); }
    else if (is(d, "timer.query_remaining") || is(d, "timer.query_paused")) { if (t->on) { span(c, left); add(c, SAY_LEFT); } }
    else if (is(d, "timer.stop")) add(c, c->many ? SAY_CLEAR : SAY_GONE);
    else if (is(d, "timer.reset")) add(c, SAY_OKAY);
    else if (is(d, "stopwatch.start") || is(d, "countup.start")) add(c, SAY_WATCH);
    else if (is(d, "stopwatch.stop") || is(d, "stopwatch.query_elapsed")) { if (is(d, "stopwatch.stop")) add(c, SAY_WATCH_STOP); span(c, c->watch.had + (c->watch.running ? c->now - c->watch.since : 0)); if (c->watch.running) add(c, SAY_SO_FAR); }
    else if (is(d, "stopwatch.close")) { add(c, SAY_WATCH_GONE); if (c->watch.had >= 1000) span(c, c->watch.had); }
    else if (is(d, "stopwatch.reset")) add(c, SAY_WATCH_ZERO); else if (is(d, "stopwatch.lap")) add(c, SAY_LAP);
    else if (is(d, "alarm.set")) { add(c, SAY_ALARM); at(c, c->alarm.at, true); if (c->said_day) add(c, c->said_day == 1 ? SAY_WEEKDAYS : c->said_day == 2 ? SAY_EVERYDAY : SAY_D1 + (c->alarm.at / 86400 + 4) % 7); if (c->fix_ask) add(c, c->alarm.at / 3600 % 24 < 12 ? SAY_OR_EVE : SAY_OR_MORN); }
    else if (is(d, "remind.in")) { add(c, SAY_REMIND_IN); span(c, t->total); } else if (is(d, "remind.at")) { add(c, SAY_REMIND_AT); const int64_t w = c->wall + (left + 500) / 1000; at(c, w, true); if (w / 86400 != c->wall / 86400) add(c, SAY_TOMORROW); }
    else if (is(d, "timer.ends")) { if (t->on && c->wall) { add(c, SAY_ENDS); at(c, c->wall + (left + 500) / 1000, true); } else if (t->on) { span(c, left); add(c, SAY_LEFT); } }
    else if (is(d, "clock.date")) { if (c->wall) { const pip_date_t x = pip_clock_date(c->wall); add(c, SAY_ITS); add(c, SAY_D1 + (c->wall / 86400 + 4) % 7); add(c, SAY_MO1 + x.month - 1); add(c, SAY_O1 + x.day - 1); } else add(c, SAY_NO_TIME); } else if (is(d, "alarm.cancel")) add(c, SAY_ALARM_OFF); else if (is(d, "alarm.snooze")) add(c, SAY_SNOOZE);
    else if (is(d, "alarm.query")) { add(c, SAY_ALARM_AT); at(c, c->alarm.nap ? c->alarm.nap : c->alarm.at, true); }
    else if (is(d, "pomodoro.start")) add(c, SAY_FOCUS); else if (is(d, "pomodoro.stop")) add(c, SAY_POMO_OFF); else if (is(d, "pomodoro.skip")) { if (c->pomo.on) add(c, c->pomo.resting ? SAY_BREAK : SAY_WORK); else add(c, SAY_ROUNDS); }
    else if (is(d, "pomodoro.query")) { span(c, c->pomo.running ? c->pomo.at - c->now : c->pomo.left); add(c, SAY_LEFT); }
    else if (is(d, "clock.query_time")) { if (c->wall) { add(c, SAY_ITS); at(c, c->wall, false); } else add(c, SAY_NO_TIME); }
    else if (strstr(d, ".pause")) add(c, SAY_PAUSED); else if (strstr(d, ".resume")) add(c, SAY_GO);
    end(c);
}
// ---- the sound: IMA ADPCM, 4 bits a sample
static const int16_t STEP[] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
bool pip_piece_start(pip_piece_t *s, const void *file, int piece) { const uint32_t *h = file; if (!h || h[0] != 0x31594153 || h[1] != SAY_PIECES || piece < 0 || piece >= SAY_PIECES) return false; *s = (pip_piece_t){.at = (const uint8_t *)file + h[2 + 2 * piece], .left = h[3 + 2 * piece]}; return true; }
int pip_piece_fill(pip_piece_t *s, int16_t *to, int n) {
    static const int8_t MOVE[] = {-1, -1, -1, -1, 2, 4, 6, 8}; int k = 0;
    for (; k < n && s->left; k++, s->left--) { const int v = s->half ? *s->at++ >> 4 : *s->at & 15, st = STEP[s->i]; s->half ^= 1; int q = st >> 3; if (v & 4) q += st; if (v & 2) q += st >> 1; if (v & 1) q += st >> 2; s->p += v & 8 ? -q : q; if (s->p > 32767) s->p = 32767; if (s->p < -32768) s->p = -32768; s->i += MOVE[v & 7]; if (s->i < 0) s->i = 0; if (s->i > 88) s->i = 88; to[k] = s->p; }
    return k;
}
