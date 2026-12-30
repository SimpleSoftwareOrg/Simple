#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_ask/src/costs_ask_part.h"

enum { COSTS_ASK_OFFSET_MAX = 100000 };

void costs_ask_list(costs_ask_work *work) {
    static const char *const names[] = {"line", "skip_rows"};
    args_field field = {.name = "skip_rows", .wrong = "skip_rows: a whole number from 0.", .low = 0, .high = COSTS_ASK_OFFSET_MAX};
    costs_words_from from = {.book = work->input->book, .venue = work->input->venue, .day = work->input->today};
    int64_t offset = 0;
    if (!costs_ask_known(work, names, sizeof names / sizeof names[0])) return;
    (void)args_i64(work->input->reader, &field, &offset);
    if (args_value(work->input->reader, "line") != NULL) {
        from.line = costs_ask_line(work, "line");
        if (from.line == 0) return;
    }
    if (args_failing(work->input->reader)) return;
    from.offset = (offset & INT32_MAX);
    work->plan->outcome = MONEY_OUTCOME_READ;
    core_buf_truncate(work->text, 0);
    costs_words_list(work->text, &from);
}
