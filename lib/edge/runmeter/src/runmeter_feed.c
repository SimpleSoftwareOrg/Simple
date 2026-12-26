#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/edge/runmeter/src/runmeter_inner.h"

static bool line_begin(runmeter *meter) {
    jpull_limits_t limits = {JPULL_DEPTH_CAP, SIZE_MAX, true};
    runmeter_path_begin(meter);
    meter->begun = false;
    return jpull_init(&meter->pull, meter->scratch, sizeof meter->scratch, &limits);
}

static bool line_pulled(runmeter *meter, core_str_t piece, bool last) {
    jpull_tok_t token;
    jpull_kind_t kind;
    if (!jpull_feed(&meter->pull, piece, last)) return false;
    for (kind = jpull_next(&meter->pull, &token); kind < JP_END; kind = jpull_next(&meter->pull, &token)) {
        runmeter_path_token(meter, &token);
    }
    return kind == JP_END;
}

static bool piece_taken(runmeter *meter, core_str_t piece, bool last, runmeter_amount *amount) {
    bool whole = line_pulled(meter, piece, last);
    bool found;
    meter->begun = meter->begun || core_str_trim(piece).len > 0u;
    if (!last) return false;
    whole = whole && !meter->twice;
    meter->broken += meter->begun && !whole ? 1u : 0u;
    found = whole && runmeter_line(meter, amount);
    if (!line_begin(meter)) meter->over = true;
    return found;
}

static bool run_usable(const runmeter_run *run, const runmeter_form **form) {
    if (run == NULL || run->row == NULL) return false;
    *form = runmeter_form_of(run->row);
    if (*form == NULL || run->model.len > RUNMETER_MODEL_MAX) return false;
    if (run->price_count > 0u && run->prices == NULL) return false;
    return run->model.len == 0u || run->model.ptr != NULL;
}

bool runmeter_begin(runmeter *meter, const runmeter_run *run) {
    const runmeter_form *form = NULL;
    if (meter == NULL) return false;
    memset(meter, 0, sizeof *meter);
    meter->over = true;
    if (!run_usable(run, &form)) return false;
    meter->form = form;
    meter->run = *run;
    meter->total = run->past.told;
    meter->steps = run->past.steps;
    meter->all_told = true;
    meter->model_len = run->model.len;
    if (run->model.len > 0u) memcpy(meter->model, run->model.ptr, run->model.len);
    meter->over = !line_begin(meter);
    return !meter->over;
}

bool runmeter_feed(runmeter *meter, core_str_t *rest, runmeter_amount *amount) {
    bool found = false;
    if (meter == NULL || rest == NULL || amount == NULL) return false;
    *amount = (runmeter_amount){0};
    if (meter->over || rest->ptr == NULL) return false;
    while (!found && rest->len > 0u) {
        core_str_t piece;
        core_str_t after;
        bool last = core_str_split_once(*rest, core_str_from_cstr("\n"), &piece, &after);
        *rest = after;
        found = piece_taken(meter, piece, last, amount);
    }
    if (!found) *amount = (runmeter_amount){0};
    return found;
}

runmeter_end runmeter_finish(runmeter *meter, runmeter_amount *amount) {
    if (meter == NULL || amount == NULL) return RUNMETER_OVER;
    *amount = (runmeter_amount){0};
    if (meter->over) return RUNMETER_OVER;
    if (meter->begun && piece_taken(meter, (core_str_t){NULL, 0}, true, amount)) return RUNMETER_ANSWER;
    meter->over = true;
    *amount = (runmeter_amount){0};
    return runmeter_whole(meter, amount) ? RUNMETER_WHOLE : RUNMETER_NO_WHOLE;
}

runmeter_past runmeter_past_of(const runmeter *meter) {
    return (runmeter_past){meter->steps, meter->total};
}
