#include "pip_set.h"
#include "version.h"
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pip_bell.h"
#include "pip_say.h"
enum { AL_ON = 200, AL_HOUR, AL_MIN, T_HOUR, T_MIN, T_DAY, T_MONTH, T_YEAR, RESET, SAYS };  // rows that are not a stored number
#define AT(f) offsetof(pip_set_t, f)
static const char *const BELLS[] = {"Lemon", "Bells", "Kalimba", "Birds"}, *const REPEAT[] = {"Once", "Weekdays", "Every day"}, *const SNOOZE[] = {"5 min", "9 min", "10 min", "15 min", "20 min"}, *const LISTEN[] = {"Always", "On tap"}, *const MIC[] = {"Low", "Medium", "High"}, *const WAIT[] = {"5 sec", "8 sec", "15 sec"}, *const DIM[] = {"30 sec", "1 min", "5 min", "30 min"}, *const IDLE[] = {"Dim", "Turn off"}, *const HOURS[] = {"12-hour", "24-hour"}, *const DATE[] = {"Show", "Hide"}, *const ONOFF[] = {"Off", "On"}, *const NLIGHT[] = {"Off", "Very low", "No change"}, *const NLISTEN[] = {"No change", "On tap", "Never"}, *const NEXT[] = {"Auto", "On tap"}, *const MONTH[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static const int SNOOZE_S[] = {300, 540, 600, 900, 1200}, DIM_S[] = {30, 60, 300, 1800};
const pip_page_t PIP_PAGE[8] = {
    {"Sound", 'V', 4, {{"Volume", "For everything", PIP_ROW_DOTS, AT(bell), 1, 5, 1, 0}, {"Voice replies", "Speaks out loud", PIP_ROW_TWO, AT(voice), 0, 1, 1, ONOFF}, {"Timer sound", 0, PIP_ROW_PICK, AT(sound), 0, 3, 1, BELLS}, {"Alarm sound", 0, PIP_ROW_PICK, AT(alarm_sound), 0, 3, 1, BELLS}}},
    {"Alarm", 'A', 5, {{"Alarm", 0, PIP_ROW_TWO, AL_ON, 0, 1, 1, ONOFF}, {"Hour", 0, PIP_ROW_PICK, AL_HOUR, 0, 23, 1, 0}, {"Minute", 0, PIP_ROW_PICK, AL_MIN, 0, 55, 5, 0}, {"Repeat", 0, PIP_ROW_PICK, AT(repeat), 0, 2, 1, REPEAT}, {"Snooze", 0, PIP_ROW_PICK, AT(snooze), 0, 4, 1, SNOOZE}}},
    {"Listen", 'M', 5, {{"Listens", 0, PIP_ROW_TWO, AT(on_tap), 0, 1, 1, LISTEN}, {"Mic sensitivity", "How far it hears you", PIP_ROW_PICK, AT(mic), 0, 2, 1, MIC}, {"Voice level", "Talk to try it", PIP_ROW_LEVEL, SAYS, 0, 0, 0, 0}, {"Time to speak", "After a tap or BOOT", PIP_ROW_PICK, AT(wait), 0, 2, 1, WAIT}, {"Voice history", "Saved on SD card", PIP_ROW_TWO, AT(log), 0, 1, 1, ONOFF}}},
    {"Display", 'B', 5, {{"Brightness", 0, PIP_ROW_DOTS, AT(light), 1, 5, 1, 0}, {"Screen timeout", 0, PIP_ROW_PICK, AT(dim), 0, 3, 1, DIM}, {"After timeout", 0, PIP_ROW_TWO, AT(idle_off), 0, 1, 1, IDLE}, {"Time format", 0, PIP_ROW_TWO, AT(h24), 0, 1, 1, HOURS}, {"Date", 0, PIP_ROW_TWO, AT(no_date), 0, 1, 1, DATE}}},
    {"Night", 'N', 5, {{"Night mode", 0, PIP_ROW_TWO, AT(night), 0, 1, 1, ONOFF}, {"From", 0, PIP_ROW_PICK, AT(night_from), 0, 47, 1, 0}, {"Until", 0, PIP_ROW_PICK, AT(night_to), 0, 47, 1, 0}, {"Screen", 0, PIP_ROW_PICK, AT(night_light), 0, 2, 1, NLIGHT}, {"Listens", 0, PIP_ROW_PICK, AT(night_listen), 0, 2, 1, NLISTEN}}},
    {"Pomodoro", 'F', 5, {{"Focus", 0, PIP_ROW_PICK, AT(work), 5, 90, 5, 0}, {"Short break", 0, PIP_ROW_PICK, AT(brk), 1, 30, 1, 0}, {"Long break", 0, PIP_ROW_PICK, AT(rest), 5, 60, 5, 0}, {"Rounds", 0, PIP_ROW_PICK, AT(rounds), 2, 8, 1, 0}, {"Next round", "Starts", PIP_ROW_TWO, AT(by_hand), 0, 1, 1, NEXT}}},
    {"Time", 'T', 5, {{"Hour", 0, PIP_ROW_PICK, T_HOUR, 0, 23, 1, 0}, {"Minute", 0, PIP_ROW_PICK, T_MIN, 0, 59, 1, 0}, {"Day", 0, PIP_ROW_PICK, T_DAY, 1, 31, 1, 0}, {"Month", 0, PIP_ROW_PICK, T_MONTH, 1, 12, 1, MONTH - 1}, {"Year", 0, PIP_ROW_PICK, T_YEAR, 2026, 2060, 1, 0}}},
    {"Help", '?', 5, {{"Timer", "\"Ten minute pasta timer\"  \"Five more\"", PIP_ROW_TEXT, SAYS, 0, 0, 0, 0}, {"Alarm", "\"Wake me up at six forty\"  \"Snooze\"", PIP_ROW_TEXT, SAYS, 0, 0, 0, 0}, {"Ask", "\"How long is left?\"  \"What time is it?\"", PIP_ROW_TEXT, SAYS, 0, 0, 0, 0}, {"Focus", "\"Start a pomodoro\"  \"Time me\"", PIP_ROW_TEXT, SAYS, 0, 0, 0, 0}, {"Reset settings", "Version " FIRMWARE_VERSION_STRING, PIP_ROW_BUTTON, RESET, 0, 0, 0, 0}}},
};
const pip_set_t PIP_SET_FIRST = {.bell = 3, .alarm_bell = 3, .ring = 1, .snooze = 1, .mic = 1, .wait = 1, .light = 4, .night_from = 46, .night_to = 14, .night_light = 1, .night_listen = 1, .work = 25, .brk = 5, .rest = 15, .rounds = 4, .voice = 1, .voice_known = 3, .log = 0};
bool pip_set_good(const pip_set_t *s) { for (int p = 0; p < 8; p++) for (int i = 0; i < PIP_PAGE[p].rows; i++) { const pip_row_t *r = &PIP_PAGE[p].row[i]; if (r->what >= 200) continue; const int v = ((const uint8_t *)s)[r->what]; if (v < r->low || v > r->high) return false; } return true; }
void pip_set_rules(const pip_set_t *s, pip_clock_t *c) { c->rule.snooze_s = SNOOZE_S[s->snooze]; c->rule.repeat = s->repeat; c->rule.work_s = s->work * 60; c->rule.short_s = s->brk * 60; c->rule.long_s = s->rest * 60; c->rule.rounds = s->rounds; c->rule.by_hand = s->by_hand; }
bool pip_set_night(const pip_set_t *s, int64_t local) { if (!s->night || !local) return false; const int m = local / 60 % 1440, a = s->night_from * 30, b = s->night_to * 30; return a < b ? m >= a && m < b : a > b && (m >= a || m < b); }
int pip_set_ear(const pip_set_t *s, int64_t local) { return pip_set_night(s, local) && s->night_listen ? s->night_listen : s->on_tap ? PIP_EAR_TAP : PIP_EAR_OPEN; }
int pip_set_dim_after(const pip_set_t *s) { return DIM_S[s->dim]; }
int pip_set_light(const pip_set_t *s, int64_t local, bool awake) { static const int L[] = {0, 48, 96, 152, 208, 255}; const bool dark = pip_set_night(s, local) && s->night_light < 2; if (dark) return awake ? 40 : s->night_light ? 14 : 0; return awake ? L[s->light] : s->idle_off ? 0 : L[s->light] * 2 / 5; }
float pip_set_voice(const pip_set_t *s, int64_t local) { static const float V[] = {0, .10f, .20f, .36f, .62f, 1}; return s->voice ? V[pip_set_bell(s, local, 1)] : 0; }
int pip_set_bell(const pip_set_t *s, int64_t local, int ring) { return ring != 2 && pip_set_night(s, local) ? 1 : s->bell; }
void pip_set_old(pip_set_t *s) {  // kept before there was one volume for everything
    if (s->voice_known >= 2) { s->voice_known = 3; return; } const int v = s->voice_known && s->voice ? s->voice : PIP_SET_FIRST.bell; s->voice = !s->voice_known || s->voice; s->bell = v; s->alarm_bell = 3; s->voice_known = 3;
}
int pip_set_order(pip_set_t *s, pip_clock_t *c) {  // "louder", "volume four", "mute"
    const int o = c->volume; char t[24]; if (o == PIP_VOL_MUTE || o == PIP_VOL_TALK) s->voice = o == PIP_VOL_TALK; else { const int v = o >= PIP_VOL_AT ? o - PIP_VOL_AT : s->bell + o; s->bell = v < 1 ? 1 : v > 5 ? 5 : v; }
    if (o == PIP_VOL_MUTE) strcpy(t, "Voice off"); else if (o == PIP_VOL_TALK) strcpy(t, "Voice on"); else snprintf(t, sizeof t, "Volume %d", s->bell); pip_clock_tell(c, t, "Say \"louder\" or \"volume four\"");
    c->volume = 0; if (s->voice && !(c->did[0] && c->say_n)) pip_say_volume(c, o == PIP_VOL_TALK ? 0 : s->bell); return PIP_TOUCH_SAVE | (s->voice || o == PIP_VOL_MUTE ? 0 : PIP_TOUCH_PLAY);
}
int pip_set_key(pip_menu_t *m, bool plus, bool ringing) {  // BOOT (-): talk, KEY (+): the settings; both stop the bell
    if (ringing) return PIP_KEY_BELL; if (plus) { *m = (pip_menu_t){.open = !m->open, .page = PIP_HOME}; return PIP_KEY_MENU; } m->open = false; return PIP_KEY_TALK;
}

static int value(const pip_set_t *s, const pip_clock_t *c, int what) {
    const int64_t t = c->wall ? c->wall : 1798286400; pip_date_t d = pip_clock_date(t); const int m = c->alarm.at ? c->alarm.at / 60 % 1440 : 420;
    switch (what) { case AL_ON: return c->alarm.on; case AL_HOUR: return m / 60; case AL_MIN: return m % 60; case T_HOUR: return t / 3600 % 24; case T_MIN: return t / 60 % 60; case T_DAY: return d.day; case T_MONTH: return d.month; case T_YEAR: return d.year; case RESET: case SAYS: return 0; default: return ((const uint8_t *)s)[what]; }
}
static int change(pip_set_t *s, pip_menu_t *m, pip_clock_t *c, int what, int v) {
    if (what < 200) { ((uint8_t *)s)[what] = v; pip_set_rules(s, c); return PIP_TOUCH_SAVE | (what == AT(bell) || what == AT(sound) ? PIP_TOUCH_PLAY : what == AT(alarm_sound) ? PIP_TOUCH_PLAY_ALARM : what == AT(voice) && v ? PIP_TOUCH_SAY : 0); }
    if (what == AL_ON) { pip_clock_alarm(c, v, value(s, c, AL_HOUR), value(s, c, AL_MIN)); return 0; }
    if (what == AL_HOUR || what == AL_MIN) { pip_clock_alarm(c, true, what == AL_HOUR ? v : value(s, c, AL_HOUR), what == AL_MIN ? v : value(s, c, AL_MIN)); return 0; }
    const int64_t t = c->wall ? c->wall : 1798286400; pip_date_t d = pip_clock_date(t); int h = t / 3600 % 24, n = t / 60 % 60, sec = t % 60; if (what == T_HOUR) h = v; if (what == T_MIN) { n = v; sec = 0; } if (what == T_DAY) d.day = v; if (what == T_MONTH) d.month = v; if (what == T_YEAR) d.year = v;
    static const int8_t LAST[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; const int last = LAST[d.month - 1] + (d.month == 2 && d.year % 4 == 0); if (d.day > last) d.day = what == T_DAY && v == 31 && last < 31 ? last : what == T_DAY ? 1 : last;
    m->local = pip_clock_days(d) * 86400 + h * 3600 + n * 60 + sec; c->wall = m->local; if (c->alarm.on) pip_clock_alarm(c, true, value(s, c, AL_HOUR), value(s, c, AL_MIN)); return PIP_TOUCH_TIME;
}
static int row_at(int page, int y) { const int i = (y - 88) / 76; return y >= 88 && i < PIP_PAGE[page].rows ? i : -1; }
int pip_set_hold(pip_set_t *s, pip_menu_t *m, pip_clock_t *c, int x, int y) {
    if (!m->open || m->page < 0 || (abs(x - 262) > 40 && abs(x - 420) > 40)) return 0; const int i = row_at(m->page, y); if (i < 0) return 0; const pip_row_t *r = &PIP_PAGE[m->page].row[i]; if (r->kind != PIP_ROW_PICK || r->high - r->low < 8) return 0;
    int v = value(s, c, r->what) + (x > 341 ? r->by : -r->by); if (v > r->high) v = r->low; if (v < r->low) v = r->high; return change(s, m, c, r->what, v);
}
int pip_set_touch(pip_set_t *s, pip_menu_t *m, pip_clock_t *c, int screen, int x0, int y0, int x, int y) {
    const int dx = x - x0, dy = y - y0; const bool moved = abs(dx) > 16 || abs(dy) > 16;  // a swipe is never a tap
    if (!m->open && !moved && screen == PIP_STOPWATCH && c->watch.on && !c->watch.running && !c->ring && abs(x - 240) < 90 && y > 380) { pip_do_t d = PIP_DO("stopwatch.close"); pip_clock_do(c, &d); return 0; }  // "Close" under a stopwatch that stands still
    if (!m->open) return moved ? 0 : PIP_TOUCH_CLOCK;  // only the KEY key opens the settings
    if (moved) return 0;  // no swipes in the settings: they closed them by accident; the cross, the arrow and the key do it
    if (y < 88) { if (x > 370) m->open = false; else if (x < 110 && m->page >= 0) m->page = PIP_HOME; m->sure = false; return 0; }
    if (m->page < 0) { const int i = (y - 92) / 94 * 2 + (x > 240); if (y >= 92 && i < 8) m->page = i; return 0; }
    const int i = row_at(m->page, y); if (i < 0 || x < 222) return 0; const pip_row_t *r = &PIP_PAGE[m->page].row[i]; const int was = value(s, c, r->what); int v = was; const bool up = x > 341;
    switch (r->kind) {
    case PIP_ROW_DOTS: v += up ? 1 : -1; if (v < r->low) v = r->low; if (v > r->high) v = r->high; if (v == was) return r->what == AT(bell) ? PIP_TOUCH_PLAY : 0; break;
    case PIP_ROW_PICK: v += up ? r->by : -r->by; if (v > r->high) v = r->low; if (v < r->low) v = r->high; break;
    case PIP_ROW_TWO: v = up; break;
    case PIP_ROW_BUTTON: if (!m->sure) { m->sure = true; return 0; } m->sure = false; *s = PIP_SET_FIRST; pip_set_rules(s, c); return PIP_TOUCH_SAVE;
    default: return 0;
    }
    return v == was ? 0 : change(s, m, c, r->what, v);
}
static void put(char *o, const char *f, ...) { va_list a; va_start(a, f); vsnprintf(o, 16, f, a); va_end(a); }
static void hour(char *o, int h, int m, bool h24) { if (h24) { if (m < 0) put(o, "%02d", h); else put(o, "%d:%02d", h, m); } else if (m < 0) put(o, "%d %s", h % 12 ? h % 12 : 12, h < 12 ? "AM" : "PM"); else put(o, "%d:%02d %s", h % 12 ? h % 12 : 12, m, h < 12 ? "AM" : "PM"); }
void pip_set_show(const pip_set_t *s, const pip_menu_t *m, const pip_clock_t *c, pip_state_t *to) {
    to->screen = PIP_SETTINGS; to->page = m->page; to->label[0] = to->words[0] = 0; to->left = to->total = 0; to->paused = to->round = to->resting = 0; memset(to->val, 0, sizeof to->val); memset(to->text, 0, sizeof to->text);
    if (m->page < 0) {
        put(to->text[0], "Volume %d", s->bell); if (c->alarm.on) hour(to->text[1], c->alarm.at / 3600 % 24, c->alarm.at / 60 % 60, s->h24); else put(to->text[1], "Off"); put(to->text[2], "%s", LISTEN[s->on_tap]); put(to->text[3], "Brightness %d", s->light);
        if (s->night) hour(to->text[4], s->night_from / 2, s->night_from % 2 * 30, s->h24); else put(to->text[4], "Off"); put(to->text[5], "%d and %d min", s->work, s->brk); if (c->wall) hour(to->text[6], c->wall / 3600 % 24, c->wall / 60 % 60, s->h24); else put(to->text[6], "Not set"); put(to->text[7], "What to say"); return;
    }
    for (int i = 0; i < PIP_PAGE[m->page].rows; i++) {
        const pip_row_t *r = &PIP_PAGE[m->page].row[i]; const int v = to->val[i] = value(s, c, r->what);
        if (r->what == RESET) put(to->text[i], m->sure ? "Sure?" : "Reset"); else if (r->what == SAYS) to->text[i][0] = 0; else if (r->names) put(to->text[i], "%s", r->names[v]);
        else if (r->what == AL_HOUR || r->what == T_HOUR) hour(to->text[i], v, -1, s->h24); else if (r->what == AT(night_from) || r->what == AT(night_to)) hour(to->text[i], v / 2, v % 2 * 30, s->h24); else if (r->what == AL_MIN || r->what == T_MIN) put(to->text[i], "%02d", v); else if (r->what == AT(work) || r->what == AT(brk) || r->what == AT(rest)) put(to->text[i], "%d min", v); else put(to->text[i], "%d", v);
    }
}
