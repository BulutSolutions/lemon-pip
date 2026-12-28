#ifndef PIP_TEXT_H
#define PIP_TEXT_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { PIP_REJECT, PIP_CLARIFY, PIP_COMMAND } pip_outcome_t;

typedef enum {
    PIP_NO_INTENT = -1,
    PIP_TIMER_START, PIP_TIMER_SET, PIP_TIMER_ADD, PIP_TIMER_SUBTRACT,
    PIP_TIMER_PAUSE, PIP_TIMER_RESUME, PIP_TIMER_STOP, PIP_TIMER_RESET,
    PIP_TIMER_RESTART, PIP_TIMER_QUERY_REMAINING, PIP_TIMER_QUERY_PAUSED,
    PIP_STOPWATCH_START, PIP_STOPWATCH_PAUSE, PIP_STOPWATCH_RESUME,
    PIP_STOPWATCH_STOP, PIP_STOPWATCH_RESET, PIP_STOPWATCH_LAP,
    PIP_STOPWATCH_QUERY_ELAPSED, PIP_COUNTUP_START,
    PIP_ALARM_SET, PIP_ALARM_CANCEL, PIP_ALARM_QUERY, PIP_ALARM_SNOOZE,
    PIP_POMODORO_START, PIP_POMODORO_PAUSE, PIP_POMODORO_RESUME,
    PIP_POMODORO_STOP, PIP_POMODORO_SKIP, PIP_POMODORO_QUERY,
    PIP_CLOCK_QUERY_TIME, PIP_GENERIC_CANCEL, PIP_GENERIC_REPEAT, PIP_INTENTS
} pip_intent_t;

typedef enum { PIP_NONE, PIP_IMPLICIT, PIP_ALL, PIP_NAME } pip_target_t;
typedef enum { PIP_UNSPECIFIED, PIP_TODAY, PIP_TOMORROW } pip_day_t;
typedef enum { PIP_DURATION, PIP_SPLIT, PIP_TARGET, PIP_TIME, PIP_VALUE } pip_missing_t;

typedef struct {
    pip_intent_t intent;
    int32_t duration_s, from_s, work_s, short_break_s, long_break_s, rounds;
    pip_target_t target;
    char name[32];
    int hour, minute;
    int8_t meridiem;  // 0 unspecified, 1 am, 2 pm
    pip_day_t day;
} pip_command_t;

#define PIP_COMMAND_ALL(c) ((c).target == PIP_ALL)
#define PIP_COMMAND_DAY(c) ((int)((c).day))

typedef struct {
    pip_outcome_t outcome;
    int count;
    pip_command_t commands[2];
    pip_intent_t intent;
    pip_missing_t missing;
} pip_result_t;

const char *pip_intent_name(int intent);

// Use separate NUL-terminated buffers. Writers return length or -1 on truncation.
// Repair and inference share scratch. Call serially, up to 48 words / 511 bytes.
int pip_text_repair(const char *heard, char *out, int cap);
void pip_text_understand(const char *fixed, pip_result_t *out);
void pip_text_second(const char *fixed, pip_result_t *out);  // the model that learned everyday sentences: asked only when the first one finds no order
bool pip_text_second_knows(const char *word);  // a word of its list of about nine thousand
void pip_text_second_lean(float more);
bool pip_text_second_time(const char *fixed, pip_result_t *out);  // an alarm at the only time of day in the sentence
float pip_text_second_order(void);  // 0 to 1: how likely the last sentence it read was an order
void pip_text_second_never(uint32_t orders);  // bit = intent
void pip_text_second_limits(float order, float word, float whole);  // how sure it must be before it acts
int pip_text_json(const pip_result_t *r, char *out, int cap);

#ifdef __cplusplus
}
#endif
#endif
