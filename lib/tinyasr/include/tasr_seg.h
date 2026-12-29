// Utterance segmenter for live audio: slow AGC + energy VAD against a tracked noise floor (falls fast, rises slowly),
// with on/off hysteresis. Portable (the firmware mic task and host tests share it). Feed 16 kHz PCM in blocks of 320
// samples; an utterance is complete after TASR_SEG_HANG_BLOCKS non-speech blocks (0.8 s) or when the buffer is full.
// Bursts with fewer than TASR_SEG_MIN_VOICED speech blocks (clicks, bumps) are dropped.
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TASR_SEG_PREROLL 3200   // samples of audio kept from before the speech onset (0.2 s)
#define TASR_SEG_HANG_BLOCKS 40
#define TASR_SEG_MIN_VOICED 10
#define TASR_SEG_LAG 8          // blocks that do not count yet as "before": the jump itself is in them
#define TASR_SEG_JUMP 7.94f     // a nearer voice: 9 dB above everything before it in the piece
#define TASR_SEG_JUMP_AFTER 75  // not in the first 1.5 s: people start softly
#define TASR_SEG_FAR 0.1f       // 10 dB below the loudest: not the near voice any more
#define TASR_SEG_FAR_BLOCKS 65  // for 1.3 s, longer than a pause for thought
#define TASR_SEG_KEEP 4800      // samples kept from before the jump (0.3 s)

typedef struct {
    float gain, noise_floor;
    int16_t *buf;  // utterance buffer (caller-owned)
    int cap, n, speech, silence, voiced, init;
    int hang;  // non-speech blocks that end an utterance (0 = TASR_SEG_HANG_BLOCKS); e.g. 25 = 0.5 s for voice agents
    // near = 1: other people talk without a pause (a television, a conversation) and one voice close by is louder. Then
    // a piece also ends when that voice sets in, and when it has stopped although the others talk on.
    int near, jump;     // jump: the last piece ended because a nearer voice set in; its beginning is kept for the next piece
    float e, now, was, busy, loud, old[TASR_SEG_LAG];
    int since, far, still;
} tasr_seg_t;

void tasr_seg_init(tasr_seg_t *s, int16_t *buf, int cap);
// returns the utterance length in samples (in s->buf) when one is complete, else 0; call tasr_seg_next() after use
int tasr_seg_feed(tasr_seg_t *s, const int16_t *in, int k);
void tasr_seg_next(tasr_seg_t *s);
// lower level: VAD decision for one block (uses s->speech for hysteresis) + AGC applied into out; returns voiced
int tasr_seg_vad(tasr_seg_t *s, const int16_t *in, int16_t *out, int k);

#ifdef __cplusplus
}
#endif
