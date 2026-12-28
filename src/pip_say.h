// What the lemon says: a row of short recorded pieces (assets/voice.bin) for what the clock just did. It answers only orders and rings; talk in the room gets no word.
#pragma once
#include "pip_clock.h"
#ifdef __cplusplus
extern "C" {
#endif
void pip_say_answer(pip_clock_t *c, const char *how, bool meant);  // after pip_words_hear(): fills c->say from what was done (c->did); meant: the user pressed to talk
void pip_say_ring(pip_clock_t *c, const char *name);               // something rings now
void pip_say_morning(pip_clock_t *c);                              // the alarm was stopped by the user
void pip_say_volume(pip_clock_t *c, int level);  // "Okay, four"; 0 = only "Okay"
void pip_say_ask(pip_clock_t *c, const char *part);  // "For how long?", "For what time?" or "Sorry, could you say that again?"
int pip_say_join(int16_t *say, int n);  // another answer follows: without "starting now"
void pip_say_help(pip_clock_t *c);
void pip_say_cannot(pip_clock_t *c);  // "Sorry, I can't do that. I only keep time."
typedef struct { const uint8_t *at; int left, half, p, i; } pip_piece_t;
bool pip_piece_start(pip_piece_t *s, const void *file, int piece);
int pip_piece_fill(pip_piece_t *s, int16_t *to, int n);             // how many samples came, 0 = over
#ifdef __cplusplus
}
#endif
