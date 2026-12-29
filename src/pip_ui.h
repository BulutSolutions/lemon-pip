// The whole face of the voice timer: one picture of 480 x 480 from one state. Plain C, no library, the same file on the board and in the emulator.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { PIP_IDLE, PIP_LISTEN, PIP_TIMER, PIP_DONE, PIP_ALARM, PIP_STOPWATCH, PIP_POMODORO, PIP_AGAIN, PIP_SETTINGS, PIP_SCREENS };
typedef struct {  // the settings as they are kept; what each number means is in pip_set.c
    uint8_t bell, alarm_bell, sound, alarm_sound, ring, repeat, snooze, on_tap, mic, wait, light, dim, idle_off, h24, no_date, night, night_from, night_to, night_light, night_listen, work, brk, rest, rounds, by_hand, voice, voice_known, log, spare[4];  // bell: the one volume, 1 to 5; alarm_bell, ring: no longer used; voice: spoken answers on; voice_known: 2 = this meaning, 3 = log is known too; log: keep the diary on the SD card
} pip_set_t;
typedef struct {
    int screen;
    float t;             // seconds since this screen came up, for movement
    float level;         // loudness of the voice, 0 to 1
    float left, total;   // seconds: timer and pomodoro count down, the stopwatch counts up in left
    int hour, minute;    // clock or alarm time, 24 h; -1 = not known
    int round, rounds, resting;  // pomodoro: 0 to rounds - 1 (0 rounds = 4), break or work
    int paused;
    char words[160];     // what was heard
    char label[48];      // small line
    int h24, no_date, deaf;  // deaf: does not listen now, 1 = until a tap, 2 = at all
    int hears;           // sound comes in (or it waits for it) while another screen stays up: bars low on the clock, as high as level
    int asleep, wake;    // night: the lemon sleeps; what rings is the alarm: it wakes up
    int down, fx, fy;    // settings: a finger is on the glass, and where: what it touches lights up
    int page, val[5];    // settings: -1 = the groups, else the group; the numbers of its rows
    char text[8][16];    // and what they say
} pip_state_t;
void pip_ui_start(uint16_t *lit, uint16_t *dim, uint8_t *map, uint16_t *half);  // half: 336 * 176, the half slice of the alarm; the others 480 * 480 each: the slice full, empty and which piece and radius a point has; drawn once
void pip_ui_lemon(const void *file);  // the pictures of the lemon (assets/lemon.bin), must stay there; without them the screens show no figure
enum { PIP_HEARD_MS = 2500 };  // so long the words stay after the last one
void pip_ui_heard(pip_state_t *s, const char *heard, bool talks, int64_t now, int64_t *until);  // puts what is being said on the clock or the running time, so that talk always shows; until: kept by the caller, starts at 0
void pip_ui_draw(uint16_t *out, int top, int rows, const pip_state_t *s);  // some rows of the picture, RGB565
void pip_ui_changed(const pip_state_t *a, const pip_state_t *b, uint32_t *bands);  // which of the 30 bands of 16 rows differ between two states
#ifdef __cplusplus
}
#endif
