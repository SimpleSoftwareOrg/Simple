#include "tools/landaudit/src/landaudit_internal.h"

#include <string.h>

uint64_t landaudit_commit_day(const landaudit_commit *entry) {
    return entry->time_s / LANDAUDIT_SECONDS_IN_DAY;
}

uint64_t landaudit_record_day(const landaudit_record *entry) {
    return entry->landed_s / LANDAUDIT_SECONDS_IN_DAY;
}

void landaudit_sort_u64(uint64_t *values, uint32_t count) {
    for (uint32_t outer = 1u; outer < count; outer++) {
        uint64_t key = values[outer];
        uint32_t inner = outer;
        while (inner > 0u && values[inner - 1u] > key) {
            values[inner] = values[inner - 1u];
            inner -= 1u;
        }
        values[inner] = key;
    }
}

static landaudit_day *get_or_add_day(landaudit_state *state, uint64_t day_index) {
    for (uint32_t index = 0u; index < state->day_count; index++) {
        if (state->days[index].day_index == day_index) {
            return &state->days[index];
        }
    }
    if (state->day_count >= LANDAUDIT_DAYS_MOST) {
        state->days_overflow = true;
        return NULL;
    }
    landaudit_day *slot = &state->days[state->day_count];
    memset(slot, 0, sizeof *slot);
    slot->day_index = day_index;
    state->day_count += 1u;
    return slot;
}

static void sort_days(landaudit_state *state) {
    for (uint32_t outer = 1u; outer < state->day_count; outer++) {
        landaudit_day key = state->days[outer];
        uint32_t inner = outer;
        while (inner > 0u && state->days[inner - 1u].day_index > key.day_index) {
            state->days[inner] = state->days[inner - 1u];
            inner -= 1u;
        }
        state->days[inner] = key;
    }
}

landaudit_stats landaudit_compute_stats(uint64_t *values, uint32_t count) {
    landaudit_stats stats = {0u, 0u, 0u};
    if (count == 0u) return stats;
    landaudit_sort_u64(values, count);
    uint32_t p50_idx = (count - 1u) / 2u;
    uint32_t p90_rank = (count * 90u + 99u) / 100u;
    uint32_t p90_idx = p90_rank > 0u ? p90_rank - 1u : 0u;
    if (p90_idx >= count) p90_idx = count - 1u;
    stats.count = count;
    stats.p50 = values[p50_idx];
    stats.p90 = values[p90_idx];
    return stats;
}

static uint32_t collect_samples(landaudit_state *state, uint64_t filter_day, bool filter_active,
                                landaudit_metric metric) {
    uint32_t count = 0u;
    for (uint32_t index = 0u; index < state->record_count; index++) {
        const landaudit_record *rec = &state->records[index];
        if (rec->duplicate || !rec->has_offered) continue;
        if (filter_active && landaudit_record_day(rec) != filter_day) continue;
        if (metric == LANDAUDIT_METRIC_LANDED) {
            state->samples[count] = rec->landed_s - rec->offered_s;
            count += 1u;
        } else if (rec->has_good) {
            state->samples[count] = rec->good_s - rec->offered_s;
            count += 1u;
        }
    }
    return count;
}

static bool populate_sample_days(landaudit_state *state) {
    for (uint32_t index = 0u; index < state->record_count; index++) {
        const landaudit_record *rec = &state->records[index];
        if (rec->duplicate || !rec->has_offered) continue;
        if (get_or_add_day(state, landaudit_record_day(rec)) == NULL) return false;
    }
    return true;
}

static bool populate_day_counts(landaudit_state *state) {
    for (uint32_t index = 0u; index < state->group_count; index++) {
        const landaudit_group *group = &state->groups[index];
        if (!landaudit_group_is_complete(group)) continue;
        landaudit_day *day = get_or_add_day(state, landaudit_commit_day(&state->commits[group->final_idx]));
        if (day == NULL) return false;
        day->landings += 1u;
    }
    for (uint32_t index = 0u; index < state->finding_count; index++) {
        landaudit_day *day = get_or_add_day(state, state->findings[index].day_index);
        if (day == NULL) return false;
        day->findings += 1u;
    }
    return populate_sample_days(state);
}

static void populate_total_stats(landaudit_state *state) {
    uint32_t all_landed = collect_samples(state, 0u, false, LANDAUDIT_METRIC_LANDED);
    state->total_times[LANDAUDIT_METRIC_LANDED] = landaudit_compute_stats(state->samples, all_landed);
    uint32_t all_good = collect_samples(state, 0u, false, LANDAUDIT_METRIC_GOOD);
    state->total_times[LANDAUDIT_METRIC_GOOD] = landaudit_compute_stats(state->samples, all_good);
    if (state->has_old_times) {
        state->total_old[LANDAUDIT_METRIC_LANDED] = landaudit_compute_stats(
            state->old_times[LANDAUDIT_METRIC_LANDED], state->old_count[LANDAUDIT_METRIC_LANDED]);
        state->total_old[LANDAUDIT_METRIC_GOOD] =
            landaudit_compute_stats(state->old_times[LANDAUDIT_METRIC_GOOD], state->old_count[LANDAUDIT_METRIC_GOOD]);
    }
}

static bool populate_days_and_stats(landaudit_state *state) {
    if (!populate_day_counts(state)) return false;
    sort_days(state);
    for (uint32_t index = 0u; index < state->day_count; index++) {
        landaudit_day *day = &state->days[index];
        uint32_t landed_num = collect_samples(state, day->day_index, true, LANDAUDIT_METRIC_LANDED);
        day->times[LANDAUDIT_METRIC_LANDED] = landaudit_compute_stats(state->samples, landed_num);
        uint32_t good_num = collect_samples(state, day->day_index, true, LANDAUDIT_METRIC_GOOD);
        day->times[LANDAUDIT_METRIC_GOOD] = landaudit_compute_stats(state->samples, good_num);
    }
    populate_total_stats(state);
    return true;
}

static void compute_clean_days(landaudit_state *state) {
    uint32_t streak = 0u;
    uint32_t index = state->day_count;
    while (index > 0u) {
        index -= 1u;
        if (state->days[index].landings == 0u && state->days[index].findings == 0u) continue;
        if (state->days[index].findings != 0u) {
            break;
        }
        streak += 1u;
    }
    state->clean_days = streak;
}

bool landaudit_count_days(landaudit_state *state) {
    if (!populate_days_and_stats(state)) return false;
    compute_clean_days(state);
    return true;
}
