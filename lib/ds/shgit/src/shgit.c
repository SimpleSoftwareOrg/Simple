#include <string.h>

#include "lib/ds/shgit/src/shgit_internal.h"

static bool is_known_name(core_str_t word) {
    static const char *const names[] = {"git", "gh", "buck2", "make", "docker", "ssh", "curl"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (shgit_is(word, names[index])) return true;
    }
    return shgit_is_buck(word);
}

bool shgit_knows(core_str_t word) {
    return is_known_name(word);
}

void shgit_begin(shgit_run *run, const shgit_call *call) {
    memset(run, 0, sizeof *run);
    run->call = *call;
    if (call->memory != NULL) call->memory->count = 0;
    run->not_ours = !shgit_parse(run);
}

static bool flush(shgit_run *run, shgit_text *into) {
    while (run->piece < run->pieces) {
        core_str_t *text = &run->queue[run->piece];
        size_t count = text->len;
        if (count > run->left) count = run->left;
        if (count > into->most - into->length) count = into->most - into->length;
        if (count != 0) {
            memcpy(into->bytes + into->length, text->ptr, count);
            *text = shgit_behind(*text, count);
        }
        into->length += count;
        run->left -= count;
        if (text->len != 0) return false;
        run->piece++;
    }
    return true;
}

static void step_print(shgit_run *run) {
    if (run->ask.verb == SHGIT_DIFF && run->ask.look == SHGIT_WHOLE) {
        shgit_print_step(run);
        return;
    }
    if (run->ask.verb == SHGIT_DIFF && run->ask.look == SHGIT_STAT) {
        shgit_stat_print_step(run);
        return;
    }
    shgit_list_step(run);
}

static void step_after_walk(shgit_run *run) {
    if (run->stage == SHGIT_SORT) {
        shgit_sort(run->call.memory);
        run->at = 0;
        run->stage = run->ask.verb == SHGIT_BACK || run->ask.look == SHGIT_STAT ? SHGIT_COUNT : SHGIT_PRINT;
        return;
    }
    if (run->stage == SHGIT_COUNT) {
        if (run->ask.verb == SHGIT_BACK) shgit_back_count_step(run);
        else shgit_stat_count_step(run);
        return;
    }
    if (run->stage == SHGIT_PRINT) step_print(run);
    else run->finished = true;
}

static void step_stage(shgit_run *run) {
    if (run->stage == SHGIT_CHECK) {
        shgit_check_step(run);
        return;
    }
    if (run->stage == SHGIT_WALK_WORK) {
        shgit_table_work_step(run);
        return;
    }
    if (run->stage == SHGIT_WALK_BASE) {
        shgit_table_base_step(run);
        return;
    }
    step_after_walk(run);
}

static void step(shgit_run *run) {
    run->piece = 0;
    run->pieces = 0;
    run->scratch_used = 0;
    run->to_errors = false;
    step_stage(run);
    shgit_spend(run, SHGIT_STEP);
}

shgit_answer shgit_turn(shgit_run *run, size_t budget, shgit_text *output, shgit_text *errors) {
    run->left = budget != 0 ? budget : 1u;
    while (!run->not_ours) {
        if (!flush(run, run->to_errors ? errors : output)) return run->left == 0 ? SHGIT_MORE : SHGIT_FULL;
        if (run->finished) return SHGIT_DONE;
        if (run->left == 0) return SHGIT_MORE;
        step(run);
    }
    return SHGIT_NOT_OURS;
}
