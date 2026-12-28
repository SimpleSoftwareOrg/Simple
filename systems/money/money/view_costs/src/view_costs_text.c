#include <stdint.h>

#include "lib/view/face/face_words.h"
#include "systems/money/money/view_costs/src/view_costs_part.h"

enum { COSTS_QUARTERS_IN_ONE = 4 };

void view_costs_open(view_costs_line *line) {
    (void)core_buf_init(&line->out, line->place, sizeof line->place);
}

void view_costs_say(view_costs_line *line, const char *words) {
    core_buf_put_str(&line->out, core_str_from_cstr(words));
}

void view_costs_money(view_costs_line *line, int64_t cents) {
    face_words words = {0};
    core_buf_put_str(&line->out, face_words_money(&words, cents));
}

void view_costs_count(view_costs_line *line, uint64_t count, const char *one, const char *many) {
    core_buf_put_u64(&line->out, count);
    view_costs_say(line, " ");
    view_costs_say(line, count == 1 ? one : many);
}

void view_costs_quarters(view_costs_line *line, uint64_t quarters, const char *one, const char *many) {
    static const char *const parts[COSTS_QUARTERS_IN_ONE] = {"", ".25", ".5", ".75"};
    core_buf_put_u64(&line->out, quarters / COSTS_QUARTERS_IN_ONE);
    view_costs_say(line, parts[quarters % COSTS_QUARTERS_IN_ONE]);
    view_costs_say(line, " ");
    view_costs_say(line, quarters == COSTS_QUARTERS_IN_ONE ? one : many);
}

void view_costs_put(rows *builder, uint8_t key, const view_costs_line *line) {
    rows_text(builder, key, core_buf_str(&line->out));
}

void view_costs_put_words(rows *builder, uint8_t key, const char *words) {
    rows_text(builder, key, core_str_from_cstr(words));
}

void view_costs_put_money(rows *builder, uint8_t key, const char *before, int64_t cents) {
    view_costs_line line;
    view_costs_open(&line);
    view_costs_say(&line, before);
    view_costs_money(&line, cents);
    view_costs_put(builder, key, &line);
}
