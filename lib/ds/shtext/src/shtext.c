#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"

static const shtext_word g_words[] = {
    {"cut", "", "bcdf", shtext_cut_take, shtext_cut_ready, shtext_cut_step},
    {"paste", "s", "d", shtext_paste_take, shtext_paste_ready, shtext_paste_step},
    {"rev", "", "", NULL, shtext_rev_ready, shtext_rev_step},
    {"sed", "nEri", "e", shtext_sed_take, shtext_sed_ready, shtext_sed_step},
    {"sort", "nruh", "kt", shtext_sort_take, shtext_sort_ready, shtext_sort_step},
    {"tac", "", "", NULL, shtext_tac_ready, shtext_tac_step},
    {"tr", "cds", "", NULL, shtext_tr_ready, shtext_tr_step},
    {"uniq", "cdu", "", NULL, shtext_uniq_ready, shtext_uniq_step},
};

static const shtext_word *word_of(core_str_t name) {
    for (size_t index = 0; index < sizeof g_words / sizeof g_words[0]; index++) {
        if (shtext_is(name, g_words[index].name)) return &g_words[index];
    }
    return NULL;
}

bool shtext_knows(core_str_t word) {
    return word_of(word) != NULL;
}

static bool ready(shtext_run *run) {
    if (run->call.count == 0 || run->call.count > SHTEXT_WORDS) return false;
    if (run->call.memory == NULL || run->call.matcher == NULL) return false;
    run->word = word_of(run->call.words[0]);
    if (run->word == NULL || !shtext_options(run)) return false;
    return run->word->ready == NULL || run->word->ready(run);
}

void shtext_begin(shtext_run *run, const shtext_call *call) {
    memset(run, 0, sizeof *run);
    run->call = *call;
    run->not_ours = !ready(run);
}

static bool flush(shtext_run *run, shtext_text *into) {
    while (run->piece < run->pieces) {
        core_str_t *text = &run->queue[run->piece];
        size_t count = text->len;
        if (count > run->left) count = run->left;
        if (count > into->most - into->length) count = into->most - into->length;
        if (count != 0) {
            memcpy(into->bytes + into->length, text->ptr, count);
            *text = shtext_behind(*text, count);
        }
        into->length += count;
        run->left -= count;
        if (text->len != 0) return false;
        run->piece++;
    }
    return true;
}

static void step(shtext_run *run) {
    run->piece = 0;
    run->pieces = 0;
    run->scratch_used = 0;
    run->to_errors = false;
    if (run->opened < run->file_count) {
        shtext_open_file(run);
    } else {
        run->word->step(run);
    }
    shtext_spend(run, SHTEXT_STEP);
}

shtext_answer shtext_turn(shtext_run *run, size_t budget, shtext_text *output, shtext_text *errors) {
    run->left = budget != 0 ? budget : 1u;
    while (!run->not_ours) {
        if (!flush(run, run->to_errors ? errors : output)) return run->left == 0 ? SHTEXT_MORE : SHTEXT_FULL;
        if (run->file_ready) {
            run->file_ready = false;
            return SHTEXT_FILE;
        }
        if (run->finished) return SHTEXT_DONE;
        if (run->left == 0) return SHTEXT_MORE;
        step(run);
    }
    return SHTEXT_NOT_OURS;
}
