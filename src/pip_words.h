// From the words the ear wrote to a change of the clock.
#pragma once
#include "pip_clock.h"
#include "pip_text.h"
#ifdef __cplusplus
extern "C" {
#endif
void pip_words_fix(const char *heard, char *text, int cap);                 // tidy and repaired words
bool pip_words_hint(const char *words);                                     // while listening: worth covering a running clock for
void pip_words_act(pip_clock_t *c, const char *text, const pip_result_t *r); // after pip_clock_phrase() said no
// How people really say it, turned into a sentence the text step knows. 0 nothing found, 1 do it, 2 only if it was meant for the clock (else ask). early: before the text step, for what it gets wrong; runs: a clock runs; name: what the time is for
int pip_natural(const char *text, bool early, bool runs, char *out, int cap, char *name, int ncap);
// From heard words to the deed, all steps. meant: the user pressed to talk. between: called around the use of the clock (true = take it). Gives what happened in short words.
const char *pip_words_hear(pip_clock_t *c, const char *heard, bool meant, void (*take)(bool), pip_result_t *r, char *text, int cap);
// After the key (meant) a sentence may come in pieces: "start a countdown" ... "five seconds". pip_words_hear answers "more" (nothing said yet, listen on for PIP_MORE_MS) or "ask" (it asked back, listen again).
enum { PIP_MORE_MS = 3500 };
bool pip_words_giveup(pip_clock_t *c);   // nobody went on: ask back; true = listen again
void pip_words_forget(pip_clock_t *c);   // the talk was broken off
#ifdef __cplusplus
}
#endif
