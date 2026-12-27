// Every word of the settings fits beside its control. cc -Isrc test/test_fit.c src/pip_{set,clock,words,natural,text,bell,say}.c -lm
#include <stdio.h>
#include "../src/pip_ui.c"
#include "../src/pip_set.h"
static int bad; static void fits(const pip_font_t *f, const char *t, int room, const char *where) { if (!t) return; const int w = wide(f, t, strlen(t)); if (w > room) bad++, printf("%s: \"%s\" is %d wide, room for %d\n", where, t, w, room); }
int main(void) {
    for (int p = 0; p < 8; p++) { fits(&f_text, PIP_PAGE[p].name, 146, "tile"); for (int i = 0; i < PIP_PAGE[p].rows; i++) { const pip_row_t *r = &PIP_PAGE[p].row[i]; const bool text = r->kind == PIP_ROW_TEXT;
        fits(&f_text, r->name, text ? 420 : 193, PIP_PAGE[p].name); fits(&f_small, r->more, text ? 420 : 198, PIP_PAGE[p].name); if (r->names) for (int k = r->low; k <= r->high; k++) fits(&f_small, r->names[k], r->kind == PIP_ROW_TWO ? 86 : 100, PIP_PAGE[p].name); } }
    printf("fit test: %d wrong\n", bad); return bad > 0;
}
