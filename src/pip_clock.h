// Timers, one alarm, a stopwatch and pomodoro. Knows nothing about hardware: it gets commands, the milliseconds since start and the local time, and says what to show and when to ring.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "pip_ui.h"
#ifdef __cplusplus
extern "C" {
#endif
#define PIP_TIMERS 4
enum { PIP_VOL_AT = 10, PIP_VOL_MUTE = 20, PIP_VOL_TALK };
typedef struct {  // one command, as the text step understood it; -1 or empty = not said
    const char *intent;
    int32_t seconds, from_s, work_s, short_s, long_s, rounds;
    char name[32];
    bool all;
    int hour, minute, half, day;  // half: 0 not said, 1 am, 2 pm; day: 0 not said, 1 today, 2 tomorrow
    int64_t at;      // the exact local second, 0 = not given: an alarm on a certain day, a reminder at a time
    int8_t repeat;   // -1 not said, 0 once, 1 weekdays, 2 every day
    bool remind;     // the name is what to be reminded of
    bool guess;      // morning or evening was not said and may be wrong
} pip_do_t;
#define PIP_DO(what) {.intent = what, .seconds = -1, .from_s = -1, .work_s = -1, .short_s = -1, .long_s = -1, .rounds = -1, .hour = -1, .minute = -1, .repeat = -1}
typedef struct { bool on, running; int64_t at; int32_t left, total; char name[32]; bool remind; } pip_count_t;  // milliseconds; at: when it ends (running)
typedef struct {
    int64_t now, wall;     // ms since start; local seconds since 1970, 0 = the time is not known
    pip_count_t timer[PIP_TIMERS];
    int front;             // the timer on the screen
    struct { bool on; int64_t at, nap; } alarm;  // local seconds; nap: when a snooze ends
    struct { int snooze_s, repeat, work_s, short_s, long_s, rounds; bool by_hand; } rule;  // from the settings; repeat: 0 once, 1 weekdays, 2 every day; by_hand: a pomodoro step waits for a tap
    unsigned changes;      // grows when something changed that a restart must not lose
    struct { bool on, running; int64_t since; int64_t had; } watch;
    struct { bool on, running, resting; int round, rounds; int32_t work, brk, rest, left, total; int64_t at; } pomo;
    int view; int64_t view_until; int64_t unsure;  /* until then the small line says "Say it again?" */  // what is on the screen; 0 = stays
    int ring; int64_t ring_until;  // 0 silent, 1 timer, 2 alarm, 3 pomodoro step (short)
    char part[200]; int stage; int64_t part_until;  // 3: always listening, half a sentence kept for some seconds; what was said to the key and not understood yet (pip_words.c): 0 nothing, 1 the rest may still come, 2 asked for it
    int8_t volume;  // what was asked of the volume: -1, 1, PIP_VOL_...
    char title[48], note[160]; int64_t shown_since;
    pip_do_t asked; int64_t ask_until;
    int fresh, fresh_timer; int64_t fresh_until;  // what was set a moment ago and may still be corrected: 1 that timer, 2 the alarm
    int32_t rang_ms; char rang_name[32];  // the timer that rang last, for "five more" and "the same again"
    int32_t last_ms; char last_name[32];  // the last timer, for "the same again"
    int64_t fix_until; bool fix_ask; int fix_timer;  // for a while "in the evening" still changes the alarm (-1) or the reminder just set; fix_ask: it was asked
    int said_day;  // for the answer: 0 nothing, 1 on weekdays, 2 every day, 3 the day of the week
    bool ring_note;  // it rings for a reminder
    char did[28]; bool many;             // what the last sentence did, for the answer; many: it was meant for all
    int16_t say[40]; int say_n; unsigned say_no;  // the pieces of the answer (pip_say.c); say_no grows with each new one
} pip_clock_t;
typedef struct { int year, month, day; } pip_date_t;
pip_date_t pip_clock_date(int64_t local);
int64_t pip_clock_days(pip_date_t d);  // since 1970
typedef struct { uint32_t mark; uint8_t alarm; int64_t at, nap; struct { uint8_t on, running; int32_t left, total; int64_t ends; char name[32]; } timer[PIP_TIMERS]; } pip_kept_t;  // alarm and timers over a restart
void pip_clock_keep(const pip_clock_t *c, pip_kept_t *k);
void pip_clock_back(pip_clock_t *c, const pip_kept_t *k);  // the local time must be known
void pip_clock_alarm(pip_clock_t *c, bool on, int hour, int minute);  // by hand; the next time it is that late
void pip_clock_start(pip_clock_t *c);
void pip_clock_time(pip_clock_t *c, int64_t now_ms, int64_t local_s);  // often
bool pip_clock_phrase(pip_clock_t *c, const char *words);               // short sentences that depend on what is going on now: "stop", "skip this break"; true = done
bool pip_clock_do(pip_clock_t *c, const pip_do_t *d);                   // false = nothing there to do it with; note says why
bool pip_clock_runs(const pip_clock_t *c);  // a running clock is on the screen: talk must not cover it
void pip_clock_tell(pip_clock_t *c, const char *title, const char *note);  // a short message, unless something runs
void pip_clock_again(pip_clock_t *c, const char *words);                // not understood
void pip_clock_ask(pip_clock_t *c, const pip_do_t *d);                  // "10 minutes?": done after a yes or a tap, forgotten after some seconds
void pip_clock_tap(pip_clock_t *c);
void pip_clock_show(const pip_clock_t *c, pip_state_t *s);              // fills everything but level and the words while listening
#ifdef __cplusplus
}
#endif
