// The settings: eight groups of at most five rows. One table says what there is, the picture and the touch both follow it. Opens with the KEY key, closes with the cross or the key.
#pragma once
#include "pip_clock.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { PIP_ROW_DOTS, PIP_ROW_PICK, PIP_ROW_TWO, PIP_ROW_LEVEL, PIP_ROW_BUTTON, PIP_ROW_TEXT };
typedef struct { const char *name, *more; uint8_t kind, what; int16_t low, high, by; const char *const *names; } pip_row_t;
typedef struct { const char *name; char icon; int rows; pip_row_t row[5]; } pip_page_t;
extern const pip_page_t PIP_PAGE[8];
#define PIP_HOME (-1)
typedef struct { bool open, sure; int page; int64_t local; } pip_menu_t;  // sure: "reset" was tapped once; local: the time set by hand
enum { PIP_TOUCH_NONE = 0, PIP_TOUCH_CLOCK = 1, PIP_TOUCH_SAVE = 2, PIP_TOUCH_PLAY = 4, PIP_TOUCH_PLAY_ALARM = 8, PIP_TOUCH_TIME = 16, PIP_TOUCH_SAY = 32 };  // CLOCK: a plain tap for the clock, PLAY: let the bell be heard, TIME: menu->local is the new time
extern const pip_set_t PIP_SET_FIRST;
bool pip_set_good(const pip_set_t *s);
void pip_set_rules(const pip_set_t *s, pip_clock_t *c);                                        // what the clock has to know of them
int pip_set_touch(pip_set_t *s, pip_menu_t *m, pip_clock_t *c, int screen, int x0, int y0, int x, int y);  // finger down at x0 y0, up at x y
int pip_set_hold(pip_set_t *s, pip_menu_t *m, pip_clock_t *c, int x, int y);                   // finger stays on + or -: one more step
void pip_set_show(const pip_set_t *s, const pip_menu_t *m, const pip_clock_t *c, pip_state_t *to);
bool pip_set_night(const pip_set_t *s, int64_t local);
enum { PIP_EAR_OPEN, PIP_EAR_TAP, PIP_EAR_OFF };
int pip_set_ear(const pip_set_t *s, int64_t local);
int pip_set_light(const pip_set_t *s, int64_t local, bool awake);                              // 0 (off) to 255
int pip_set_dim_after(const pip_set_t *s);                                                     // seconds
float pip_set_voice(const pip_set_t *s, int64_t local);                                         // how loud the answers are, 0 to 1: the one volume, 0 when they are off
void pip_set_old(pip_set_t *s);                                                                  // settings kept by an older version
int pip_set_order(pip_set_t *s, pip_clock_t *c);                                                // does what c->volume asks and answers; PIP_TOUCH_...
enum { PIP_KEY_BELL, PIP_KEY_TALK, PIP_KEY_MENU };
int pip_set_key(pip_menu_t *m, bool plus, bool ringing);                                       // one of the two free keys was pressed
int pip_set_bell(const pip_set_t *s, int64_t local, int ring);                                 // volume 0 to 5 for a timer (1, 3) or the alarm (2)
#ifdef __cplusplus
}
#endif
