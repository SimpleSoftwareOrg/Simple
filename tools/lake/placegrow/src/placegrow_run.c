#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/lake/placegrow/src/placegrow_internal.h"

enum { ARG_COUNT = 6 };

static bool parse_seeds(const char *text, uint32_t *seeds) {
    core_str_t slice = core_str_from_cstr(text);
    uint64_t parsed = 0;
    if (slice.len > 1 && slice.ptr[0] == '0') return false;
    if (!core_parse_u64(slice, &parsed) || parsed == 0 || parsed > PLACEREPLAY_MOST) return false;
    *seeds = parsed & UINT32_MAX;
    return true;
}

bool placegrow_request_of(int count, char *const *arguments, placegrow_request *request) {
    if (count != ARG_COUNT) return false;
    *request = (placegrow_request){.machines = arguments[1],
                                   .classes = arguments[2],
                                   .jobs = arguments[3],
                                   .choices = arguments[5]};
    return parse_seeds(arguments[4], &request->seeds);
}

static bool run_once(placegrow *work, const placereplay_input *input, uint32_t seed, placereplay_total *total) {
    work->replay.decisions = NULL;
    return placereplay_lay(&work->replay, input, seed) &&
           placereplay_run(&work->replay, PLACEREPLAY_STATISTICS, PLACEREPLAY_LEAST_LOADED, total) == PLACEREPLAY_OK;
}

static bool run_seed(placegrow *work, const placereplay_input *load, const placegrow_choices *choices, uint32_t seed) {
    placereplay_input input = *load;
    for (uint32_t set = 0; set <= choices->choice_count; set++) {
        placereplay_total total;
        placegrow_sample sample;
        if (set > 0) input.machines = &choices->built[set - 1u];
        if (!run_once(work, &input, seed, &total)) return false;
        if (set == 0) placegrow_keep_answers(&work->replay, work->today_answers);
        sample = placegrow_sample_of(&work->replay, &total, work->today_answers);
        placegrow_sum_add(&work->sums[set], &sample, input.seeds);
    }
    work->left_out = work->replay.left_out;
    return true;
}

static bool run_load(placegrow *work, const placereplay_input *base, const placegrow_choices *choices, uint32_t load) {
    placereplay_input input = *base;
    input.copies = placegrow_load_at(load);
    if (input.copies == 1) input.seeds = 1;
    memset(work->sums, 0, sizeof work->sums);
    for (uint32_t seed = 1; seed <= input.seeds; seed++) {
        if (!run_seed(work, &input, choices, seed)) return false;
    }
    for (uint32_t set = 0; set <= choices->choice_count; set++) {
        placegrow_sum_finish(&work->sums[set], input.seeds, set == 0 ? &work->today[load] : &work->rows[set - 1u][load]);
    }
    return true;
}

placegrow_rc placegrow_run(placegrow *work, const placereplay_input *base, const placegrow_choices *choices,
                           const placereplay_out *out) {
    if (base->seeds == 0 || base->seeds > PLACEREPLAY_MOST || base->machines->count > PLACEREPLAY_MACHINES) {
        return PLACEGROW_E_LIMIT;
    }
    for (uint32_t load = 0; load < PLACEGROW_LOADS; load++) {
        if (!run_load(work, base, choices, load)) return PLACEGROW_E_LIMIT;
    }
    for (uint32_t index = 0; index < choices->choice_count; index++) {
        work->verdicts[index] = placegrow_judge_of(work->today, work->rows[index]);
    }
    return placegrow_write_report(work, base, choices, out) ? PLACEGROW_OK : PLACEGROW_E_WRITE;
}
