#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/tests/schedule_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_HEADER_BYTES = 2, FUZZ_SEED_BYTES = 12, FUZZ_STORED_MAX = 12, FUZZ_TICKS_MAX = 4 };

static schedule_state fuzz_preset_image;
static schedule_state fuzz_refold_image;
static schedule_state fuzz_tick_state;
static schedule_tick_result fuzz_result;

static void require(bool holds) {
    if (!holds) abort();
}

static int64_t pick_time(uint8_t selector) {
    if ((selector & 3u) == 0u) return INT64_MIN;
    if ((selector & 3u) == 1u) return INT64_MAX;
    if ((selector & 3u) == 2u) return -((int64_t)selector * 1000000);
    return (int64_t)selector * 1000000;
}

static void apply_prelude(uint8_t selector) {
    if ((selector % 5u) == 0u) return;
    memcpy(&fuzz_preset_image, sched_bench_state(), sizeof fuzz_preset_image);
    if ((selector % 5u) == 1u) fuzz_preset_image.post_count = UINT32_MAX;
    if ((selector % 5u) == 2u) fuzz_preset_image.fired_count = UINT32_MAX;
    if ((selector % 5u) == 3u) fuzz_preset_image.missed_limit_s = 0u;
    if ((selector % 5u) == 4u) fuzz_preset_image.missed_limit_s = UINT32_MAX;
    require(sched_bench_preset(&fuzz_preset_image));
}

static void fold_stored_post_event(const uint8_t *seed, uint32_t post_num, uint32_t revision) {
    uint8_t choice = seed[0] % 5u;
    if (choice == 0u) {
        editorial_post_approved approved;
        memset(&approved, 0, sizeof approved);
        sched_bench_post_id(approved.post_id, post_num);
        approved.revision = revision;
        approved.person = seed[5];
        (void)sched_bench_record_event(EDITORIAL_POST_APPROVED, &approved, sizeof approved, pick_time(seed[6]));
    } else if (choice == 1u) {
        editorial_post_scheduled scheduled;
        memset(&scheduled, 0, sizeof scheduled);
        sched_bench_post_id(scheduled.post_id, post_num);
        scheduled.revision = revision;
        scheduled.channel = (uint8_t)(seed[4] % 20u);
        scheduled.due_utc = pick_time(seed[5]);
        scheduled.reserved[0] = (seed[7] & 7u) == 0u ? 1u : 0u;
        (void)sched_bench_record_event(EDITORIAL_POST_SCHEDULED, &scheduled, sizeof scheduled, pick_time(seed[6]));
    } else if (choice == 2u) {
        editorial_post_stale stale;
        memset(&stale, 0, sizeof stale);
        sched_bench_post_id(stale.post_id, post_num);
        stale.revision = revision;
        stale.reason = (uint8_t)(seed[4] % 7u);
        (void)sched_bench_record_event(EDITORIAL_POST_STALE, &stale, sizeof stale, pick_time(seed[6]));
    } else {
        (void)sched_bench_withdraw(post_num, revision, (uint8_t)(seed[4] % 3u), (uint8_t)((seed[5] % 4u) + 1u));
    }
}

static void fold_stored_record(const uint8_t *seed) {
    uint32_t post_num = (uint32_t)(seed[1] % 6u) + 1u;
    uint32_t revision = (uint32_t)(seed[2] % 4u);
    if ((seed[0] % 7u) == 6u) {
        editorial_pub_due due;
        memset(&due, 0, sizeof due);
        sched_bench_post_id(due.post_id, post_num);
        due.revision = revision;
        due.channel = (uint8_t)((seed[3] % 16u) + 1u);
        due.mode = (uint8_t)(seed[4] % 4u);
        due.attempt = (uint16_t)(seed[5] % 105u);
        due.due_utc = pick_time(seed[6]);
        (void)publications_key(due.post_id, revision, due.channel, due.pub_id);
        if ((seed[7] & 7u) == 0u) due.pub_id[0] ^= 0xFFu;
        (void)sched_bench_record_event(EDITORIAL_PUB_DUE, &due, sizeof due, pick_time(seed[8]));
        return;
    }
    fold_stored_post_event(seed, post_num, revision);
}

static void deliver_tick(const uint8_t *seed) {
    clock_tick tick = {.at_s = (uint32_t)seed[1] * 10u, .asked_s = seed[2]};
    ev_head head = {.seq = seed[3], .time_us = pick_time(seed[4])};
    schedule_wake wake;
    int64_t earliest = 0;
    require(schedule_on_tick(&fuzz_tick_state, &head, &tick, &fuzz_result));
    require(fuzz_result.due_count <= 16u);
    require(fuzz_result.missed_count <= 16u);
    for (uint32_t index = 0u; index < fuzz_result.missed_count; index++) {
        (void)schedule_mark_missed(&fuzz_tick_state, &fuzz_result.missed[index]);
    }
    schedule_fold_tick(&fuzz_tick_state, &head, &tick);
    require(schedule_scheduled_count(&fuzz_tick_state) <= 2048u);
    (void)schedule_earliest_due(&fuzz_tick_state, &earliest);
    (void)schedule_want_wake(&fuzz_tick_state, &wake);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size < FUZZ_HEADER_BYTES ? 0u : (size - FUZZ_HEADER_BYTES) / FUZZ_SEED_BYTES;
    size_t stored = size == 0u ? 0u : data[0] % (FUZZ_STORED_MAX + 1u);
    bool tick_copied = false;
    require(sched_bench_open());
    if (size > 1u) apply_prelude(data[1]);
    if (count > stored + FUZZ_TICKS_MAX) count = stored + FUZZ_TICKS_MAX;
    for (size_t index = 0u; index < count; index++) {
        const uint8_t *seed = data + FUZZ_HEADER_BYTES + index * FUZZ_SEED_BYTES;
        if (index < stored) {
            fold_stored_record(seed);
            continue;
        }
        if (!tick_copied) {
            memcpy(&fuzz_tick_state, sched_bench_state(), sizeof fuzz_tick_state);
            tick_copied = true;
        }
        deliver_tick(seed);
    }
    if (size <= 1u || (data[1] % 5u) == 0u) {
        memcpy(&fuzz_refold_image, sched_bench_state(), sizeof fuzz_refold_image);
        require(evtest_kit_refold(sched_bench_kit()) == EVTEST_OK);
        require(memcmp(&fuzz_refold_image, sched_bench_state(), sizeof fuzz_refold_image) == 0);
    }
    return 0;
}
