// Richer wishes than the text step knows: gives up to max orders, 0 = nothing of that kind. It only reads the clock (a copy will do).
#pragma once
#include "pip_clock.h"
typedef bool pip_read_t(const char *sentence, pip_do_t *d);  // one plain sentence -> one order, without doing it
int pip_more(const char *text, const pip_clock_t *c, bool meant, pip_read_t *read, pip_do_t *d, int max);
int pip_named(const char *text, const pip_clock_t *c, pip_read_t *read, pip_do_t *d);  // about a running timer by its name
bool pip_tidy(const char *text, char *out, int cap);                                     // for a second try: fewer words; false = nothing changed
bool pip_from_order(const char *text, bool meant, char *out, int cap);                   // for a third try: from where the order begins
bool pip_cut_tail(const char *text, char *out, int cap);                                 // for a fourth: without the reason at the end
