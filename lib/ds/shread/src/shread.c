#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

static const shread_word g_words[] = {
    {"[", NULL, "", NULL, shread_ask_step},
    {"basename", "", "", shread_base_ready, shread_base_step},
    {"cat", "n", "", NULL, shread_cat_step},
    {"dirname", "", "", shread_folder_ready, shread_folder_step},
    {"echo", NULL, "", shread_echo_ready, shread_echo_step},
    {"false", "", "", NULL, shread_false_step},
    {"find", NULL, "", shread_find_ready, shread_find_step},
    {"head", "", "nc", shread_head_ready, shread_ends_step},
    {"ls", "la1Rd", "", NULL, shread_list_step},
    {"nl", "", "b", shread_nl_ready, shread_nl_step},
    {"printf", NULL, "", shread_print_ready, shread_print_step},
    {"pwd", "", "", shread_place_ready, shread_place_step},
    {"stat", "", "c", shread_stat_ready, shread_stat_step},
    {"tail", "", "nc", shread_tail_ready, shread_ends_step},
    {"test", NULL, "", NULL, shread_ask_step},
    {"true", "", "", NULL, shread_true_step},
    {"wc", "lwc", "", NULL, shread_count_step},
};

static const shread_word *word_of(core_str_t name) {
    for (size_t index = 0; index < sizeof g_words / sizeof g_words[0]; index++) {
        if (shread_is(name, g_words[index].name)) return &g_words[index];
    }
    return NULL;
}

bool shread_knows(core_str_t word) {
    return word_of(word) != NULL;
}

static bool ready(shread_run *run) {
    if (run->call.count == 0 || run->call.count > SHREAD_WORDS) return false;
    run->word = word_of(run->call.words[0]);
    if (run->word == NULL) return false;
    if (run->word->flags != NULL && !shread_options(run)) return false;
    return run->word->ready == NULL || run->word->ready(run);
}

void shread_begin(shread_run *run, const shread_call *call) {
    memset(run, 0, sizeof *run);
    run->call = *call;
    run->operands.index = 1;
    run->not_ours = !ready(run);
}

static bool flush(shread_run *run, shread_text *into) {
    while (run->piece < run->pieces) {
        core_str_t *text = &run->queue[run->piece];
        size_t count = text->len;
        if (count > run->left) count = run->left;
        if (count > into->most - into->length) count = into->most - into->length;
        if (count != 0) {
            memcpy(into->bytes + into->length, text->ptr, count);
            *text = shread_behind(*text, count);
        }
        into->length += count;
        run->left -= count;
        if (text->len != 0) return false;
        run->piece++;
    }
    return true;
}

static void step(shread_run *run) {
    run->piece = 0;
    run->pieces = 0;
    run->scratch_used = 0;
    run->to_errors = false;
    run->word->step(run);
    shread_spend(run, SHREAD_STEP);
}

shread_answer shread_turn(shread_run *run, size_t budget, shread_text *output, shread_text *errors) {
    run->left = budget != 0 ? budget : 1u;
    while (!run->not_ours) {
        if (!flush(run, run->to_errors ? errors : output)) return run->left == 0 ? SHREAD_MORE : SHREAD_FULL;
        if (run->finished) return SHREAD_DONE;
        if (run->left == 0) return SHREAD_MORE;
        step(run);
    }
    return SHREAD_NOT_OURS;
}
