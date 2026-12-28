// The same step with the second model: it learned freely worded sentences and must be surer before it acts.
#define PIP_TEXT_SECOND
#include <stdint.h>
static float sure[3] = {.8f, .8f, .9f};
void pip_text_second_limits(float order, float word, float whole) { sure[0] = order; sure[1] = word; sure[2] = whole; }
static float order_like;  // of the last sentence: how likely it is an order at all
float pip_text_second_order(void) { return order_like; }
static float lean;  // above 0: the sentence was said to the device, so it is more likely an order than talk
void pip_text_second_lean(float more) { lean = more; }
static uint32_t never;  // orders that make no sense now, one bit each: no lap without a stopwatch
void pip_text_second_never(uint32_t orders) { never = orders; }
#define LEAN lean
#define SURE sure[0]
#define SURE_WORD sure[1]
#define SURE_ORDER sure[2]
#define pip_text_understand pip_text_second
#define pip_text_repair pip_text_second_repair
#define pip_text_json pip_text_second_json
#define pip_intent_name pip_text_second_name
#include "pip_text_model2.h"
#ifdef PIP_TEXT_WIDTH
#define H PIP_TEXT_WIDTH
#endif
#include "pip_text.c"

bool pip_text_second_knows(const char *word) { return lookup(word)>0 || small(word)>=0; }
// "sleeping till twelve thirty p m": the only time of day in the sentence, if morning or evening was said with it
bool pip_text_second_time(const char *fixed, pip_result_t *out) {
    Word *w=scratch.words;
    int n=split(fixed?fixed:"",true), found=0;
    pip_command_t c=command(PIP_ALARM_SET), one=c;
    for (int e=n;e>1;e--) {
        bool half=(EQ(w[e-1],"m") && IN(w[e-2],"a","p")) || EQ(w[e-1],"tonight") ||
            (e>3 && IN(w[e-1],"morning","afternoon","evening") && EQ(w[e-2],"the") && EQ(w[e-3],"in"));
        if (!half) continue;
        for (int len=e<7?e:7;len>1;len--) if (clock_time(&one,w+e-len,len)) { c=one; found++; e-=len-1; break; }
    }
    if (found!=1) return false;
    *out=(pip_result_t){.outcome=PIP_COMMAND,.count=1,.intent=PIP_NO_INTENT};
    out->commands[0]=c;
    return true;
}
