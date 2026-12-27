// The same step with the second model: it learned freely worded sentences and must be surer before it acts.
#define PIP_TEXT_SECOND
static float sure[3] = {.8f, .8f, .9f};
void pip_text_second_limits(float order, float word, float whole) { sure[0] = order; sure[1] = word; sure[2] = whole; }
#define SURE sure[0]
#define SURE_WORD sure[1]
#define SURE_ORDER sure[2]
#define pip_text_understand pip_text_second
#define pip_text_repair pip_text_second_repair
#define pip_text_json pip_text_second_json
#define pip_intent_name pip_text_second_name
#include "pip_text_model2.h"
#include "pip_text.c"
