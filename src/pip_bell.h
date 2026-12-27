// The bells, worked out sample by sample (16 kHz, one channel): no sound files.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { PIP_BELLS = 4 };
typedef struct { int kind, notes, at, all; float loud, turn[8], amp[8]; } pip_bell_t;
const char *pip_bell_name(int sound);
float pip_bell_loud(int volume, int times);                                // volume 0 to 5; starts at half and grows over the first four times
void pip_bell_start(pip_bell_t *b, int sound, bool brief, float loud);    // brief: only two notes, for a pomodoro step
bool pip_bell_fill(pip_bell_t *b, int16_t *to, int n);                    // false = that was all
#ifdef __cplusplus
}
#endif
