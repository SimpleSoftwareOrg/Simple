#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/wholeask/src/wholeask_internal.h"
#include "lib/ds/wholeask/wholeask.h"

static uint64_t sum_of(uint64_t left, uint64_t right) {
    return right > UINT64_MAX - left ? UINT64_MAX : left + right;
}

static uint64_t most_of(uint64_t left, uint64_t right) {
    return left > right ? left : right;
}

bool wholeask_counts(buildask_judged judged) {
    return judged.verdict == BUILDASK_GREEN || judged.verdict == BUILDASK_RED;
}

static void add_costs(buildask_answer *into, const buildask_answer *part) {
    bool first = into->engine_class == 0;
    into->machine = first || into->machine == part->machine ? part->machine : 0;
    into->level = first || part->level < into->level ? part->level : into->level;
    into->engine_class = part->engine_class;
    into->waited_ms = most_of(into->waited_ms, part->waited_ms);
    into->ended_ms = most_of(into->ended_ms, part->ended_ms);
    into->peak_bytes = most_of(into->peak_bytes, part->peak_bytes);
}

static void add_reds(buildask_answer *into, const buildask_answer *part) {
    uint64_t place = into->red;
    for (uint64_t row = 0; row < part->red && row < BUILDASK_REDS && place < BUILDASK_REDS; row++) {
        into->reds[place] = part->reds[row];
        place++;
    }
    into->red = sum_of(into->red, part->red);
    if (part->first_red_ms != 0 && (into->first_red_ms == 0 || part->first_red_ms < into->first_red_ms)) into->first_red_ms = part->first_red_ms;
}

static void add_counts(buildask_answer *into, const buildask_answer *part) {
    into->covered = sum_of(into->covered, part->covered);
    into->ran = sum_of(into->ran, part->ran);
    into->stored = sum_of(into->stored, part->stored);
    add_reds(into, part);
    if (part->touched > into->touched) {
        into->touched = part->touched;
        memcpy(into->touched_names, part->touched_names, sizeof into->touched_names);
    }
}

static uint32_t part_with_checks(const wholeask_answers *answers, const buildask_judged *judged, uint32_t parts) {
    for (uint32_t part = 0; part < parts; part++) {
        if (judged[part].verdict == BUILDASK_RED && answers->parts[part]->red == 0) return part;
    }
    return 0;
}

static void take_checks(buildask_answer *into, const buildask_answer *part) {
    into->check_count = part->check_count;
    memcpy(into->checks, part->checks, sizeof into->checks);
}

void wholeask_sum(const wholeask_answers *answers, const buildask_judged *judged, uint32_t parts, buildask_answer *into) {
    uint32_t checked = part_with_checks(answers, judged, parts);
    for (uint32_t part = 0; part < parts; part++) {
        if (judged[part].verdict != BUILDASK_NOT_PROVEN) add_costs(into, answers->parts[part]);
        if (wholeask_counts(judged[part])) add_counts(into, answers->parts[part]);
    }
    if (wholeask_counts(judged[checked])) take_checks(into, answers->parts[checked]);
    if (wholeask_counts(judged[0])) into->not_covered = answers->parts[0]->not_covered;
}
