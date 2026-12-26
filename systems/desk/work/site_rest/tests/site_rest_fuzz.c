#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/site_rest/tests/site_rest_bench.h"

enum {
    SITE_REST_FUZZ_HDR = 2,
    SITE_REST_FUZZ_REC = 24,
    SITE_REST_FUZZ_MAX_STEPS = 24
};

static site_rest_state site_rest_fuzz_state;
static site_rest_state site_rest_fuzz_saved;
static site_rest_item_info site_rest_fuzz_items[16];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void site_rest_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint32_t site_rest_fuzz_u32(const uint8_t *bytes, size_t offset) {
    uint32_t value = 0;
    for (size_t index = 0; index < 4u; index++) {
        value |= (uint32_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static int64_t site_rest_fuzz_i64(const uint8_t *bytes, size_t offset) {
    uint64_t value = 0;
    int64_t signed_val = 0;
    for (size_t index = 0; index < 8u; index++) {
        value |= (uint64_t)bytes[offset + index] << (8u * index);
    }
    memcpy(&signed_val, &value, sizeof signed_val);
    return signed_val;
}

static void site_rest_fuzz_seed_bounds(site_rest_state *state) {
    state->warning_rest_s = UINT32_MAX;
    state->other_rest_s = UINT32_MAX;
    state->run_gap_s = UINT32_MAX;
    state->has_run_gap = 1u;
    state->work_start_min = UINT16_MAX;
    state->work_end_min = UINT16_MAX;
    state->hours_enabled = 1u;
    state->next_site_order = UINT64_MAX;
    state->next_item_order = UINT64_MAX;
}

static void site_rest_fuzz_seed_active(site_rest_state *state) {
    state->has_active_run = 1u;
    state->active_run_id = UINT32_MAX;
    state->run_ring_cursor = UINT32_MAX;
    state->sites[0].used = 1u;
    state->sites[0].has_rest = 1u;
    state->sites[0].rest_until_us = INT64_MAX;
    state->sites[0].has_last_run_end = 1u;
    state->sites[0].last_run_end_us = INT64_MIN;
    state->sites[0].has_warning = 1u;
    state->sites[0].last_warning_time_us = INT64_MAX;
    state->sites[0].last_warning_rest_s = UINT32_MAX;
    state->sites[0].warning_count = 255u;
    state->sites[0].warning_cursor = 255u;
    state->sites[0].rest_length_s = UINT32_MAX;
    state->items[0].used = 1u;
    state->items[0].stop_reason = 255u;
}

static void site_rest_fuzz_seed_extreme(uint8_t mode) {
    memset(&site_rest_fuzz_state, 0, sizeof site_rest_fuzz_state);
    if ((mode & 3u) == 1u) site_rest_fuzz_seed_bounds(&site_rest_fuzz_state);
    if ((mode & 3u) == 2u) site_rest_fuzz_seed_active(&site_rest_fuzz_state);
    site_rest_fuzz_require(site_rest_bench_preset(&site_rest_fuzz_state));
}

static int64_t site_rest_fuzz_later(int64_t time_us, uint32_t minutes) {
    int64_t span_us = (int64_t)minutes * 60 * 1000000;
    return time_us > INT64_MAX - span_us ? INT64_MAX : time_us + span_us;
}

static void site_rest_fuzz_step_control(uint8_t kind, const uint8_t *rec, int64_t time_us) {
    if (kind == 8u) {
        work_site_enabled_set event = {.changed_time_us = time_us, .person_id = site_rest_fuzz_u32(rec, 16),
                                       .enabled = rec[5]};
        site_rest_bench_key(event.site_key, rec[6]);
        (void)site_rest_bench_step_raw(WORK_SITE_ENABLED_SET, &event, sizeof event, time_us);
        return;
    }
    {
        uint32_t minutes = (site_rest_fuzz_u32(rec, 1) % 43200u) + 1u;
        work_site_rested event = {.rest_until_us = site_rest_fuzz_later(time_us, minutes),
                                  .requested_time_us = time_us, .person_id = site_rest_fuzz_u32(rec, 16)};
        site_rest_bench_key(event.site_key, rec[6]);
        (void)site_rest_bench_step_raw(WORK_SITE_RESTED, &event, sizeof event, time_us);
    }
}

static void site_rest_fuzz_step_looking(const uint8_t *rec, int64_t time_us) {
    work_site_looking_set event = {.changed_time_us = time_us, .person_id = site_rest_fuzz_u32(rec, 16),
                                   .released = rec[5], .sender = rec[7]};
    site_rest_bench_key(event.site_key, rec[6]);
    memset(event.site_hash, rec[1], sizeof event.site_hash);
    bool given = event.released == 1u && event.sender == WORK_SENT_BY_HOST && event.person_id != 0u && time_us > 0;
    bool before = site_rest_site_looking(site_rest_bench_state(), event.site_key, event.site_hash);
    if (site_rest_bench_step_raw(WORK_SITE_LOOKING_SET, &event, sizeof event, time_us) == EVTEST_OK) {
        bool after = site_rest_site_looking(site_rest_bench_state(), event.site_key, event.site_hash);
        bool full = site_rest_site_count(site_rest_bench_state()) == (uint32_t)SITE_REST_MAX_SITES;
        site_rest_fuzz_require(!after || given || (before && event.released != 0u));
        site_rest_fuzz_require(after || !given || full);
    }
}

static void site_rest_fuzz_step_more(uint8_t kind, const uint8_t *rec, int64_t time_us) {
    if (kind == 4u) {
        work_site_rest_set event = {.warning_rest_s = site_rest_fuzz_u32(rec, 1),
                                    .other_rest_s = site_rest_fuzz_u32(rec, 16),
                                    .run_gap_s = site_rest_fuzz_u32(rec, 20)};
        (void)site_rest_bench_step_raw(WORK_SITE_REST_SET, &event, sizeof event, time_us);
    } else if (kind == 5u) {
        work_site_hours_set event = {.start_min_utc = (uint16_t)site_rest_fuzz_u32(rec, 1),
                                     .end_min_utc = (uint16_t)site_rest_fuzz_u32(rec, 16),
                                     .enabled = rec[5]};
        (void)site_rest_bench_step_raw(WORK_SITE_HOURS_SET, &event, sizeof event, time_us);
    } else if (kind == 6u) {
        work_person_needed event = {.rest_until_us = time_us, .run_id = site_rest_fuzz_u32(rec, 1),
                                    .stop_reason = rec[5]};
        site_rest_bench_key(event.site_key, rec[6]);
        (void)site_rest_bench_step_raw(WORK_PERSON_NEEDED, &event, sizeof event, time_us);
    } else if (kind == 7u) {
        (void)site_rest_bench_clear(rec[1], site_rest_fuzz_u32(rec, 16), rec[5], time_us);
    } else if (kind == 8u || kind == 9u) {
        site_rest_fuzz_step_control(kind, rec, time_us);
    } else if (kind == 10u) {
        site_rest_fuzz_step_looking(rec, time_us);
    } else {
        (void)site_rest_bench_tick(time_us);
    }
}

static void site_rest_fuzz_step_record(const uint8_t *rec) {
    uint8_t kind = rec[0] % 12u;
    int64_t time_us = site_rest_fuzz_i64(rec, 8);
    if (kind == 0u) {
        (void)site_rest_bench_run_wanted(rec[1], time_us);
    } else if (kind == 1u) {
        (void)site_rest_bench_run_started(site_rest_fuzz_u32(rec, 1), rec[5], time_us);
    } else if (kind == 2u) {
        work_run_ended event = {.run_id = site_rest_fuzz_u32(rec, 1), .result = rec[5],
                                .stop_reason = rec[6], .next_action = rec[7]};
        (void)site_rest_bench_step_raw(WORK_RUN_ENDED, &event, sizeof event, time_us);
    } else if (kind == 3u) {
        (void)site_rest_bench_readback_ended(site_rest_fuzz_u32(rec, 1), rec[5], rec[6], time_us);
    } else {
        site_rest_fuzz_step_more(kind, rec, time_us);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = SITE_REST_FUZZ_HDR;
    uint32_t steps = 0;
    uint8_t probe_key[WORK_HASH_BYTES];
    site_rest_site_info info;
    if (size < SITE_REST_FUZZ_HDR + SITE_REST_FUZZ_REC) return 0;
    site_rest_fuzz_require(site_rest_bench_open());
    site_rest_fuzz_seed_extreme(data[0]);
    while (offset + SITE_REST_FUZZ_REC <= size && steps < SITE_REST_FUZZ_MAX_STEPS) {
        site_rest_fuzz_step_record(data + offset);
        offset += SITE_REST_FUZZ_REC;
        steps += 1u;
    }
    site_rest_bench_key(probe_key, data[1]);
    (void)site_rest_may_start(site_rest_bench_state(), probe_key, INT64_MAX);
    (void)site_rest_may_start(site_rest_bench_state(), probe_key, INT64_MIN);
    (void)site_rest_get_site(site_rest_bench_state(), probe_key, 0, &info);
    (void)site_rest_list_open(site_rest_bench_state(), site_rest_fuzz_items, 16u);
    memcpy(&site_rest_fuzz_saved, site_rest_bench_state(), sizeof site_rest_fuzz_saved);
    site_rest_fuzz_require(evtest_kit_refold(site_rest_bench_kit()) == EVTEST_OK);
    site_rest_fuzz_require(memcmp(&site_rest_fuzz_saved, site_rest_bench_state(),
                                  sizeof site_rest_fuzz_saved) == 0);
    return 0;
}
