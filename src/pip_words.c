#include "pip_words.h"
#include "pip_more.h"
#include "pip_say.h"
#include <stdio.h>
#include <string.h>
static void clean(const char *t, char *o, int cap) {  // small letters and apostrophes, "a.m." in two letters, o'clock in two words
    char b[420]; int n = 0; for (; *t && n < (int)sizeof b - 1; t++) b[n++] = *t >= 'A' && *t <= 'Z' ? *t + 32 : (*t >= 'a' && *t <= 'z') || *t == '\'' ? *t : ' ';
    b[n] = 0; int k = 0; for (char *save, *w = strtok_r(b, " ", &save); w; w = strtok_r(NULL, " ", &save)) { const char *v = !strcmp(w, "am") ? "a m" : !strcmp(w, "pm") ? "p m" : !strcmp(w, "o'clock") ? "o clock" : w; int l = strlen(v); if (k + l + 2 > cap) break; if (k) o[k++] = ' '; memcpy(o + k, v, l); k += l; }
    o[k] = 0;
}
// Everyday ways to say it that the text step was not taught, in words that it knows.
static void known(char *t, int cap) {
    static const char *const W[][2] = {{"resume the timer", "continue the timer"}, {"resume timer", "continue the timer"}, {"resume my timer", "continue the timer"}, {"unpause the timer", "continue the timer"}, {"unpause", "continue"}, {"what's the time", "what time is it"}, {"whats the time", "what time is it"}, {"what is the time", "what time is it"}, {"what time is my alarm", "when is my alarm"}, {"stopwatch", "start stopwatch"}, {"start a break", "take a break"}, {"alarm off", "cancel the alarm"}};
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (!strcmp(t, W[i][0])) { strncpy(t, W[i][1], cap - 1); t[cap - 1] = 0; return; }
    { const int n = strlen(t); if (n > 7 && !strcmp(t + n - 7, " please")) t[n - 7] = 0; }
    char *m = strstr(t, " more "), o[420]; if (!m || m == t) return;  // "five more minutes" -> "add five minutes"
    const char *u = m + 6; if (strcmp(u, "minute") && strcmp(u, "minutes") && strcmp(u, "second") && strcmp(u, "seconds") && strcmp(u, "hour") && strcmp(u, "hours")) return;
    const bool add = !strncmp(t, "add ", 4) || !strncmp(t, "give me ", 8); const char *n = !strncmp(t, "add ", 4) ? t + 4 : add ? t + 8 : t; if (snprintf(o, sizeof o, "add %.*s %s", (int)(m - n), n, u) < cap) strcpy(t, o);
}
void pip_words_fix(const char *heard, char *text, int cap) { char b[420]; clean(heard, b, sizeof b); text[0] = 0; if (b[0]) { pip_text_repair(b, text, cap); known(text, cap); } }
bool pip_words_hint(const char *t) {  // the words so far sound like something for the clock
    static const char *const H[] = {"timer", "alarm", "stopwatch", "pomodoro", "minute", "second", "hour", "set ", "start", "stop", "pause", "resume", "continue", "cancel", "add ", "wake", "remind", "snooze", "skip", "how long", "how much", "what time", "what's the time", "count", "let me know", "tell me when", "what can", "help", "time me", "volume", "louder", "quieter"}; for (unsigned i = 0; i < sizeof H / sizeof *H; i++) if (strstr(t, H[i])) return true;
    return false;
}
static bool lone(const char *t) {  // one word alone is a scrap of talk ("two" began a timer, "alarm" cancelled one), except the words that are an order by themselves
    static const char *const W[] = {"stop", "pause", "resume", "continue", "snooze", "lap", "cancel", "reset", "restart", "skip", "repeat"}; while (*t == ' ') t++; int n = strlen(t); while (n && (t[n - 1] == ' ' || t[n - 1] == '.')) n--; if (!n || memchr(t, ' ', n)) return false;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if ((int)strlen(W[i]) == n && !strncmp(t, W[i], n)) return false;
    return true;
}
static bool early(const char *t, int hour) { return strstr(t, "morning") || (hour > 4 && hour < 12 && (strstr(t, "wake") || strstr(t, "get up") || strstr(t, "be up"))); }  // "wake me at six thirty", said in the afternoon, is not this evening
static pip_do_t plain(const pip_command_t *c) { pip_do_t d = PIP_DO(pip_intent_name(c->intent)); d.seconds = c->duration_s; d.from_s = c->from_s; d.work_s = c->work_s; d.short_s = c->short_break_s; d.long_s = c->long_break_s; d.rounds = c->rounds; d.all = PIP_COMMAND_ALL(*c); d.hour = c->hour; d.minute = c->minute; d.half = c->meridiem; d.day = PIP_COMMAND_DAY(*c); strncpy(d.name, c->name, sizeof d.name - 1); return d; }
static bool reminding;  // "my tea is getting cold nudge me in ten minutes"
void pip_words_act(pip_clock_t *k, const char *text, const pip_result_t *r) {
    if (lone(text)) return;
    if (r->outcome == PIP_CLARIFY) pip_clock_again(k, text);
    if (r->outcome == PIP_COMMAND) for (int i = 0; i < r->count; i++) { pip_do_t d = plain(&r->commands[i]); if (d.hour >= 0 && d.hour < 13 && !d.half && early(text, d.hour)) d.half = 1; if (!d.half && d.hour > 0 && d.hour < 12 && !d.day) d.guess = !strstr(text, "wake") && !strstr(text, "get up") && !strstr(text, "up at") && !strstr(text, "sleep") && !strstr(text, "morning"); if (!strcmp(d.intent, "alarm.set") && d.repeat < 0) d.repeat = strstr(text, "weekday") || strstr(text, "week day") || strstr(text, "monday through") || strstr(text, "monday to friday") ? 1 : strstr(text, "every day") || strstr(text, "everyday") || strstr(text, "daily") || strstr(text, "each day") || strstr(text, "every morning") || strstr(text, "every evening") || strstr(text, "every night") || strstr(text, "seven days a week") ? 2 : -1;
        if (reminding && !strcmp(d.intent, "timer.start") && d.seconds > 0) d.remind = true;
        if (!pip_clock_do(k, &d)) break; }
}

static bool order(const pip_result_t *r) { return r->outcome == PIP_COMMAND; }
static void none(bool on) { (void)on; }
// The one volume: "louder", "volume four", "turn the volume down", "mute". Short sentences only; "turn it down" may mean the TV, so only after the key.
static bool same(const char *t, const char *const *of) { for (; *of; of++) if (!strcmp(t, *of)) return true; return false; }
// the ear writes "volume four" as "volume for" and, with some voices, "bulume five": said right again. Only loudness() reads this, and it takes no other words
static int apart(const char *a, const char *b) { const int n = strlen(a), m = strlen(b); if (n > 12 || m > 12) return 9; int d[13][13]; for (int i = 0; i <= n; i++) for (int j = 0; j <= m; j++) { if (!i || !j) { d[i][j] = i + j; continue; } int v = d[i - 1][j - 1] + (a[i - 1] != b[j - 1]); if (d[i - 1][j] + 1 < v) v = d[i - 1][j] + 1; if (d[i][j - 1] + 1 < v) v = d[i][j - 1] + 1; d[i][j] = v; } return d[n][m]; }
static void volume_words(char *t, int cap) {
    static const char *const NOT[] = {"value", "column", "plume", "vole", "volt", "cologne", 0}, *const ALSO[] = {"bullme", "bullum", "vollem", 0}, *const LIKE[][2] = {{"for", "four"}, {"fore", "four"}, {"floor", "four"}, {"forth", "four"}, {"fourth", "four"}, {"to", "two"}, {"too", "two"}, {"won", "one"}, {"tree", "three"}, {"free", "three"}, {"fife", "five"}, {"fine", "five"}, {"fire", "five"}};
    char b[420], o[420], *save; if (strlen(t) > 60 || strstr(t, " is ")) return; snprintf(b, sizeof b, "%s", t); int k = 0, at = -1, i = 0; bool verb = false; o[0] = 0;
    for (char *w = strtok_r(b, " ", &save); w; i++) {
        char *next = strtok_r(NULL, " ", &save); if (at < 0 && strlen(w) > 3 && ((apart(w, "volume") < 3 && !same(w, NOT)) || same(w, ALSO))) { w = "volume"; at = i; } else if (at < 0) verb = true;
        else if (!next && !(verb && i == at + 1 && !strcmp(w, "to"))) for (unsigned q = 0; q < sizeof LIKE / sizeof *LIKE; q++) if (!strcmp(w, LIKE[q][0])) { w = (char *)LIKE[q][1]; break; }  // "set the volume to" is not finished
        k += snprintf(o + k, sizeof o - k, k ? " %s" : "%s", w); w = next;
    } if (at >= 0) snprintf(t, cap, "%s", o);
}
static int loudness(const char *heard, bool meant) {
    static const char *const UP[] = {"louder", "speak louder", "talk louder", "a bit louder", "a little louder", "a little bit louder", "make it louder", "be louder", "louder please", 0}, *const DOWN[] = {"quieter", "speak quieter", "talk quieter", "a bit quieter", "a little quieter", "a little bit quieter", "make it quieter", "be quieter", "softer", "you're too loud", "you are too loud", 0},
        *const UP2[] = {"speak up", "turn it up", "i can't hear you", "turn it up a bit", "turn it up a little", "talk up", "crank it up", "speak up a bit", "speak up a little", "speak up a little bit", "it's too quiet", "too quiet", "you're too quiet", 0}, *const DOWN2[] = {"turn it down", "too loud", "not so loud", "turn it down a bit", "turn it down a little", "it's too loud", "quiet down", "quiet down a bit", "lower your voice", "dial it down", "tone it down", "not so loud", "keep it down", 0}, *const OFF[] = {"mute", "mute yourself", "voice off", "answers off", "turn off your voice", "turn your voice off", 0}, *const ON[] = {"unmute", "unmute yourself", "voice on", "answers on", "turn on your voice", "turn your voice on", 0},
        *const N[] = {"one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten"}, *const BEFORE[] = {"please ", "okay ", "hey ", "can you ", "could you ", "would you ", "please "};
    char b[420], *t = b; clean(heard, b, sizeof b); for (int i = 0; i < 7; i++) if (!strncmp(t, BEFORE[i], strlen(BEFORE[i]))) t += strlen(BEFORE[i]); int n = strlen(t); if (n > 7 && !strcmp(t + n - 7, " please")) t[n -= 7] = 0; volume_words(t, sizeof b - (t - b));
    if (same(t, UP) || (meant && same(t, UP2))) return 1; if (same(t, DOWN) || (meant && same(t, DOWN2))) return -1; if (same(t, OFF)) return PIP_VOL_MUTE; if (same(t, ON)) return PIP_VOL_TALK;
    int words = 0, to = 0, by = 0; bool vol = false; char *save; for (char *w = strtok_r(t, " ", &save); w; w = strtok_r(NULL, " ", &save)) {
        words++; if (!strcmp(w, "volume")) { vol = true; continue; } static const char *const SKIP[] = {"set", "the", "your", "to", "turn", "at", "make", "level", "put", "a", "bit", "little", "notch", "it", "is", "change", "bring", "go", "way", "all", "some", "crank", "dial", "bump", "drop", "whisper", "it's", 0}, *const HIGH[] = {"up", "louder", "higher", "raise", "increase", "boost", 0}, *const LOW[] = {"down", "lower", "quieter", "decrease", "reduce", 0}, *const MOST[] = {"full", "maximum", "max", "highest", 0}, *const LEAST[] = {"minimum", "lowest", 0};
        int k = 0; while (k < 10 && strcmp(w, N[k])) k++; if (k < 10) to = k + 1; else if (same(w, HIGH)) by = 1; else if (same(w, LOW)) by = -1; else if (same(w, MOST)) to = 5; else if (same(w, LEAST)) to = 1; else if (!same(w, SKIP)) return 0;  /* another word: about something else */
    }
    return !vol || words > 7 ? 0 : to ? PIP_VOL_AT + (to > 5 ? 5 : to) : by;
}
static int loudness2(const char *heard, bool meant) {  // "speak louder i can't hear you over the fan", "it's too loud turn it down"
    int v = loudness(heard, meant); if (v || !meant) return v; char b[420], t[420]; clean(heard, b, sizeof b); if (strstr(b, " and ")) return 0; if (!pip_tidy(b, t, sizeof t)) snprintf(t, sizeof t, "%s", b); if ((v = loudness(t, true))) return v; static const char *const CUT[] = {" it's ", " i can't ", " i'm ", " because ", " so ", " the ", " turn it ", " speak ", " set volume ", " my ", " i ", 0};
    for (const char *const *l = CUT; *l; l++) for (char *p = t; (p = strstr(p, *l)); p++) { char a[420]; snprintf(a, sizeof a, "%.*s", (int)(p - t), t); if (strstr(p, " tv") || strstr(p, " music") || strstr(p, " radio")) return 0; if ((v = loudness(a, true)) || (v = loudness(p + 1, true))) return v; } return 0;
}
static bool is_help(const char *how) { return !strcmp(how, "help"); }
static bool now_runs;  // for read_one
static bool read_one(const char *t, pip_do_t *d) {  // one plain sentence, not carried out
    static pip_result_t r; static char p[300]; char name[32] = ""; { const int v = loudness(t, true); if (v) { *d = (pip_do_t)PIP_DO("volume"); d->seconds = v; return true; } if (!strcmp(t, "what time is it")) { *d = (pip_do_t)PIP_DO("clock.query_time"); return true; } } int how = pip_natural(t, true, now_runs, p, sizeof p, name, sizeof name); if (how) pip_text_understand(p, &r); else { pip_text_understand(t, &r); if (!order(&r)) { how = pip_natural(t, false, now_runs, p, sizeof p, name, sizeof name); if (how != 1) return false; pip_text_understand(p, &r); } }
    if (!order(&r) || r.count != 1) return false; *d = plain(&r.commands[0]); if (d->hour >= 0 && d->hour < 13 && !d->half && early(t, d->hour)) d->half = 1; if (!d->name[0]) snprintf(d->name, sizeof d->name, "%s", name); return true;
}
static bool rich(pip_clock_t *c, const char *text, bool meant, void (*take)(bool)) {  // pip_more: several orders, reminders, days, questions; answers too
    static pip_clock_t k; pip_do_t d[3]; take(true); k = *c; take(false); now_runs = pip_clock_runs(&k) || k.timer[k.front].on; const int n = pip_more(text, &k, meant, read_one, d, 3); if (!n) return false;
    take(true); int16_t all[24]; int m = 0; const unsigned no = c->say_no; bool ask = false;
    for (int i = 0; i < n; i++) { c->say_n = 0; if (!strcmp(d[i].intent, "volume")) { c->volume = d[i].seconds; c->did[0] = 0; continue; } const bool ok = pip_clock_do(c, &d[i]); if (!strcmp(d[i].intent, "clock.date") || !strcmp(d[i].intent, "timer.ends")) snprintf(c->did, sizeof c->did, "%s", d[i].intent); pip_say_answer(c, "rich", meant); if (m && c->say_n) m = pip_say_join(all, m); for (int q = 0; q < c->say_n && m < 24; q++) all[m++] = c->say[q]; ask |= c->fix_ask; if (!ok) break; }
    memcpy(c->say, all, sizeof all); c->say_n = m; c->say_no = no + (m > 0); take(false); return true;
}
static bool other(const char *text, pip_result_t *r) {  // the second model is sure that a different order was meant: it knows more ways of asking
    static pip_result_t p; pip_text_second_limits(.9f, .9f, .9f); pip_text_second(text, &p);
    if (!order(&p) || lone(text) || p.commands[0].intent == r->commands[0].intent || (r->commands[0].duration_s > 0 && !strncmp(pip_intent_name(p.commands[0].intent), "countup", 7))) return false;  /* counting up takes no length */
    *r = p; return true;
}
static bool holds(const char *t, const char *const *w) { for (; *w; w++) if (strstr(t, *w)) return true; return false; }
static bool nears(const char *t) {  // "is the garlic bread nearly baked", "haven't the eggs had their six minutes yet": a question about the end of something
    static const char *const ASK[] = {"is", "are", "has", "have", "was", "were", "do", "does", "did", "will", "should", "isn't", "aren't", "hasn't", "haven't", "wasn't", "weren't", "don't", "doesn't", "didn't", "won't", "shouldn't", "couldn't", "wouldn't", "can", "could", "would", "any", 0},
        *const NEAR[] = {"nearly", "almost", "close to", "getting close", "coming up", "any second", "any minute", "any moment", "about to", "about done", "about over", "about ready", "about complete", "about finished", "about up", "about time", "practically", "last legs", "tail end", "home stretch", "final stretch", "wrapping up", "wrapped up", "winding down", "wind down", "its course", "run down", "ticked away", "ending", "soon", " yet", "near the end", "end of", "to an end", "to a close", "its end", "minutes left", "time left", "much left", "long left", "halfway", 0},
        *const ORDER[] = {"set", "start", "put", "add", "give", "make", "remind", "wake", "stop", "cancel", "pause", "begin", "run", "need", "knock", "take", "bump", "tack", "shave", "drop", 0};
    if (strstr(t, "is it past") || !holds(t, NEAR)) return false; char b[420], *save; snprintf(b, sizeof b, "%s", t); int at = 0; bool ask = false; for (char *w = strtok_r(b, " ", &save); w; w = strtok_r(NULL, " ", &save), at++) { if (same(w, ORDER)) return false; const int n = strlen(w); ask |= (at < 5 || (n > 3 && !strcmp(w + n - 3, "n't") && strcmp(w, "don't") && strcmp(w, "can't"))) && same(w, ASK); } return ask;
}
static bool asks(const char *t, bool runs, bool alarm_on, pip_result_t *r) {  // after the talk key: a question about what is running never starts something new
    static const char *const LEFT[] = {"how long", "how much longer", "how much time", "how much more", "how much of", "how much rest", "how many minutes", "how many seconds", "how many more", "how close", "how far", "how deep", "how near", "how soon", "much longer", "are we nearly", "are we almost", "are we close", "are we there", "are we down to", "is it nearly", "is it almost", "nearly done", "almost done", "still a few minutes", "out of time", 0},
        *const WAS[] = {"did i ", "did we ", "did you ", "did anyone", "did anybody", "did someone", "did mom", "did dad", "do i have", "do we have", "do you have", "is my ", "is the ", "is an ", "is there", "are there", "are any", "was the ", "was an ", "was my ", "has anyone", "has anybody", "have i ", "have we ", "what time is", "what time will", "what time does", "what time are you", "when is", "when's", "when will", "when does", "when are you", "when you're", "is it on", "still on", "still set", "shouldn't there", "will it ring", 0},
        *const NOT[] = {"set a ", "set the ", "start ", "stopwatch", "what time is it", "ends at", "finish at", 0}, *const START[] = {"timer.start", "timer.add", "timer.set", "timer.subtract", 0};
    const char *was = order(r) ? pip_intent_name(r->commands[0].intent) : "", *now = 0; const bool alarm = strstr(t, "alarm") || strstr(t, "wak");
    if (alarm && alarm_on && (!*was || !strcmp(was, "alarm.set")) && holds(t, WAS)) now = "alarm.query";
    if (!alarm && runs && (!*was || holds(was, START)) && holds(t, LEFT) && !holds(t, NOT)) now = "timer.query_remaining";
    if (!now && !alarm && runs && (!*was || holds(was, START) || (!strcmp(was, "clock.query_time") && !strstr(t, "time is it") && !strstr(t, "clock") && !strstr(t, "the time"))) && nears(t)) now = "timer.query_remaining";
    if (!now) return false; for (int i = 0; i < 32; i++) if (!strcmp(pip_intent_name(i), now)) { memset(r, 0, sizeof *r); r->outcome = PIP_COMMAND; r->count = 1; r->commands[0].intent = i; return true; } return false;
}
static bool wakes(const char *t, pip_result_t *r) {  // after the talk key, no alarm set yet: a time to get up without the usual words, "hospital shift up at five p m"
    static const char *const UP[] = {"alarm", "wak", "up at", "up by", "sleep", "slept", " nap", " kip", "my eyes", "crash", "tired", "exhausted", "knackered", "shift", "nights", " bed", "beep", "chime", "alert", "tuck", "doze", "dozing", " rest", "snooz", "in till", "oversle", 0}, *const ASK[] = {"is", "are", "did", "do", "does", "was", "were", "has", "have", "will", "what", "when", "which", "why", "who", "how", "should", 0},
        *const NO[] = {"cancel", "delete", "remove", "turn off", "didn't", "never", "wasn't", "yesterday", "last night", "went off", "goes off", "used to", "woke", "anyone", "every ", "timer", 0};
    char first[24]; snprintf(first, sizeof first, "%.*s", (int)strcspn(t, " "), t); if (!holds(t, UP) || holds(t, NO) || same(first, ASK)) return false;
    if (strstr(t, "don't ") && !strstr(t, " till ") && !strstr(t, " until ") && !strstr(t, " past ") && !strstr(t, "don't forget") && !strstr(t, "don't let me")) return false; static pip_result_t p; if (!pip_text_second_time(t, &p)) return false; *r = p; return true;
}
#ifndef CHAT
#define CHAT .1f
#endif
static bool chat(const char *t, bool meant) {  // "bake the potatoes for forty five minutes": no word of an order, and the second model is sure that it is talk
    static const char *const OWN[] = {"timer", "alarm", "stopwatch", "countdown", "pomodoro", "remind", "wake me", "set ", "start ", "count ", "how long", "how much", "what time", 0};
    if (holds(t, OWN)) return false; static pip_result_t p; pip_text_second(t, &p); return pip_text_second_order() < (meant ? CHAT : .15f);
}
#ifndef CERTAIN
#define CERTAIN .98f
#endif
static bool certain(const char *t, const pip_result_t *r) {  // in the room: both models read the same timer and the second has no doubt, so there is no need to ask
    if (!strncmp(t, "i want to ", 10) || !strncmp(t, "i'm going to ", 13) || !strncmp(t, "i'm gonna ", 10) || !strncmp(t, "we ", 3) || !strncmp(t, "i have to ", 10) || !strncmp(t, "i need to ", 10)) return false;  // may be a plan told to somebody
    static pip_result_t p; pip_text_second_limits(.9f, .6f, CERTAIN); pip_text_second(t, &p); { static const char *const COUNT[] = {"time me for ", "time my ", "could you time ", "can you time ", "will you time ", "time the ", 0}; bool count = strstr(t, "countdown") != 0; for (const char *const *l = COUNT; *l; l++) count |= !strncmp(t, *l, strlen(*l)); if (count && pip_text_second_order() > .9f && r->commands[0].duration_s > 0) return true; } return order(&p) && p.count == 1 && p.commands[0].intent == r->commands[0].intent && p.commands[0].duration_s == r->commands[0].duration_s && p.commands[0].duration_s > 0;
}
static bool is(const pip_result_t *r, const char *n) { return order(r) && !strcmp(pip_intent_name(r->commands[0].intent), n); }
static const char *hear(pip_clock_t *c, const char *heard, bool meant, void (*take)(bool), pip_result_t *r, char *text, int cap) {
    if (!take) take = none; memset(r, 0, sizeof *r); r->outcome = PIP_REJECT; pip_words_fix(heard, text, cap); if (!text[0]) return "nothing";
    { const int v = c->ring ? 0 : loudness2(heard, meant); if (v) { take(true); c->volume = v; c->did[0] = 0; take(false); clean(heard, text, cap); return "volume"; } take(true); c->volume = 0; take(false); }
    static const char *const HELP[] = {"what can you do", "what can i say", "what do you do", "what can i ask", "how do you work", "how does this work", "what can i do", "help me", "show help", "i need help"}; if (!strcmp(text, "help")) return "help"; for (unsigned i = 0; i < sizeof HELP / sizeof *HELP; i++) if (strstr(text, HELP[i]) && strlen(text) < strlen(HELP[i]) + 12) return "help";
    static const char *const OTHER[] = {"alexa ", "siri ", "hey siri ", "hey google ", "okay google ", "ok google ", "google ", "cortana ", "hey alexa ", "the timer on the ", "the timer on my ", "that timer on the ", 0}; if (!c->ring) for (const char *const *l = OTHER; *l; l++) if (!strncmp(text, *l, strlen(*l))) return "talk";  /* another machine */
    char plain[300], name[32]; if (!strncmp(text, "tell ", 5) && strncmp(text, "tell me", 7) && strncmp(text, "tell us", 7) && !(meant && (strstr(text, "how many ") || strstr(text, "how long") || strstr(text, "how much ") || strstr(text, "the time")))) return "talk";  /* "tell sarah i'll be there in twenty minutes" */ take(true); c->did[0] = 0; if (!meant && !c->ring && pip_clock_runs(c) && (!strcmp(text, "never mind") || !strcmp(text, "forget it") || !strcmp(text, "that's enough"))) { take(false); return "talk"; }  /* said to somebody else */ const bool known = pip_clock_phrase(c, text), runs = pip_clock_runs(c) || c->timer[c->front].on; take(false); if (known) return "phrase"; if (!c->ring || c->ring == 2 || c->ring == 3) { if (rich(c, text, meant, take)) return "rich"; }
    int how = pip_natural(text, true, runs, plain, sizeof plain, name, sizeof name); if (how) pip_text_understand(plain, r); else {
        pip_text_understand(text, r); if (order(r) && lone(text)) { r->outcome = PIP_REJECT; return "one word"; }
        if (!order(r)) { static pip_result_t p; how = pip_natural(text, false, runs, plain, sizeof plain, name, sizeof name); if (how) { pip_text_understand(plain, &p); if (order(&p)) *r = p; else how = 0; } }
    }
    if (how && order(r) && !r->commands[0].name[0] && !strcmp(pip_intent_name(r->commands[0].intent), "timer.start")) snprintf(r->commands[0].name, sizeof r->commands[0].name, "%s", name);
    if (order(r) && other(text, r)) how = 0;
    if (order(r) && strlen(text) > 14 && chat(text, meant)) { memset(r, 0, sizeof *r); r->outcome = PIP_REJECT; return "no"; }
    if (meant && !c->ring) { take(true); const bool on = c->alarm.on; take(false); if (asks(text, runs, on, r)) how = 0; if (!on && is(r, "alarm.query") && wakes(text, r)) how = 0; }
    const bool clear = how == 2 && !meant && order(r) && certain(text, r); take(true); if (how == 2 && !meant && order(r) && !clear) { pip_do_t d = PIP_DO(pip_intent_name(r->commands[0].intent)); d.seconds = r->commands[0].duration_s; d.hour = r->commands[0].hour; d.minute = r->commands[0].minute; d.half = r->commands[0].meridiem; d.day = PIP_COMMAND_DAY(r->commands[0]); snprintf(d.name, sizeof d.name, "%s", r->commands[0].name); if (pip_clock_runs(c)) { take(false); return "talk"; } pip_clock_ask(c, &d); take(false); return "asked"; }
    pip_words_act(c, text, r); take(false); return how ? "natural" : order(r) ? "plain" : r->outcome == PIP_CLARIFY ? "unclear" : "no";
}
static bool missed(const char *how), whole(const char *t);
// Everyday ways of saying a thing, turned into the plain one before anything reads the sentence.
static bool swap(char *t, int cap, const char *from, const char *to) {  // whole words, every place
    char b[420]; bool any = false; const int n = strlen(from), m = strlen(to); for (char *p = t; (p = strstr(p, from));) { if ((p > t && p[-1] != ' ') || (p[n] && p[n] != ' ')) { p++; continue; } if ((int)strlen(t) + m - n >= cap) return any; snprintf(b, sizeof b, "%s", p + n); snprintf(p, cap - (p - t), "%s%s", to, b); p += m; any = true; }
    for (char *p; (p = strstr(t, "  "));) memmove(p, p + 1, strlen(p)); if (*t == ' ') memmove(t, t + 1, strlen(t)); const int e = strlen(t); if (e && t[e - 1] == ' ') t[e - 1] = 0; return any;
}
static const char *const DIGIT[] = {"one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve", 0};
static bool amount(const char *t) { static const char *const U[] = {" minute", " second", " hour", 0}; return holds(t, U); }
static bool more_minutes(char *t, int cap);
static bool length_at(const char *p, char *o, int cap) {  // the length of time that begins here: "a minute and a half", "forty five seconds"
    static const char *const N[] = {"a", "an", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety", "hundred", "half", "quarter", "and", "couple", "of", 0}, *const U[] = {"minute", "minutes", "second", "seconds", "hour", "hours", 0};
    char b[420], *save; snprintf(b, sizeof b, "%s", p); int k = 0, good = 0; bool unit = false; o[0] = 0;
    for (char *w = strtok_r(b, " ", &save); w; w = strtok_r(NULL, " ", &save)) { const bool u = same(w, U); if (!u && !same(w, N)) break; const int l = strlen(w); if (k + l + 2 > cap) break; if (k) o[k++] = ' '; memcpy(o + k, w, l + 1); k += l; unit |= u; if (u || (unit && (!strcmp(w, "half") || !strcmp(w, "quarter")))) good = k; } o[good] = 0; return good > 0;
}
static bool amount2(const char *t) { char o[80]; for (const char *p = t; p; p = strchr(p, ' ')) { while (*p == ' ') p++; if (length_at(p, o, sizeof o) && strcmp(o, "minutes") && strcmp(o, "seconds") && strcmp(o, "minutes and seconds") && strncmp(o, "and ", 4)) return true; } return false; }
static bool after(const char *t, const char *const *w, char *o, int cap) {  // the length right behind one of these words
    for (; *w; w++) { const char *p = strstr(t, *w); if (p && length_at(p + strlen(*w), o, cap)) return true; } return false;
}
static bool plainer(const pip_clock_t *c, char *t, int cap, bool meant) {
    char was[420], a[64], b[64]; snprintf(was, sizeof was, "%s", t); int timers = 0, one = 0; for (int i = 0; i < PIP_TIMERS; i++) if (c->timer[i].on) { timers++; one = i; }
    static const char *const WAKE[] = {"alarm", "wake", "awake", "get me up", "out of bed", "waking me", "chime", "alert", "beep at", "buzz at", 0}, *const PARTS[][2] = {{"this morning", "in the morning"}, {"this afternoon", "in the afternoon"}, {"this evening", "in the evening"}, {"monday through friday", "on weekdays"}, {"monday to friday", "on weekdays"}, {"every weekday", "on weekdays"}, {"o clock tomorrow morning", "a m tomorrow"}, {"o clock tomorrow afternoon", "p m tomorrow"}, {"o clock tomorrow evening", "p m tomorrow"}, {"o clock tomorrow night", "p m tomorrow"}, {"minutes past", "past"}, {"minute past", "past"}};
    reminding = false; swap(t, cap, "quarter of a minute", "fifteen seconds"); swap(t, cap, "a fifteen seconds", "fifteen seconds"); swap(t, cap, "the next fifteen seconds", "fifteen seconds"); swap(t, cap, "a minute and three quarters", "a minute and forty five seconds"); swap(t, cap, "just under a minute make it", ""); swap(t, cap, "just under a minute", ""); swap(t, cap, "sharp", ""); swap(t, cap, "what will the clock say", "what time will it be"); swap(t, cap, "what'll the time be", "what time will it be"); if (!strncmp(t, "make it a ", 10) && strstr(t, " timer")) { char y[200]; snprintf(y, sizeof y, "set a %s", t + 10); snprintf(t, cap, "%s", y); } swap(t, cap, "time check on the", "time left on the"); swap(t, cap, "the running timer", "the timer"); swap(t, cap, "by your clock", ""); if (!timers) { swap(t, cap, "for another", "for"); swap(t, cap, "midnight tonight", "midnight"); }
    swap(t, cap, "three quarters of an hour", "forty five minutes"); swap(t, cap, "a quarter of an hour", "fifteen minutes"); swap(t, cap, "quarter of an hour", "fifteen minutes"); swap(t, cap, "a quarter hour", "fifteen minutes"); swap(t, cap, "an hour and a quarter", "an hour and fifteen minutes"); swap(t, cap, "an hour less a quarter", "forty five minutes"); swap(t, cap, "a full hour", "one hour"); swap(t, cap, "a full minute", "one minute"); swap(t, cap, "an hour less ten minutes", "fifty minutes"); swap(t, cap, "an hour less five minutes", "fifty five minutes"); swap(t, cap, "an hour minus ten minutes", "fifty minutes"); swap(t, cap, "an hour minus five minutes", "fifty five minutes");
    if (strstr(t, "quarter")) for (int i = 0; DIGIT[i]; i++) { snprintf(a, sizeof a, "%s and a quarter hours", DIGIT[i]); snprintf(b, sizeof b, "%s hour%s and fifteen minutes", DIGIT[i], i ? "s" : ""); swap(t, cap, a, b); snprintf(a, sizeof a, "%s and three quarter hours", DIGIT[i]); snprintf(b, sizeof b, "%s hour%s and forty five minutes", DIGIT[i], i ? "s" : ""); swap(t, cap, a, b); }
    if (strstr(t, "quarter")) for (int i = 0; DIGIT[i]; i++) { snprintf(a, sizeof a, "%s and a quarter minutes", DIGIT[i]); snprintf(b, sizeof b, "%s minute%s and fifteen seconds", DIGIT[i], i ? "s" : ""); swap(t, cap, a, b); snprintf(a, sizeof a, "%s and three quarter minutes", DIGIT[i]); snprintf(b, sizeof b, "%s minute%s and forty five seconds", DIGIT[i], i ? "s" : ""); swap(t, cap, a, b); }
    { static const char *const SAY[] = {"tell me in ", "nudge me in ", "ping me in ", "buzz me in ", "poke me in ", "prod me in ", "give me a shout in ", "give me a nudge in ", 0}; for (const char *const *l = SAY; *l; l++) { const char *p = strstr(t, *l), *q = p ? strstr(p, " to ") : 0; if (!q) continue; char x[24]; snprintf(x, sizeof x, "%.*s", (int)strlen(*l) - 1, *l); swap(t, cap, x, "remind me in"); break; }
      const char *p = strstr(t, "remind me in "); if (p && !amount(p)) for (int i = 0; DIGIT[i]; i++) { snprintf(a, sizeof a, "remind me in %s to", DIGIT[i]); snprintf(b, sizeof b, "remind me in %s minutes to", DIGIT[i]); swap(t, cap, a, b); } }
    swap(t, cap, "a wake up call", "an alarm"); swap(t, cap, "my wake up call", "my alarm"); swap(t, cap, "that wake up call", "the alarm");
    if (holds(t, WAKE)) {
        if (strstr(t, "three quarters past")) for (int i = 0; DIGIT[i]; i++) { snprintf(a, sizeof a, "three quarters past %s", DIGIT[i]); snprintf(b, sizeof b, "%s forty five", DIGIT[i]); swap(t, cap, a, b); }
        if (strstr(t, " hundred hours")) for (int i = 0; DIGIT[i]; i++) { snprintf(a, sizeof a, "%s hundred hours", DIGIT[i]); snprintf(b, sizeof b, "%s %s m", DIGIT[i], i < 11 ? "a" : "p"); swap(t, cap, a, b); }
        for (unsigned i = 0; i < sizeof PARTS / sizeof *PARTS; i++) swap(t, cap, PARTS[i][0], PARTS[i][1]);
        for (int i = 0; DIGIT[i]; i++) { snprintf(a, sizeof a, "half %s", DIGIT[i]); snprintf(b, sizeof b, "half past %s", DIGIT[i]); swap(t, cap, a, b); snprintf(a, sizeof a, "minutes to %s", DIGIT[i]); snprintf(b, sizeof b, "to %s", DIGIT[i]); swap(t, cap, a, b); }
        swap(t, cap, "twelve o clock tonight", "twelve a m"); swap(t, cap, "o clock tonight", "p m"); swap(t, cap, "o clock in the", "in the"); swap(t, cap, "o clock every", "every"); { static const char *const DAILY[][2] = {{" every morning", " a m every day"}, {" in the morning every day", " a m every day"}, {" every afternoon", " p m every day"}, {" in the afternoon every day", " p m every day"}, {" every evening", " p m every day"}, {" in the evening every day", " p m every day"}, {" every night", " p m every day"}};  // only when it closes the sentence
            for (unsigned i = 0; i < sizeof DAILY / sizeof *DAILY; i++) { const int n = strlen(t), m = strlen(DAILY[i][0]); if (n > m && !strcmp(t + n - m, DAILY[i][0])) snprintf(t + n - m, cap - (n - m), "%s", DAILY[i][1]); } } swap(t, cap, "five and twenty past", "twenty five past"); swap(t, cap, "five and twenty to", "twenty five to"); swap(t, cap, "make sure i'm awake by", "wake me at"); swap(t, cap, "make sure i'm awake at", "wake me at"); swap(t, cap, "make sure i'm up by", "wake me at"); swap(t, cap, "make sure i'm up at", "wake me at"); swap(t, cap, "every single day", "every day"); swap(t, cap, "midnight thirty", "twelve thirty a m"); swap(t, cap, "noon today", "noon"); swap(t, cap, "past noon", "past twelve p m"); swap(t, cap, "p m today", "p m"); swap(t, cap, "a m today", "a m"); swap(t, cap, "past midnight tonight", "past twelve a m"); swap(t, cap, "past midnight", "past twelve a m"); swap(t, cap, "to twelve tonight", "to twelve a m"); swap(t, cap, "to twelve in the morning", "to twelve p m"); swap(t, cap, "past twelve tonight", "past twelve a m"); swap(t, cap, "twelve thirty tonight", "twelve thirty a m"); swap(t, cap, "twelve fifteen tonight", "twelve fifteen a m");
    }
    { char *p = strstr(t, "what time is it"); if (p && p > t && strlen(p) < 24 && !strstr(p, " in ") && !strstr(t, " and ")) memmove(t, p, strlen(p) + 1); }
    if (strstr(t, "what time") && (strstr(t, "asked you to wake") || strstr(t, "told you to wake") || strstr(t, "you wake me") || strstr(t, "you waking me") || strstr(t, "you'll wake me"))) snprintf(t, cap, "what time is my alarm");
    if (!strncmp(t, "set", 3) || !strncmp(t, "start", 5) || strstr(t, "timer")) { static const char *const CALL[] = {" and name it ", " and call it ", " and label it ", " name it ", " call it ", " called ", " named ", 0}; for (const char *const *l = CALL; *l; l++) if (strstr(t, *l) && amount(t)) { char x[32]; snprintf(x, sizeof x, "%.*s", (int)strlen(*l) - 2, *l + 1); swap(t, cap, x, "for"); break; } }
    static const char *const ME[] = {" nudge me in ", " ping me in ", " remind me in ", " give me a nudge in ", 0}; for (const char *const *l = ME; *l; l++) { char *p = strstr(t, *l); if (p && !strstr(t, "can you") && !strstr(t, "could you") && !strstr(t, "please") && !strstr(t, "will you")) { memmove(t, p + 1, strlen(p)); reminding = !strstr(t, " to ") && !strstr(t, " about "); break; } }
    { static const char *const NOW[] = {"tell me the time", "want the time", "need the time", "need the time now", "want the time now", "what's the time", "what's the time now", "what is the time", "what is the time now", 0}; const int n = strlen(t); for (const char *const *l = NOW; *l; l++) { const int m = strlen(*l); if (n > m && !strstr(t, " and ") && !strstr(t, " also ") && t[n - m - 1] == ' ' && !strcmp(t + n - m, *l)) { snprintf(t, cap, "what time is it"); break; } } }
    if (!strcmp(t, "time please") || (!timers && !c->pomo.on && !c->watch.on && (strstr(t, "doing for time") || strstr(t, "sitting for time") || strstr(t, "are we on the clock") || strstr(t, "are we on time")))) snprintf(t, cap, "what time is it");
    static const char *const OFF[] = {"call off the", "call off my", "take off whatever alarm", "take the alarm off", "take off the alarm", "consider the alarm cancelled", "alarm is switched off", "alarm switched off", "alarm can go now", "alarm doesn't go off", "alarm doesn't ring", "alarm won't go off", "alarm not to ring", "no alarm today", "no alarm tomorrow", "no alarm needed", "don't want any alarm", "don't want an alarm", "don't want the alarm", "don't want that thing ringing", "alarm cancelled", 0}; if (c->alarm.on && holds(t, OFF) && (strstr(t, "alarm") || strstr(t, "ringing")) && !strstr(t, "timer")) snprintf(t, cap, "cancel the alarm");
    if (c->alarm.on && strstr(t, "don't wake me") && !strstr(t, " at ") && !strstr(t, " till ") && !strstr(t, " until ") && !strstr(t, " before ") && !strstr(t, " in ")) snprintf(t, cap, "cancel the alarm");
    if (c->alarm.on && !strstr(t, "set ") && (strstr(t, "minute on my alarm") || strstr(t, "time on my alarm") || strstr(t, "time are you getting me up") || strstr(t, "time will you get me up") || strstr(t, "time do you get me up"))) snprintf(t, cap, "what time is my alarm");
    { static const char *const GO[] = {"go on then ", "right then ", "okay then ", "go on ", 0}; for (const char *const *l = GO; *l; l++) if (!strncmp(t, *l, strlen(*l))) { memmove(t, t + strlen(*l), strlen(t) - strlen(*l) + 1); break; } }
    { static const char *const PUT[] = {" put on a ", " set a ", " start a ", " put a ", 0}; for (const char *const *l = PUT; *l; l++) { char *p = strstr(t, *l); if (p && (strstr(p, " timer for ") || (strlen(p) > 13 && (!strcmp(p + strlen(p) - 6, " timer") || !strcmp(p + strlen(p) - 13, " timer please")))) && amount(p) && !strstr(t, "don't ") && !strstr(t, " not ") && !strstr(t, "alarm") && !strstr(t, "said") && !strstr(t, "told") && !strstr(t, "asked") && !strstr(t, "says")) { memmove(t, p + 1, strlen(p)); break; } } }
    { static const char *const WHEN[] = {" set an alarm for ", " set my alarm for ", " set the alarm for ", " put an alarm on for ", " set an alarm at ", 0}; for (const char *const *l = WHEN; *l; l++) { char *p = strstr(t, *l); if (p && p - t > 5 && strncmp(p - 3, " to", 3) && !strstr(t, "don't ") && !strstr(t, " not ") && !strstr(t, "said") && !strstr(t, "told") && !strstr(t, "says") && !strstr(t, " i ") && !strstr(t, "you") && !strstr(t, " and ")) { memmove(t, p + 1, strlen(p)); break; } } }
    if (c->alarm.on && (strstr(t, "don't need waking") || strstr(t, "don't need to be woken") || strstr(t, "don't need to get up"))) snprintf(t, cap, "cancel the alarm");
    if (!strncmp(t, "could you put the ", 18) || !strncmp(t, "can you put the ", 16)) { const char *p = strstr(t, "put the"); if (strstr(p, " on a ") && strstr(p, "timer")) memmove(t, p, strlen(p) + 1); }
    { static const char *const ALOUD[] = {"read me the time", "read out the time", "give me the proper time", "give us the proper time", "give me the time of day", 0}; if (holds(t, ALOUD) && !strstr(t, "remaining") && !strstr(t, "time left") && !strstr(t, "timer") && !strstr(t, "countdown") && !strstr(t, " and ")) snprintf(t, cap, "what time is it"); }
    if (meant && !timers && !strncmp(t, "put ", 4)) { char *p = strstr(t, " on a "); char *q = p ? strstr(p, " timer") : 0; if (q && amount(p) && q - p < 40 && p - t < 40 && p - t > 5) { char x[200]; snprintf(x, sizeof x, "set a %.*s timer for %.*s", (int)(q - p - 6), p + 6, (int)(p - t - 4), t + 4); snprintf(t, cap, "%s", x); } }
    if (meant && !timers) { const int n = strlen(t); char *p = n > 6 && !strcmp(t + n - 6, " timer") ? strstr(t, " with a ") : 0; if (p && amount(p) && !strstr(t, "don't") && !strstr(t, "said") && !strstr(t, "alarm")) { char x[200]; snprintf(x, sizeof x, "set %s", p + 6); snprintf(t, cap, "%s", x); } }
    if (timers) { char x0[80]; { static const char *const NEED[] = {"needs an extra ", "need an extra ", "needs another ", "need another ", " an extra ", 0}; if (!strstr(t, "timer for") && !strstr(t, "only need another") && after(t, NEED, x0, sizeof x0)) snprintf(t, cap, "add %s%s", !strncmp(x0, "minute", 6) ? "a " : !strncmp(x0, "hour", 4) ? "an " : "", x0); }
        static const char *const ABOUT[] = {"add ", "take ", "restart", "remaining", " left", "finish", "pause", "clear", "knock", "back to", "hold ", "cancel", "stop", "resume", "unpause", "long to go", "back on", "down to", "how long", "another", 0};
        const char *n = c->timer[one].name; if (timers == 1 && n[0] && holds(t, ABOUT)) { static const char *const THE[] = {"the ", "that ", "my ", "this ", ""}; for (int i = 0; i < 5; i++) { snprintf(a, sizeof a, "%s%.24s timer", THE[i], n); swap(t, cap, a, "the timer"); } for (int i = 0; i < 5; i++) { static const char *const TO[] = {"to ", "on ", "off ", "for ", "restart ", "hold ", "pause ", "stop ", "cancel ", "resume "}; for (int k = 0; k < 10; k++) { snprintf(a, sizeof a, "%s%s%.24s", TO[k], THE[i], n); snprintf(b, sizeof b, "%sthe timer", TO[k]); swap(t, cap, a, b); } } }
        swap(t, cap, "the countdown", "the timer"); swap(t, cap, "that countdown", "the timer"); swap(t, cap, "this timer", "the timer"); if (timers == 1 && n[0]) { static const char *const THE[] = {"the ", "that ", "my ", ""}; for (int i = 0; i < 4; i++) { snprintf(a, sizeof a, "%s%.24s countdown", THE[i], n); swap(t, cap, a, "the timer"); if (strstr(t, "change") || strstr(t, "run for")) { snprintf(a, sizeof a, "%s%.24s timer", THE[i], n); swap(t, cap, a, "the timer"); } } }
        if (meant && !c->alarm.on && strlen(t) < 60 && (strstr(t, "turn that off") || strstr(t, "switch that off") || strstr(t, "shut that off")) && !strstr(t, "don't") && !strstr(t, " tv") && !strstr(t, "oven")) snprintf(t, cap, "cancel the timer");
        swap(t, cap, "tack", "add"); if (strstr(t, " add ") && strstr(t, " more ")) { char *p = strstr(t, " add "); memmove(t, p + 1, strlen(p)); }
        if (strstr(t, "from now") && strstr(t, " more ")) swap(t, cap, "more", "");
        const bool fresh = strstr(t, "new ") || strstr(t, "second timer") || strstr(t, "another timer") || strstr(t, "alarm") || strstr(t, "stopwatch") || strstr(t, "remind"); char x[80];
        static const char *const MORE[] = {"another ", 0}, *const BY[] = {"timer by ", "left by ", "time by ", "it by ", 0}, *const TO[] = {"leave just ", "leave only ", "leave exactly ", "like just ", "like only ", "just want ", "only want ", "only need ", "just need ", "run for exactly ", "run for just ", "run for only ", "timer to exactly ", "timer to just ", "timer read ", "timer down to ", "timer up to ", "make it another ", "make it just ", "make it only ", "the timer exactly ", " exactly ", 0};
        if (!fresh && !strstr(t, "how ") && !strstr(t, "from now") && !strstr(t, "only need another") && !strstr(t, "remaining time to") && !strstr(t, "what's left to") && !strstr(t, "time left to") && after(t, MORE, x, sizeof x) && (!strncmp(t, "give", 4) || strstr(t, " you give the ") || strstr(t, " you give it ") || strstr(t, "add another") || !strncmp(t, "another", 7) || strstr(t, "on top") || strstr(t, "the timer") || strstr(t, " so another"))) snprintf(t, cap, "add %s%s", !strncmp(x, "minute", 6) || !strncmp(x, "second", 6) ? "a " : !strncmp(x, "hour", 4) ? "an " : "", x);
        else if (!fresh && after(t, BY, x, sizeof x) && holds(t, (const char *const[]){"cut ", "reduce", "shorten", "lower", "trim", "drop", 0})) snprintf(t, cap, "take %s off the timer", x);
        else if (!fresh && after(t, BY, x, sizeof x) && holds(t, (const char *const[]){"extend", "increase", "lengthen", "raise", "bump", "stretch", 0})) snprintf(t, cap, "add %s", x);
        else if (!fresh && after(t, TO, x, sizeof x) && (strstr(t, " on ") || strstr(t, " left") || strstr(t, "from now") || strstr(t, "the timer"))) snprintf(t, cap, "change the timer to %s", x);
        else if (!fresh && strstr(t, " more ") && (strstr(t, " in all") || strstr(t, " in total") || strstr(t, "altogether"))) { static const char *const N[] = {"need ", "need only ", "only need ", "want ", 0}; char y[120]; snprintf(y, sizeof y, "%s", t); swap(y, sizeof y, "more", ""); if (after(y, N, x, sizeof x)) snprintf(t, cap, "change the timer to %s", x); }
        else if (!fresh && (strstr(t, " back on the timer") || strstr(t, " back onto the timer") || strstr(t, " back on it"))) { static const char *const N[] = {"put ", "stick ", "pop ", 0}; if (after(t, N, x, sizeof x)) snprintf(t, cap, "add %s", x); }
        if (strstr(t, "timer") && (((!strncmp(t, "hold ", 5) || strstr(t, " hold ")) && holds(t, (const char *const[]){" a minute", " a second", " a moment", " a sec", " there", " a bit", 0})) || (strstr(t, "stop") && holds(t, (const char *const[]){"just for now", "for now", "resume it later", "carry on later", "for a moment", "for a minute", 0})))) snprintf(t, cap, "pause the timer");
        if (!strstr(t, "alarm") && strstr(t, "how soon")) snprintf(t, cap, "how much time is left");
        if (!strstr(t, "alarm") && strstr(t, "what time") && holds(t, (const char *const[]){"will it be when", "hits zero", "hit zero", "runs out", "due to ring", "due to go", "due to end", "due to finish", "clock say", "will the timer be done", "time on the clock will", 0})) snprintf(t, cap, "what time will the timer be done");
        if (!strstr(t, "alarm") && (strstr(t, "got left") || strstr(t, "still got time") || strstr(t, "still have time") || (!amount2(t) && (strstr(t, "seconds remaining") || strstr(t, "minutes remaining"))) || ((strstr(t, "is there longer than") || strstr(t, "is there more than") || strstr(t, "is there less than")) && (strstr(t, "to go") || strstr(t, " left"))))) snprintf(t, cap, "how much time is left");
        static const char *const OVER[] = {"from the beginning", "from the start", "from the top", "back to the full", "from the full", "start it over", "start over", "start the timer over", "start of the timer", "all over again", "run it again", "start it again", "full ten minutes again", "whole ten minutes again", "full time again", "whole thing again", "over again", "fresh start", "with the full", "the original", "ten minutes over", 0}; if (holds(t, OVER) && !strstr(t, "alarm") && !strstr(t, "stopwatch") && strlen(t) < 80 && (strstr(t, "start") || strstr(t, "back") || strstr(t, "run") || strstr(t, "timer") || strstr(t, "again"))) snprintf(t, cap, "restart the timer");
        static const char *const END[] = {"finish time", "finishing time", "time of day the timer", "time of day my timer", "time of day my countdown", "what hour does this", "what hour will", "that thing gonna beep", "that thing going to beep", "end time", "what time of day", 0}; if (holds(t, END) && !strstr(t, "alarm")) snprintf(t, cap, "what time will the timer be done");
        static const char *const READ[] = {"time remaining", "remaining time", "timer reading", "countdown showing", "timer showing", "countdown in seconds", "timer in seconds", "timer at in minutes", "minutes and seconds left", "timer say", "countdown say", 0}; if (holds(t, READ) && !amount2(t) && !strstr(t, "half") && !strstr(t, "double")) snprintf(t, cap, "how much time is left");
        static const char *const REST[] = {"time left to ", "what's left to ", "time remaining to ", "remaining time to ", "time that's left to ", 0}; for (const char *const *l = REST; *l; l++) { char *p = strstr(t, *l); if (p && amount(p)) { char x[200]; p += strlen(*l); if (!strncmp(p, "an even ", 8)) p += 8; if (!strncmp(p, "exactly ", 8)) p += 8; snprintf(x, sizeof x, "change the timer to %s", p); snprintf(t, cap, "%s", x); break; } }
        if (!strstr(t, "how ") && !strstr(t, "stopwatch")) more_minutes(t, cap);
        static const char *const UP[] = {"go up by ", "up by ", "little longer say ", "bit longer say ", "bit more say ", "little more say ", 0}; for (const char *const *l = UP; *l; l++) { char *p = strstr(t, *l); if (p && amount(p) && !strstr(t, "alarm")) { char x[200]; snprintf(x, sizeof x, "add %s", p + strlen(*l)); snprintf(t, cap, "%s", x); break; } }
        if ((!strncmp(t, "i want only ", 12) || !strncmp(t, "i only want ", 12)) && strstr(t, " left") && amount(t)) { char x[200]; snprintf(x, sizeof x, "change the timer to %.*s", (int)(strstr(t, " left") - t - 12), t + 12); snprintf(t, cap, "%s", x); }
        if (!strcmp(t, "begin again") || !strcmp(t, "begin again please") || !strcmp(t, "start again") || !strcmp(t, "start again please")) snprintf(t, cap, "restart the timer");
        static const char *const LAST[] = {" stop the timer", " cancel the timer", " pause the timer", " restart the timer", 0}, *const BEFORE[] = {"to", "not", "don't", "can't", "didn't", "i", "you", "we", "he", "she", "they", "and", "or", "will", "would", "could", "can", "did", "never", "without", "please", 0};
        for (const char *const *l = LAST; *l; l++) { const int n = strlen(t), m = strlen(*l); if (n > m && !strcmp(t + n - m, *l)) { char x[24]; int e = n - m, k = e; while (k > 0 && t[k - 1] != ' ') k--; snprintf(x, sizeof x, "%.*s", e - k, t + k); if (!same(x, BEFORE)) memmove(t, t + e + 1, m); } }
        { char *p = strstr(t, "leave "); const int n = strlen(t); if (p && amount(p) && n > 6 && !strcmp(t + n - 6, " on it")) { char x[200]; snprintf(x, sizeof x, "change the timer to %.*s", (int)(t + n - 6 - p - 6), p + 6); snprintf(t, cap, "%s", x); } }
        { static const char *const ABOUT2[] = {"under ", "less than ", "more than ", "only a couple of ", "only a few ", "just a few ", 0}; const char *p = strstr(t, " left"); if (p && amount(t) && strlen(t) < 70) for (const char *const *l = ABOUT2; *l; l++) if (!strncmp(t, *l, strlen(*l))) { snprintf(t, cap, "how much time is left"); break; } }
        if (strstr(t, "stop counting")) snprintf(t, cap, strstr(t, "moment") || strstr(t, "minute") || strstr(t, "second") || strstr(t, " sec") ? "pause the timer" : "cancel the timer");
        { char *p = strstr(t, " knock "); if (p && amount(p) && strstr(p, " off")) memmove(t, p + 1, strlen(p)); }
        { char *p = strstr(t, " add "); if (p && amount(p) && !strstr(t, "timer for") && !strstr(p, "stopwatch")) memmove(t, p + 1, strlen(p)); }
    }
    return strcmp(was, t) != 0;
}
static bool more_minutes(char *t, int cap) {  // "put five more minutes on", "i need five minutes more", "two extra minutes": in words that every reader knows
    static const char *const HEAD[] = {"add ", "put ", "give me ", "give it ", "give us ", "i need ", "i want ", "i'll need ", "we need ", "let me have ", "let's have ", "throw ", "stick ", "can i have ", "can i get ", "could i have ", "can we have ", "could we put ", "can we put ", "can you put ", "could you put ", "i'm going to need ", "we're going to need ", "i'm gonna need ", "we'll need ", "i might need ", "can you give ", "could you give ", "i'd like ", "chuck ", "make it ", "please ", "just ", 0},
        *const N[] = {"one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve", "fifteen", "twenty", "thirty", "forty", "fifty", "ninety", "sixty", 0}, *const U[] = {"minute", "minutes", "second", "seconds", "hour", "hours", 0};
    bool head = false; for (const char *const *h = HEAD; *h; h++) head |= !strncmp(t, *h, strlen(*h)); char b[420], *w[40], *save; snprintf(b, sizeof b, "%s", t); int n = 0; for (char *q = strtok_r(b, " ", &save); q && n < 40; q = strtok_r(NULL, " ", &save)) w[n++] = q;
    for (int i = 0; i < n; i++) if (!strcmp(w[i], "more") || !strcmp(w[i], "extra")) {
        int from, unit; if (i > 0 && i + 1 < n && same(w[i - 1], N) && same(w[i + 1], U)) { from = i - 1; unit = i + 1; } else if (i > 1 && same(w[i - 1], U) && same(w[i - 2], N)) { from = i - 2; unit = i - 1; } else continue;
        if (!head && from > 0) return false; char num[40]; snprintf(num, sizeof num, "%s%s%s", from > 0 && same(w[from - 1], N) ? w[from - 1] : "", from > 0 && same(w[from - 1], N) ? " " : "", w[from]); char u[12]; snprintf(u, sizeof u, "%s", w[unit]); snprintf(t, cap, "add %s %s", num, u); return true;
    } return false;
}
static bool half_or_double(const pip_clock_t *c, const char *t, int *seconds) {  // "cut the remaining time in half"
    const pip_count_t *k = &c->timer[c->front]; if (!k->on || (!strstr(t, "time") && !strstr(t, "what's left") && !strstr(t, "countdown"))) return false; const int left = ((k->running ? k->at - c->now : k->left) + 500) / 1000;
    if (strstr(t, "halve ") || ((strstr(t, "cut ") || strstr(t, "slice ") || strstr(t, "chop ")) && strstr(t, "in half"))) *seconds = left / 2; else if (!strncmp(t, "double ", 7) || strstr(t, " double the ") || strstr(t, " double what") || strstr(t, "twice as long")) *seconds = left * 2; else return false; return *seconds > 0;
}
#ifndef SURELY
#define SURELY .6f
#endif
#ifndef ASKED
#define ASKED .6f
#endif
#ifndef ROOM
#define ROOM .95f
#endif
static bool there(const pip_clock_t *c, const char *n) {  // is there something this order can be about
    bool timer = c->pomo.on; for (int i = 0; i < PIP_TIMERS; i++) timer |= c->timer[i].on;
    if (!strcmp(n, "alarm.set") || !strcmp(n, "timer.start") || !strncmp(n, "clock.", 6) || !strcmp(n, "stopwatch.start") || !strcmp(n, "countup.start")) return true;
    return !strncmp(n, "timer.", 6) ? timer : !strncmp(n, "alarm.", 6) ? c->alarm.on : !strncmp(n, "stopwatch.", 10) ? c->watch.on : !strncmp(n, "pomodoro.", 9) ? c->pomo.on : false;
}
static uint32_t senseless(const pip_clock_t *c, const char *t) {  // orders for something that is not there and that nobody named
    const bool watch = c->watch.on || strstr(t, "watch"), pomo = c->pomo.on || strstr(t, "pomodoro") || strstr(t, "focus") || strstr(t, "session") || strstr(t, "work"), nap = c->ring || c->alarm.on || strstr(t, "snooze"); uint32_t no = 0;
    for (int i = 0; i < 32; i++) { const char *n = pip_intent_name(i); if ((!watch && !strncmp(n, "stopwatch.", 10) && strcmp(n, "stopwatch.start")) || (!pomo && !strncmp(n, "pomodoro.", 9) && strcmp(n, "pomodoro.start")) || (!nap && !strcmp(n, "alarm.snooze"))) no |= 1u << i; } return no;
}
#ifndef TOLD
#define TOLD .7f
#endif
#ifndef BIDDEN
#define BIDDEN .3f
#endif
static bool addressed(const pip_clock_t *c, const char *t) {  // in the room: names a clock thing, or asks how long while something runs, and the second model has no doubt that it is an order
    static const char *const THING[] = {" timer", " alarm", "stopwatch", "countdown", "time me for", "wake me", "need waking", "to be woken", "have me up", 0}, *const LONG[] = {"how long", "how much time", "how much longer", "how many minutes", "how many more minutes", "how many seconds", "what's left", 0}, *const CLOCK[] = {"the time please", "what's the time", "what time is it", "time of day", 0}, *const NO[] = {"said", "told", "asked", "didn't", "yesterday", "his", "her", "their", "your", "phone", "he", "she", "they", "don't", "never", "he's", "she's", 0},
        *const VERB[] = {"set ", "start ", "put ", "give ", "wake me", "cancel ", "pause ", "make ", "run ", "have me up", "i need ", "i'll need ", "i'd like ", "i'll take ", "could you ", "can you ", "please ", "have an alarm", 0};
    if (c->ring) return false; { char b[420], *save; snprintf(b, sizeof b, "%s", t); for (char *w = strtok_r(b, " ", &save); w; w = strtok_r(NULL, " ", &save)) if (same(w, NO) && !strstr(t, "don't need")) return false; }
    bool verb = false; for (const char *const *l = VERB; *l; l++) verb |= !strncmp(t, *l, strlen(*l)); bool runs = false; for (int i = 0; i < PIP_TIMERS; i++) runs |= c->timer[i].on;
    if (!holds(t, THING) && !(runs && holds(t, LONG)) && !holds(t, CLOCK)) return false; static pip_result_t p; pip_text_second_lean(0.f); pip_text_second(t, &p); return pip_text_second_order() > (verb ? BIDDEN : TOLD);
}
static const char *hear3(pip_clock_t *c, const char *heard, bool meant, void (*take)(bool), pip_result_t *r, char *text, int cap) {  // as said, then tidied up, then from where the order begins
    static char easy[420]; clean(heard, easy, sizeof easy); if (take) take(true); static pip_clock_t now; now = *c; if (take) take(false); if (plainer(&now, easy, sizeof easy, meant)) heard = easy;
    if (meant && !now.ring) {  // "pause that and turn the volume down a notch": the volume after the rest
        char *p = 0; for (char *q = easy; (q = strstr(q, " and ")); q++) p = q; static const char *const QUIET[] = {"turn yourself down", "turn yourself down a notch", "turn yourself down a bit", "put the volume down a notch", "make it a bit quieter", 0}, *const LOUD[] = {"turn yourself up", "turn yourself up a notch", "turn yourself up a bit", "bring the volume up", "make it a bit louder", 0};
        int v = p ? loudness(p + 5, true) : 0; if (p && !v) v = same(p + 5, QUIET) ? -1 : same(p + 5, LOUD) ? 1 : 0;
        if (v && p - easy > 5) { static char head[420]; snprintf(head, sizeof head, "%.*s", (int)(p - easy), easy); const char *h = hear3(c, head, meant, take, r, text, cap); if (!missed(h) && strcmp(h, "volume")) { if (take) take(true); c->volume = v; if (take) take(false); return h; } }
    }
    int half; if (!now.ring && half_or_double(&now, easy, &half)) { memset(r, 0, sizeof *r); r->outcome = PIP_COMMAND; r->count = 1; for (int i = 0; i < 32; i++) if (!strcmp(pip_intent_name(i), "timer.set")) r->commands[0].intent = i; r->commands[0].duration_s = half; r->commands[0].hour = r->commands[0].minute = -1; if (take) take(true); pip_words_act(c, easy, r); if (take) take(false); snprintf(text, cap, "%s", easy); return "plain"; }
    const char *how = hear(c, heard, meant, take, r, text, cap); if (!missed(how)) return how; const char *first = how; static pip_result_t r2; char b[420], t[420], o[420], x[420]; const pip_result_t r1 = *r; clean(heard, b, sizeof b); static const char *const NOT[] = {"not", "don't", "never", "didn't", "doesn't", "wouldn't", "shouldn't", "without", "can't", "won't", 0}; { char q[420]; snprintf(q, sizeof q, "%s", b); char *save; bool no = false; int at = 0; bool after = false, who = false; const char *was = ""; static const char *const WHO[] = {"i", "we", "they", "it", 0}, *const DO[] = {"set", "start", "pause", "stop", "cancel", "add", "resume", "put", "make", "turn", "delete", "use", "run", "need", "want", "touch", "change", "restart", "begin", "ring", "remind", 0};
        for (char *w = strtok_r(q, " ", &save); w && at < 5; w = strtok_r(NULL, " ", &save), at++) { if (!meant) no |= at < 4 && same(w, NOT); else no |= after && same(w, DO) && !((!strcmp(w, "need") || !strcmp(w, "want")) && strstr(b, "alarm")) && !(who && strstr(b, " so ")); if ((after = same(w, NOT))) who = same(was, WHO); was = w; }  /* "i don't want it burnt so ..." goes on with an order */ if (no) return first; }  /* "do not set a timer": no second guess */
    bool tidy = pip_tidy(b, t, sizeof t); if (!meant && tidy && (!whole(t) || lone(t))) tidy = false;  /* in the room only a clear order */
    if (tidy) { how = hear(c, t, meant, take, &r2, x, sizeof x); if (!missed(how) && strcmp(how, "nothing")) { *r = r2; snprintf(text, cap, "%s", x); return how; } }
    if (pip_from_order(tidy ? t : b, meant, o, sizeof o)) { how = hear(c, o, meant, take, &r2, x, sizeof x); if (!missed(how) && strcmp(how, "nothing")) { *r = r2; snprintf(text, cap, "%s", x); return how; } }
    if (meant && pip_cut_tail(tidy ? t : b, o, sizeof o)) { how = hear(c, o, meant, take, &r2, x, sizeof x); if (!missed(how) && strcmp(how, "nothing")) { *r = r2; snprintf(text, cap, "%s", x); return how; } }
    if (strcmp(first, "one word")) {  // no order found: the second model has the last word. In the room, without a word that belongs to an order, it must be almost certain
        static pip_result_t p; pip_words_fix(heard, x, sizeof x); if (meant) { pip_text_second_limits(.4f, .3f, .4f); pip_text_second_lean(1.f); take(true); pip_text_second_never(senseless(c, x)); take(false); } else if (whole(b)) pip_text_second_limits(.8f, .8f, .9f); else pip_text_second_limits(.8f, .6f, ROOM);  /* after the talk key a sentence is an order, in the room it must be surer */
        pip_text_second(x, &p); if (meant && order(&p) && pip_text_second_order() < SURELY) { static const char *const HARM[] = {"timer.stop", "timer.pause", "timer.reset", "timer.restart", "alarm.cancel", "pomodoro.start", 0}; if (same(pip_intent_name(p.commands[0].intent), HARM)) p.outcome = PIP_REJECT; }  /* what ends something needs more certainty */
        if (meant && order(&p) && pip_text_second_order() < ASKED && strstr(pip_intent_name(p.commands[0].intent), "query")) p.outcome = PIP_REJECT;
        pip_text_second_lean(0.f); pip_text_second_never(0); static const char *const UNIT[] = {"minute", "hour", "second", "timer", "countdown", 0}; bool unit = false; for (const char *const *u = UNIT; *u; u++) unit |= strstr(x, *u) != 0;
        take(true); const bool on = c->alarm.on; take(false); if (meant && !on && (!order(&p) || is(&p, "alarm.query") || is(&p, "alarm.cancel") || (is(&p, "alarm.set") && !p.commands[0].meridiem))) wakes(x, &p);
        if (!meant && !whole(b) && order(&p)) { take(true); if (!there(c, pip_intent_name(p.commands[0].intent))) p.outcome = PIP_REJECT; take(false); }
        if (order(&p) && !lone(x) && !(strstr(x, "alarm") && strstr(x, "timer")) /* two orders: never do only one of them */ && (unit || strcmp(pip_intent_name(p.commands[0].intent), "timer.start"))) { take(true); pip_words_act(c, x, &p); take(false); *r = p; snprintf(text, cap, "%s", x); return "second"; }
    }
    if (!meant && addressed(&now, easy)) return hear3(c, heard, true, take, r, text, cap);
    *r = r1; return first;
}
static bool missed(const char *how) { return !strcmp(how, "no") || !strcmp(how, "unclear") || !strcmp(how, "one word"); }
static bool whole(const char *t) { static const char *const W[] = {"timer", "alarm", "set ", "start", "stop", "cancel", "pause", "wake", "remind", "count"}; for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (strstr(t, W[i])) return true; return false; }  // begins an order of its own
static bool begun(const char *t) {  // an order that only lacks its time: "set an alarm for", "remind me to call mom"
    static const char *const HEAD[] = {"set a timer", "set an alarm", "start a timer", "set the alarm", "set my alarm", "wake me", "remind me to ", "remind me in", "remind me at", "i need a timer", "i need an alarm", "start a countdown", "add", 0}; int n = strlen(t), words = 1; for (const char *p = t; *p; p++) words += *p == ' '; if (words > 7 || words < 2) return false; const char *last = strrchr(t, ' ') + 1; static const char *const OPEN[] = {"for", "at", "to", "in", "and", 0};
    for (const char *const *l = HEAD; *l; l++) if (!strncmp(t, *l, strlen(*l))) { static const char *const N[] = {"minute", "hour", "second", "tomorrow", 0}; for (const char *const *q = N; *q; q++) if (strstr(t, *q)) return false; return same(last, OPEN) || strncmp(*l, "add", 3); } (void)n; return false;
}
void pip_words_forget(pip_clock_t *c) { c->stage = 0; c->part[0] = 0; }
bool pip_words_giveup(pip_clock_t *c) { if (c->stage != 1) { pip_words_forget(c); return false; } c->stage = 2; pip_say_ask(c, c->part); return true; }
const char *pip_words_hear(pip_clock_t *c, const char *heard, bool meant, void (*take)(bool), pip_result_t *r, char *text, int cap) {
    if (!take) take = none; if (!meant && (c->stage != 3 || c->now > c->part_until)) pip_words_forget(c); if (meant && c->stage == 3) pip_words_forget(c); char now[420], both[640]; const char *how; clean(heard, now, sizeof now); const bool join = c->stage && c->part[0] && pip_words_hint(c->part) && now[0]; snprintf(both, sizeof both, "%s %s", c->part, now);
    if (join && !whole(now)) { how = hear3(c, both, meant, take, r, text, cap); if (missed(how)) how = hear3(c, heard, meant, take, r, text, cap); }
    else { how = hear3(c, heard, meant, take, r, text, cap); if (join && missed(how)) how = hear3(c, both, meant, take, r, text, cap); }
    take(true); if (is_help(how)) c->did[0] = 0;
    if (meant && missed(how)) {
        const int stage = c->stage; snprintf(c->part, sizeof c->part, "%.199s", join ? both : now); c->did[0] = 0;
        if (!stage) { c->stage = 1; how = "more"; } else if (stage == 1) { pip_words_giveup(c); how = "ask"; } else { pip_words_forget(c); pip_say_answer(c, how, meant); }
    } else if (!meant && missed(how) && ((r->outcome == PIP_CLARIFY && whole(now)) || begun(now))) {  // always listening: "set a timer for" ... "ten minutes"
        snprintf(c->part, sizeof c->part, "%.199s", now); c->stage = 3; c->part_until = c->now + 9000; c->did[0] = 0; how = "half"; const bool hour = strstr(now, "alarm") || strstr(now, "wake me") || strstr(now, "remind me"), len = strstr(now, "timer") || strstr(now, "countdown"); if (hour || len) pip_clock_tell(c, hour ? "For what time?" : "For how long?", "Just say the rest"); 
    } else if (strcmp(how, "nothing")) { pip_words_forget(c); if (strcmp(how, "volume") && strcmp(how, "rich")) pip_say_answer(c, how, meant); }
    if (c->fix_ask && meant && !missed(how)) how = "ask";
    take(false); return how;
}
