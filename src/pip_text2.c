// The same step with the second model: it learned freely worded sentences and must be surer before it acts.
#define PIP_TEXT_SECOND
#define SURE .95f
#define SURE_WORD .98f
#define SURE_ORDER .99f
#define pip_text_understand pip_text_second
#define pip_text_repair pip_text_second_repair
#define pip_text_json pip_text_second_json
#define pip_intent_name pip_text_second_name
#include "pip_text_model2.h"
#include "pip_text.c"
