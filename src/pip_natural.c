// How people really say it -> a sentence the text step surely knows. "I need to leave in half an hour" -> "start a timer for half an hour". Only words are turned; the number itself is read by the text step.
#include "pip_words.h"
#include <stdio.h>
#include <string.h>
#define MOST 24
static char B[420]; static const char *W[MOST + 1]; static int N;
static bool in(const char *w, const char *list) { const int n = strlen(w); for (const char *p = list; (p = strstr(p, w)); p += n) if ((p == list || p[-1] == ' ') && (p[n] == ' ' || !p[n])) return true; return false; }
static int find(const char *list) { for (int i = 0; i < N; i++) if (in(W[i], list)) return i; return -1; }
static bool say(const char *phrase) { char t[420]; int k = 0; t[0] = 0; for (int i = 0; i < N; i++) k += snprintf(t + k, sizeof t - k, i ? " %s" : "%s", W[i]); const char *p = strstr(t, phrase); const int n = strlen(phrase); return p && (p == t || p[-1] == ' ') && (p[n] == ' ' || !p[n]); }
static bool whole(const char *const *l) { char t[420]; int k = 0; t[0] = 0; for (int i = 0; i < N; i++) k += snprintf(t + k, sizeof t - k, i ? " %s" : "%s", W[i]); for (; *l; l++) if (!strcmp(t, *l)) return true; return false; }
static const char NUM[] = "one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty thirty forty fifty sixty seventy eighty ninety hundred", UNIT[] = "second seconds minute minutes hour hours";
#define SAYS(...) whole((const char *const[]){__VA_ARGS__, 0})
static bool number(int i) { return i >= 0 && i < N && (in(W[i], NUM) || in(W[i], "a an half quarter quarters couple of and point")); }
static void join(char *o, int cap, int from, int to) { int k = 0; o[0] = 0; for (int i = from; i < to && k < cap; i++) k += snprintf(o + k, cap - k, k ? " %s" : "%s", W[i]); }
// the length of time in the sentence: words from .. to; clear: with a real number, not only "a minute"
static bool span(int *from, int *to, bool *clear) {
    int u = find(UNIT); if (u < 1) return false; int a = u; while (number(a - 1)) a--; while (a < u && in(W[a], "and of point")) a++; if (a == u) return false; int e = u + 1;
    for (int again = 0; again < 2 && e < N; again++) { int j = e + !strcmp(W[e], "and"), k = j; while (number(k)) k++; if (k > j && k < N && in(W[k], UNIT)) e = k + 1; }
    if (e + 1 < N && !strcmp(W[e], "and")) { if (e + 2 < N && !strcmp(W[e + 1], "a") && in(W[e + 2], "half quarter")) e += 3; }
    *from = a; *to = e; *clear = false; for (int i = a; i < e; i++) if (in(W[i], NUM) || in(W[i], "half quarter quarters couple")) *clear = true; return true;
}
static void length(char *o, int cap, int from, int to) { char s[160]; join(s, sizeof s, from, to); const char *p = !strncmp(s, "a couple of ", 12) ? s + 12 : !strncmp(s, "couple of ", 10) ? s + 10 : 0; if (p) snprintf(o, cap, "two %s", p); else snprintf(o, cap, "%s", s); }
int pip_natural(const char *text, bool early, bool runs, char *out, int cap, char *name, int ncap) {
    name[0] = 0; snprintf(B, sizeof B, "%s", text); N = 0; char *save; for (char *w = strtok_r(B, " ", &save); w; w = strtok_r(NULL, " ", &save)) { if (in(w, "please hey pip lemon just actually well um uh okay ok so now hi hello") && strcmp(text, w)) continue; if (N == MOST) return 0; W[N++] = w; } W[N] = 0; if (!N) return 0;
    while (N > 2 && in(W[0], "could can would will") && !strcmp(W[1], "you")) { memmove(W, W + 2, (N - 1) * sizeof *W); N -= 2; }
    if (find("don't not never usually always another monday tuesday wednesday thursday friday saturday sunday both said says") >= 0 && !say("never mind") && !SAYS("don't wake me", "don't wake me up", "don't wake me tomorrow", "don't wake me up tomorrow", "do not wake me up", "do not wake me up tomorrow", "i don't need the timer anymore", "i don't need it anymore", "i don't need the alarm", "i don't need an alarm", "i don't need the timer")) return 0;
    int a, e; bool clear; const bool time = span(&a, &e, &clear);
    if (time) for (int i = 0; i < N; i++) if ((i < a || i >= e) && in(W[i], NUM) && !(i > 0 && !strcmp(W[i], "one") && find("count") >= 0)) return 0;  /* a second number: two wishes, or half understood */ char len[160] = ""; if (time) length(len, sizeof len, a, e);
    const int count = find("count counting"); if (count >= 0 && find("up ups") >= 0 && find(NUM) >= 0) return 0; const bool back = find("back down backward backwards countdown") >= 0;
    if ((count >= 0 && back) || (count >= 0 && say("from") && say("to"))) {  // "count back from ten": seconds, if it does not say what
        if (time && clear) { snprintf(out, cap, "start a timer for %s", len); return 1; } int i = count; while (i < N && !in(W[i], NUM)) i++; int j = i; while (j < N && in(W[j], NUM)) j++; if (i == N) return 0; join(len, sizeof len, i, j); snprintf(out, cap, "start a timer for %s seconds", len); return 1;
    }
    if (early) return 0;
    { int p = find("timer"); if (p < 0) p = find("countdown"); if (p >= 2 && in(W[p - 1], "minute minutes second seconds hour hours")) {  // "I need a fourteen minute timer (for the pasta)"
        int i = p - 1; while (i > 0 && in(W[i - 1], NUM) && !in(W[i - 1], "a an")) i--; bool fits = i < p - 1; for (int q = 0; q < i; q++) if (!in(W[q], "i i'd we need want would like love give get us me can could may have set start make put create run let's do a an the my new another")) fits = false;
        if (p + 1 < N) { int q = p + 1; if (strcmp(W[q], "for")) fits = false; else { q++; if (q < N && in(W[q], "the my a an our")) q++; if (q == N || N - q > 2) fits = false; for (int k = q; k < N; k++) if (in(W[k], NUM) || in(W[k], "me us tomorrow today tonight")) fits = false; if (fits) join(name, ncap, q, N); } }
        if (fits) { join(len, sizeof len, i, p); snprintf(out, cap, "start a timer for %s%s", len, strcmp(W[i], "one") || i + 2 < p ? in(W[p - 1], "minute second hour") ? "s" : "" : ""); return 1; }
    } }
    if (find("ago last was were took every used per old since yesterday already") >= 0 && !say("did that take")) return 0;
    #define DO(t, r) { snprintf(out, cap, "%s", t); return r; }
    if (SAYS("how long do i have", "how much longer", "how long is it", "am i done yet", "is it done yet", "am i done", "is it done", "how much is left", "what's left", "how long left", "how many minutes are left", "how many minutes left", "how long until it's done", "is it ready", "how much time")) DO("how much time is left", 1)
    if (SAYS("hold on a second", "hold on a minute", "hold it", "hang on", "hang on a second", "wait", "wait a minute", "wait a second", "one second", "give me a second", "stop for a second", "stop for a moment", "stop the clock")) { if (!runs) return 0; DO("pause the timer", 1) }
    if (SAYS("i'm back", "i am back", "carry on", "go", "let's go on", "let's continue", "go ahead", "start again", "you can continue")) { if (!runs) return 0; DO("continue the timer", 1) }
    if (SAYS("start over", "start it over", "from the beginning", "start from the beginning", "again", "one more time", "same again", "do that again")) DO("restart the timer", 1)
    if (SAYS("i don't need the timer anymore", "i don't need it anymore", "never mind stop it", "never mind the timer", "no more timer", "get rid of the timer", "i'm done", "i am done", "we're done", "that's it", "forget the timer", "stop counting")) { if (!runs) return 0; DO("cancel the timer", 1) }
    if (SAYS("time me", "measure my time", "measure the time", "start counting", "start timing", "time this", "how long does this take", "count up", "count the time")) DO("start the stopwatch", 1)
    if ((!strcmp(W[0], "how") && say("did that take")) || SAYS("how long did it take", "what's my time", "how long has it been", "how much time has passed")) DO("how long has the stopwatch been running", 1)
    if (SAYS("what time will you wake me", "what time will you wake me up", "when will you wake me", "when will you wake me up", "when do i get up", "when do i have to get up", "is there an alarm", "is my alarm on", "is the alarm on")) DO("when is my alarm", 1)
    if (say("don't wake me") || say("do not wake me") /* only the short ones come here */ || SAYS("no alarm tomorrow", "no alarm", "i don't need the alarm", "i don't need an alarm")) DO("cancel my alarm", 1)
    if (SAYS("i want to focus", "i want to focus for a while", "help me focus", "i need to focus", "time to focus", "time to work", "let's get to work", "i want to work", "i want to study", "let's study", "i need to study")) DO("start a pomodoro", 1)
    // a time of the day
    const bool wake = say("wake me") || say("get up") || say("be up") || say("get me up") || say("wake up"), mind = say("remind me") || say("i have to") || say("i need to") || say("let me know") || say("tell me"); 
    if (wake || mind) for (int i = 0; i < N - 1; i++) if (in(W[i], "at by for before") && (in(W[i + 1], NUM) || in(W[i + 1], "half quarter")) && !(time && a == i + 1)) {
        char t[160]; int j = i + 1, k = 0; t[0] = 0; for (; j < N && (in(W[j], NUM) || in(W[j], "half quarter past to o clock a m p tomorrow morning")); j++) { if (in(W[j], "o clock")) continue; k += snprintf(t + k, sizeof t - k, k ? " %s" : "%s", W[j]); }
        if (j < N && in(W[j], "of and")) return 0; for (int q = j; q < N; q++) if (in(W[q], NUM)) return 0; for (int q = 0; q < i; q++) if (in(W[q], NUM)) return 0;
        const bool am = j < N && (say("in the morning") || say("this morning")), pm = say("in the evening") || say("in the afternoon") || say("tonight") || say("at night"); snprintf(out, cap, "set an alarm for %s%s%s", t, am ? " a m" : pm ? " p m" : "", say("tomorrow") && !strstr(t, "tomorrow") ? " tomorrow" : ""); return wake || say("remind me") ? 1 : 2;
    }
    if (runs && N <= 4 && !time && !strcmp(W[N - 1], "more")) { int i = in(W[0], "add give") ? 1 : 0; if (i && !strcmp(W[1], "me")) i++; int j = i; while (j < N && in(W[j], NUM)) j++; if (j > i && j == N - 1) { join(len, sizeof len, i, j); snprintf(out, cap, "add %s minutes to the timer", len); return 1; } }
    if (!time) { const int m = find("make change set"); if (m >= 0 && runs && m + 2 < N && in(W[m + 1], "it that") ) { int i = m + 2; if (!strcmp(W[i], "to")) i++; int j = i; while (j < N && in(W[j], NUM)) j++; if (j > i && j == N) { join(len, sizeof len, i, j); snprintf(out, cap, "set the timer to %s minutes", len); return 1; } } return 0; }
    if (find("more longer extra") >= 0 && (runs || find("add") >= 0)) { snprintf(out, cap, "add %s to the timer", len); return 1; }
    if ((find("off less shorter remove subtract minus cut shave knock trim") >= 0 || say("too long")) && runs) { snprintf(out, cap, "subtract %s from the timer", len); return 1; }
    if (find("off drop shorten reduce less shorter by onto alarm longer") >= 0 || (e < N && !strcmp(W[e], "and") && !(e + 1 < N && in(W[e + 1], "let tell then remind call wake")))) return 0;  /* half understood: better ask again */
    if (runs && (say("make it") || say("make that") || say("change it") || say("set it") || say("down to") || say("remaining time to") || say("the rest of")) ) { snprintf(out, cap, "set the timer to %s", len); return 1; }
    static const char *const NAME[] = {"egg", "eggs", "pasta", "pizza", "tea", "rice", "coffee", "bread", "cake", "chicken", "potatoes", "soup", "steak", "cookies", "laundry", "nap", "workout", "homework", "break", "shower", "meeting", "reading", "meditation"};
    int nm = -1; for (int i = 0; i < N; i++) for (unsigned k = 0; k < sizeof NAME / sizeof *NAME; k++) if (!strcmp(W[i], NAME[k])) nm = i; if (nm >= 0) snprintf(name, ncap, "%s", !strcmp(W[nm], "eggs") ? "egg" : W[nm]);
    if (say("remind me") || say("i need to") || say("i have to")) { for (int i = 1; i < N - 1; i++) if (!strcmp(W[i], "to") && !in(W[i - 1], "need have want from") && (i < a || i >= e)) { join(name, ncap, i + 1, i < a ? a : N); char *p = strrchr(name, ' '); if (p && in(p + 1, "in for after at")) *p = 0; break; } if (!name[0]) for (int i = 1; i < a; i++) if (!strcmp(W[i], "to") && in(W[i - 1], "need have")) { join(name, ncap, i + 1, a); char *p = strrchr(name, ' '); if (p && in(p + 1, "in for after at")) *p = 0; } }
    snprintf(out, cap, "start a timer for %s", len); const bool asks = say("let me know") || say("tell me") || say("remind me") || say("warn me") || say("alert me") || say("call me") || say("wake me") || say("give me") || say("i need") || say("timer") || say("ring") || say("beep") || say("buzz") || count >= 0 || say("set") || say("start") || say("i'd like") || say("ping me");
    if (!clear && !asks) return 0; return asks ? 1 : 2;  // only a length of time: could be talk in the room
}
