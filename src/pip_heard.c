// Puts right what the ear misspells: a word that is no word ("freeoze", "pausta") becomes the nearest one that belongs to a clock or to a running timer, and some mishearings of whole words are known by their neighbours ("a minute a half").
#include "pip_more.h"
#include "pip_text.h"
#include "pip_real.h"
#include <stdio.h>
#include <string.h>
static bool is(const char *a, const char *b) { return !strcmp(a, b); }
static int least(int a, int b) { return a < b ? a : b; }
static int apart(const char *a, const char *b) {  // letters to change; two neighbours changed over count once
    const int n = strlen(a), m = strlen(b); if (n > 15 || m > 15) return 9; int d[16][16]; for (int i = 0; i <= n; i++) for (int j = 0; j <= m; j++) { if (!i || !j) { d[i][j] = i + j; continue; } int v = least(least(d[i - 1][j], d[i][j - 1]) + 1, d[i - 1][j - 1] + (a[i - 1] != b[j - 1])); if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) v = least(v, d[i - 2][j - 2] + 1); d[i][j] = v; } return d[n][m];
}
static const char *const CLOCK[] = {"timer", "timers", "alarm", "alarms", "minute", "minutes", "second", "seconds", "hour", "hours", "countdown", "stopwatch", "pomodoro", "pause", "paused", "unpause", "freeze", "resume", "cancel", "remind", "reminder", "nudge", "buzz", "wake", "morning", "evening", "afternoon", "tonight", "tomorrow", "weekday", "weekdays", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday", "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen", "twenty", "thirty", "forty", "fifty", "quarter", "half", "volume", "louder", "quieter", "voice", "please", "start", "stretch", "snooze", "another", "extra", "remaining", "restart", "called", "pasta", "eggs", "bread", "dough", "rice", "coffee", "laundry", "washing", "sourdough", "biscuits", "potatoes", "oven", "music", "weather", "lights", 0};
static bool real(const char *w) { const int n = strlen(w); for (const char *p = REAL; (p = strstr(p, w)); p++) if ((p == REAL || p[-1] == ' ') && (!p[n] || p[n] == ' ')) return true; return false; }  // an English word that only looks like one of the clock's
static bool known(const char *w) { return pip_text_second_knows(w) || real(w); }
static const char *near(const char *w, const pip_clock_t *c) {  // 0 = leave it
    const int n = strlen(w); if (n < 4 || strchr(w, '\'')) return 0; static char name[32]; const int most = n < 7 ? 1 : n < 10 ? 2 : 3; int best = most + 1; const char *hit = 0; bool tie = false;
    for (int i = 0; i < PIP_TIMERS; i++) if (c->timer[i].on && c->timer[i].name[0] && !strchr(c->timer[i].name, ' ')) { const int d = apart(w, c->timer[i].name); if (d <= most + (n > 4 && n < 7) && d < best + (n > 4 && n < 7) && *w == *c->timer[i].name) { best = d; snprintf(name, sizeof name, "%s", c->timer[i].name); hit = name; } } if (hit) return hit;
    for (const char *const *l = CLOCK; *l; l++) { const int d = apart(w, *l) + (*w != **l); if (d < best) best = d, hit = *l, tie = false; else if (d == best) tie = true; } return tie ? 0 : hit;
}
static bool number(const char *w) { static const char *const N[] = {"one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen", "twenty", "thirty", "forty", "fifty", "sixty", "ninety", 0}; for (const char *const *l = N; *l; l++) if (is(w, *l)) return true; return false; }
static bool unit(const char *w) { return is(w, "minute") || is(w, "minutes") || is(w, "second") || is(w, "seconds") || is(w, "hour") || is(w, "hours"); }
static bool in(const char *t, const char *w) { const int n = strlen(w); for (const char *p = t; (p = strstr(p, w)); p++) if ((p == t || p[-1] == ' ') && (!p[n] || p[n] == ' ')) return true; return false; }
bool pip_heard(const char *t, const pip_clock_t *c, char *o, int cap) {  // t: small letters, one blank between words. false = nothing to put right
    static char b[420]; static const char *w[84]; static char keep[8][32]; int n = 0, k = 0, kept = 0; snprintf(b, sizeof b, "%s", t); char *save; for (char *q = strtok_r(b, " ", &save); q && n < 80; q = strtok_r(NULL, " ", &save)) w[n++] = q; if (!n || strlen(t) > 400) return false; w[n] = w[n + 1] = w[n + 2] = ""; bool did = false; const bool clock = in(t, "timer") || in(t, "alarm") || in(t, "wake") || in(t, "countdown"), when = in(t, "alarm") || in(t, "wake") || in(t, "a m") || in(t, "p m") || in(t, "morning");
    for (int i = 0; i < n; i++) if (!known(w[i])) { const char *x = near(w[i], c); if (x && kept < 8) { snprintf(keep[kept], sizeof keep[0], "%s", x); w[i] = keep[kept++]; did = true; } }
    #define PUT(x) (k += snprintf(o + k, k < cap ? cap - k : 0, "%s%s", k ? " " : "", x))
    for (int i = 0; i < n && k < cap - 40; i++) {
        const char *a = i ? w[i - 1] : "", *x = w[i], *y = w[i + 1], *z = i + 2 < n ? w[i + 2] : "", *zz = i + 3 < n ? w[i + 3] : ""; const bool end = i == n - 1;
        #define FIX(cond, words, skip) if (cond) { PUT(words); i += skip; did = true; continue; }
        FIX((is(x, "minute") || is(x, "hour")) && is(y, "a") && is(z, "half"), is(x, "hour") ? "hour and a half" : "minute and a half", 2)
        FIX((is(x, "minute") || is(x, "minutes") || is(x, "hour")) && (is(y, "in") || is(y, "an") || is(y, "on")) && is(z, "a") && (is(zz, "quarter") || is(zz, "quart") || !strncmp(zz, "half", 4)), is(x, "hour") ? (zz[0] == 'h' ? "hour and a half" : "hour and a quarter") : zz[0] == 'h' ? "minute and a half" : "minute and a quarter", 3)
        FIX((is(x, "minute") || is(x, "hour")) && (is(y, "in") || is(y, "an")) && number(z) && (unit(zz) || (i + 4 < n && unit(w[i + 4]))), is(x, "hour") ? "hour and" : "minute and", 1)
        FIX(is(x, "in") && (is(a, "minutes") || is(a, "minute")) && i > 1 && (number(w[i - 2]) || is(w[i - 2], "a")) && number(y) && (is(z, "seconds") || (number(z) && is(zz, "seconds"))), "and", 0)
        FIX(is(x, "quart") && is(a, "a") && i > 1 && is(w[i - 2], "and"), "quarter", 0) FIX(end && is(a, "a") && i > 2 && is(w[i - 2], "and") && unit(w[i - 3]) && (is(x, "ho") || is(x, "hal") || is(x, "haf") || is(x, "have") || is(x, "hall")), "half", 0)
        FIX(is(x, "timer") && is(y, "is") && is(z, "one") && is(zz, "for"), "timers", 1) FIX(is(x, "now") && is(a, "an") && i > 1 && is(w[i - 2], "of"), "hour", 0)
        FIX(end && is(a, "level") && (is(x, "to") || is(x, "too") || is(x, "for")), is(x, "for") ? "four" : "two", 0) FIX(is(x, "pause") && is(a, "the") && (is(y, "countdown") || is(y, "timer")), "paused", 0)
        FIX(is(a, "up") && i > 1 && is(w[i - 2], "wake") && (is(x, "cool") || is(x, "coal") || is(x, "cole") || is(x, "calls")), "call", 0) FIX(is(x, "when") && (is(y, "we") || is(y, "you") || is(y, "i")) && is(z, "left") && is(zz, "off"), "where", 0) FIX(is(x, "whats"), "what's", 0)
        FIX(is(x, "quarter") && number(y) && !unit(z) && !is(a, "and") && (when || clock), "quarter to", 0) FIX(is(x, "quarter") && is(y, "oh") && number(z), "quarter to", 1) FIX(is(a, "a") && is(x, "four") && (is(y, "minute") || is(y, "hour")) && is(z, "for"), "full", 0)
        FIX(is(x, "la") && end && is(a, "the"), "lot", 0) FIX(is(x, "quarter") && is(y, "an") && is(z, "hour"), "quarter of", 0)
        FIX(is(x, "un") && is(y, "pause"), "unpause", 1) FIX(is(a, "a") && is(x, "four") && number(y) && (unit(z) || (number(z) && unit(zz))), "full", 0)
        FIX(is(x, "every") && end && when, "every day", 0) FIX((is(x, "fri") || is(x, "fry") || is(x, "free")) && is(a, "to"), "friday", 0)
        FIX((is(x, "da") || is(x, "day") || is(x, "dates") || is(x, "dat")) && (is(a, "today's") || is(a, "todays")), "date", 0) FIX((is(x, "da") || is(x, "dates") || is(x, "day")) && is(a, "the") && i > 1 && (is(w[i - 2], "me") || is(w[i - 2], "what's") || is(w[i - 2], "out")) && !is(y, "after") && !(is(y, "of")), "date", 0)
        FIX(is(x, "did") && is(y, "date") && is(a, "me"), "the", 0) FIX((is(x, "of") || is(x, "up")) && is(y, "of") && is(z, "it"), "up a bit", 2) FIX(is(x, "of") && is(y, "a") && (is(z, "bit") || is(z, "little")) && (is(a, "speak") || is(a, "turn")), "up", 0) FIX(is(x, "of") && is(y, "it") && (is(a, "up") || is(a, "down")) && in(t, "voice"), "a bit", 1)
        FIX(is(x, "lit") && is(a, "a"), "little", 0) FIX(is(x, "out") && is(a, "voice") && i > 2 && is(w[i - 3], "turn"), "up", 0) FIX(is(x, "before") && is(a, "volume") && end, "to four", 0)
        FIX(is(x, "me") && i && (is(a, "remind") || is(a, "nudge") || is(a, "ping")) && (number(y) || is(y, "an") || is(y, "a") || is(y, "half")) && (unit(z) || is(z, "an") || unit(zz)), "me in", 0) FIX(is(x, "meet") && (is(y, "in") || is(y, "an")) && is(a, "nudge"), is(y, "in") ? "me" : "me in", 0)
        FIX(is(x, "have") && is(y, "an") && is(z, "hour") && (is(a, "put") || is(a, "for") || is(a, "in") || is(a, "add") || is(a, "another")), "half", 0) FIX(is(x, "is") && is(y, "long") && (is(a, "twice") || is(a, "half")), "as", 0) FIX(is(x, "to") && is(y, "time") && is(a, "me"), "the", 0)
        FIX((is(x, "it's") || is(x, "its")) && is(y, "zero") && is(a, "timer"), "hits", 0) FIX(is(x, "called") && end && is(a, "up"), "call", 0) FIX(is(x, "eight") && (is(y, "minute") || is(y, "hour")) && is(z, "and"), "a", 0) FIX(is(x, "in") && i == 0 && is(y, "that") && (is(z, "timer") || is(z, "alarm")), "bin", 0)
        if ((is(y, "timer") || is(y, "timers") || is(y, "countdown") || is(a, "the")) && strlen(x) > 3 && !is(x, "timer") && !is(x, "time")) { bool put = false; for (int q = 0; q < PIP_TIMERS && !put; q++) { const char *m = c->timer[q].name; const int far = is(a, "the") && (is(y, "timer") || is(y, "countdown")) ? 2 : 1; if (c->timer[q].on && strlen(m) > 3 && !strchr(m, ' ') && !is(x, m) && *x == *m && (int)apart(x, m) <= far) { bool own = false; for (int r = 0; r < PIP_TIMERS; r++) own |= c->timer[r].on && is(c->timer[r].name, x); if (!own) { PUT(m); put = did = true; } } } if (put) continue; }
        PUT(x);
    } (void)clock; return did;
}
