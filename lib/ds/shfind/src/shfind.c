#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

static void (*const g_steps[])(shfind_run *run) = {[SHFIND_OPERAND] = shfind_operand_step,
    [SHFIND_WALK] = shfind_walk_step,
    [SHFIND_CHECK] = shfind_check_step,
    [SHFIND_SEARCH] = shfind_search_step,
    [SHFIND_BEHIND] = shfind_behind_step,
    [SHFIND_LEAD] = shfind_lead_step,
    [SHFIND_SHOW] = shfind_show_step,
    [SHFIND_PARTS] = shfind_parts_step,
    [SHFIND_CLOSE] = shfind_close_step,
    [SHFIND_HELP] = shfind_help_step};

bool shfind_knows(core_str_t word) {
    return shfind_is(word, "grep") || shfind_is(word, "rg");
}

static bool selects_nothing(const shfind_run *run) {
    bool all_left_out = run->pattern.length == 0 && shfind_has(run, SHFIND_INVERT) && !shfind_has(run, SHFIND_WORD | SHFIND_LINE);
    return (run->options.most == 0 || all_left_out) && !shfind_has(run, SHFIND_WITHOUT);
}

static bool ready(shfind_run *run) {
    if (run->call.count == 0 || run->call.count > SHFIND_WORDS || !shfind_knows(run->call.words[0])) return false;
    run->ripgrep = shfind_is(run->call.words[0], "rg");
    if (!shfind_read_options(run)) return false;
    if (shfind_has(run, SHFIND_ASKS_HELP)) {
        run->stage = SHFIND_HELP;
        return true;
    }
    if (!shfind_has(run, SHFIND_FILES) && !shfind_make_pattern(run)) return false;
    run->finished = selects_nothing(run);
    run->exit_code = run->finished ? 1 : 0;
    return true;
}

void shfind_begin(shfind_run *run, const shfind_call *call) {
    memset(run, 0, sizeof *run);
    run->call = *call;
    run->not_ours = !ready(run);
}

static bool flush(shfind_run *run, shfind_text *into) {
    while (run->piece < run->pieces) {
        core_str_t *text = &run->queue[run->piece];
        size_t count = text->len;
        if (count > run->left) count = run->left;
        if (count > into->most - into->length) count = into->most - into->length;
        if (count != 0) {
            memcpy(into->bytes + into->length, text->ptr, count);
            *text = shfind_behind(*text, count);
        }
        into->length += count;
        run->left -= count;
        if (text->len != 0) return false;
        run->piece++;
    }
    return true;
}

static void step(shfind_run *run) {
    run->piece = 0;
    run->pieces = 0;
    run->to_errors = false;
    g_steps[run->stage](run);
    shfind_spend(run, SHFIND_STEP);
}

shfind_answer shfind_turn(shfind_run *run, size_t budget, shfind_text *output, shfind_text *errors) {
    run->left = budget != 0 ? budget : 1u;
    while (!run->not_ours) {
        if (!flush(run, run->to_errors ? errors : output)) return run->left == 0 ? SHFIND_MORE : SHFIND_FULL;
        if (run->finished) return SHFIND_DONE;
        if (run->left == 0) return SHFIND_MORE;
        step(run);
    }
    return SHFIND_NOT_OURS;
}
