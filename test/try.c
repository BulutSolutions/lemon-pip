// What does the text step make of these lines? try < lines
#include <stdio.h>
#include <string.h>
#include "../src/pip_words.h"
int main(void) { char l[400], t[420], j[600]; pip_result_t r; while (fgets(l, sizeof l, stdin)) { l[strcspn(l, "\n")] = 0; pip_clock_t c; pip_clock_start(&c); pip_clock_time(&c, 1, 1798237440); pip_do_t d = PIP_DO("timer.start"); d.seconds = 600; pip_clock_do(&c, &d); pip_words_fix(l, t, sizeof t); if (pip_clock_phrase(&c, t)) { printf("%-44s phrase\n", l); continue; } pip_text_understand(t, &r); pip_text_json(&r, j, sizeof j); printf("%-44s %s\n", l, r.outcome == PIP_COMMAND ? strstr(j, "intent") + 9 : r.outcome == PIP_CLARIFY ? "ASK" : "NO"); } }
