#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/freshrule/freshrule.h"
#include "lib/ds/freshrule/src/freshrule_internal.h"

static bool has_result(freshrule_said said) {
    return said == FRESHRULE_GREEN || said == FRESHRULE_RED;
}

static uint64_t next_of(const freshrule_list *list, uint32_t place) {
    return place < list->count ? list->targets[place].target : UINT64_MAX;
}

static freshrule_said take(const freshrule_list *list, uint32_t *place, uint64_t target) {
    freshrule_said said = FRESHRULE_NO_RESULT;
    if (*place < list->count && list->targets[*place].target == target) {
        said = list->targets[*place].said;
        (*place)++;
    }
    return said;
}

static void enter(freshrule_result *result, const freshrule_difference *pair) {
    if (!has_result(pair->fresh)) result->without_fresh++;
    if (!has_result(pair->stored)) result->without_stored++;
    if (!has_result(pair->fresh) || !has_result(pair->stored)) return;
    result->compared++;
    if (pair->fresh == pair->stored) return;
    if (result->different < FRESHRULE_LISTED) result->differences[result->different] = *pair;
    result->different++;
}

void freshrule_compare(const freshrule_night *night, freshrule_result *result) {
    const freshrule_list *fresh = &night->fresh.list;
    const freshrule_list *stored = &night->stored.list;
    uint32_t fresh_place = 0;
    uint32_t stored_place = 0;
    while (fresh_place < fresh->count || stored_place < stored->count) {
        uint64_t left = next_of(fresh, fresh_place);
        uint64_t right = next_of(stored, stored_place);
        freshrule_difference pair = {.target = left < right ? left : right};
        pair.fresh = take(fresh, &fresh_place, pair.target);
        pair.stored = take(stored, &stored_place, pair.target);
        enter(result, &pair);
    }
}

static bool shows(const freshrule_list *run, const freshrule_difference *difference) {
    for (uint32_t index = 0; index < run->count; index++) {
        const freshrule_target *row = &run->targets[index];
        if (row->target == difference->target && row->said == difference->stored) return true;
    }
    return false;
}

void freshrule_mark(const freshrule_night *night, freshrule_result *result) {
    uint32_t listed = result->different < FRESHRULE_LISTED ? result->different : FRESHRULE_LISTED;
    uint32_t runs = night->run_count < FRESHRULE_RUNS ? night->run_count : FRESHRULE_RUNS;
    for (uint32_t index = 0; index < listed; index++) {
        freshrule_difference *difference = &result->differences[index];
        for (uint32_t run = 0; run < runs; run++) {
            if (shows(&night->runs[run], difference)) difference->unsteady = true;
        }
        if (difference->unsteady) result->unsteady++;
    }
}
