#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/tests/schedule_bench.h"

enum { PROP_POSTS = 16, PROP_REVS = 6, PROP_STEPS = 120, PROP_SEEDS = 5 };

typedef struct prop_post {
    uint32_t revision;
    int64_t due_utc;
    uint8_t state;
    uint8_t channel;
    uint8_t fired[PROP_REVS + 1u];
} prop_post;

static schedule_state prop_state;
static schedule_state prop_restarted;
static schedule_tick_result prop_result;
static prop_post prop_model[PROP_POSTS];
static uint64_t rng_state;

static uint64_t rng_next(void) {
    uint64_t value = rng_state;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    rng_state = value;
    return value;
}

static void model_reset(uint64_t seed) {
    rng_state = seed;
    memset(prop_model, 0, sizeof prop_model);
    schedule_init(&prop_state);
    simclock_init(sched_bench_clock(), 1000u);
    simclock_wall_set(sched_bench_clock(), SCHED_BENCH_START_UTC, 0u);
    sched_bench_log_clear();
}

static void log_and_fold(uint16_t kind, const void *payload, uint32_t len, int64_t now_utc) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    head.time_us = now_utc * 1000000;
    (void)schedule_fold(&prop_state, &head, payload);
    (void)sched_bench_record_event(kind, payload, len, head.time_us);
}

static void step_approve(uint32_t idx, int64_t now_utc) {
    editorial_post_approved event;
    if (prop_model[idx].revision >= PROP_REVS) return;
    prop_model[idx].revision += 1u;
    prop_model[idx].state = EDITORIAL_POST_APPROVED_STATE;
    prop_model[idx].due_utc = 0;
    prop_model[idx].channel = 0;
    memset(&event, 0, sizeof event);
    sched_bench_post_id(event.post_id, idx + 1u);
    event.revision = prop_model[idx].revision;
    event.person = 11u;
    event.content_hash[0] = 0x55u;
    log_and_fold(EDITORIAL_POST_APPROVED, &event, sizeof event, now_utc);
}

static void step_schedule(uint32_t idx, int64_t now_utc) {
    editorial_post_scheduled event;
    uint8_t state = prop_model[idx].state;
    int64_t delta = (int64_t)(rng_next() % 120u);
    if (state != EDITORIAL_POST_APPROVED_STATE && state != EDITORIAL_POST_SCHEDULED_STATE) return;
    if (state == EDITORIAL_POST_SCHEDULED_STATE && prop_model[idx].fired[prop_model[idx].revision] != 0) return;
    if (state == EDITORIAL_POST_APPROVED_STATE) prop_model[idx].channel = (uint8_t)((rng_next() % 4u) + 1u);
    prop_model[idx].due_utc = now_utc + delta;
    prop_model[idx].state = EDITORIAL_POST_SCHEDULED_STATE;
    memset(&event, 0, sizeof event);
    sched_bench_post_id(event.post_id, idx + 1u);
    event.revision = prop_model[idx].revision;
    event.channel = prop_model[idx].channel;
    event.due_utc = prop_model[idx].due_utc;
    log_and_fold(EDITORIAL_POST_SCHEDULED, &event, sizeof event, now_utc);
}

static void step_close(uint32_t idx, int64_t now_utc, uint32_t action) {
    uint8_t state = prop_model[idx].state;
    if (state != EDITORIAL_POST_APPROVED_STATE && state != EDITORIAL_POST_SCHEDULED_STATE) return;
    if (action == 2u) {
        editorial_post_stale stale;
        memset(&stale, 0, sizeof stale);
        sched_bench_post_id(stale.post_id, idx + 1u);
        stale.revision = prop_model[idx].revision;
        stale.reason = EDITORIAL_STALE_EVENT_CHANGED;
        prop_model[idx].state = EDITORIAL_POST_STALE_STATE;
        log_and_fold(EDITORIAL_POST_STALE, &stale, sizeof stale, now_utc);
    } else {
        editorial_post_withdrawn withdrawn;
        memset(&withdrawn, 0, sizeof withdrawn);
        sched_bench_post_id(withdrawn.post_id, idx + 1u);
        withdrawn.revision = prop_model[idx].revision;
        withdrawn.person = 7u;
        withdrawn.actor = EDITORIAL_ORIGIN_PERSON;
        withdrawn.reason = EDITORIAL_WITHDRAW_PERSON;
        prop_model[idx].state = EDITORIAL_POST_WITHDRAWN_STATE;
        log_and_fold(EDITORIAL_POST_WITHDRAWN, &withdrawn, sizeof withdrawn, now_utc);
    }
}

static uint32_t find_model_index(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint8_t candidate[EDITORIAL_ID_BYTES];
    for (uint32_t idx = 0u; idx < PROP_POSTS; idx++) {
        sched_bench_post_id(candidate, idx + 1u);
        if (memcmp(candidate, post_id, EDITORIAL_ID_BYTES) == 0) return idx;
    }
    return PROP_POSTS;
}

static void verify_due_item(ctest_t *test, const editorial_pub_due *due, int64_t now_utc) {
    uint8_t key[EDITORIAL_ID_BYTES];
    uint32_t idx = find_model_index(due->post_id);
    CHECK(test, idx < PROP_POSTS);
    if (idx >= PROP_POSTS) return;
    CHECK(test, due->revision == prop_model[idx].revision);
    CHECK_EQ_U64(test, prop_model[idx].state, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK(test, due->due_utc <= now_utc);
    CHECK(test, now_utc - due->due_utc <= 21600);
    CHECK_EQ_U64(test, prop_model[idx].fired[due->revision], 0u);
    CHECK(test, publications_key(due->post_id, due->revision, due->channel, key));
    CHECK_EQ_MEM(test, due->pub_id, 16u, key, 16u);
    prop_model[idx].fired[due->revision] = 1u;
}

static void step_tick(ctest_t *test, int64_t now_utc) {
    clock_tick tick;
    ev_head head;
    sched_bench_advance_s((rng_next() % 40u) + 1u);
    now_utc = sched_bench_now_utc();
    head = sched_bench_tick_head((uint32_t)(now_utc - SCHED_BENCH_START_UTC), &tick);
    CHECK(test, schedule_on_tick(&prop_state, &head, &tick, &prop_result));
    for (uint32_t index = 0u; index < prop_result.due_count; index++) {
        verify_due_item(test, &prop_result.due[index], now_utc);
        log_and_fold(EDITORIAL_PUB_DUE, &prop_result.due[index], sizeof prop_result.due[index], now_utc);
    }
    schedule_fold_tick(&prop_state, &head, &tick);
}

static void step_restart(ctest_t *test) {
    int64_t first_earliest = 0;
    int64_t second_earliest = 0;
    bool first_has;
    bool second_has;
    schedule_init(&prop_restarted);
    CHECK(test, sched_bench_log_replay(&prop_restarted));
    CHECK_EQ_U64(test, schedule_scheduled_count(&prop_restarted), schedule_scheduled_count(&prop_state));
    CHECK_EQ_U64(test, schedule_fired_count(&prop_restarted), schedule_fired_count(&prop_state));
    first_has = schedule_earliest_due(&prop_state, &first_earliest);
    second_has = schedule_earliest_due(&prop_restarted, &second_earliest);
    CHECK(test, first_has == second_has);
    if (first_has && second_has) CHECK_EQ_I64(test, first_earliest, second_earliest);
    memcpy(&prop_state, &prop_restarted, sizeof prop_state);
}

static void test_random_sequences_never_duplicate_or_fire_early(ctest_t *test) {
    for (uint64_t seed = 1u; seed <= PROP_SEEDS; seed++) {
        CHECK(test, sched_bench_open());
        model_reset(0x9E3779B97F4A7C15ULL * seed);
        for (uint32_t step = 0u; step < PROP_STEPS; step++) {
            uint32_t action = (uint32_t)(rng_next() % 7u);
            uint32_t idx = (uint32_t)(rng_next() % PROP_POSTS);
            int64_t now_utc = sched_bench_now_utc();
            if (action == 0u) step_approve(idx, now_utc);
            else if (action == 1u) step_schedule(idx, now_utc);
            else if (action == 2u || action == 3u) step_close(idx, now_utc, action);
            else if (action == 4u || action == 5u) step_tick(test, now_utc);
            else step_restart(test);
        }
    }
}

CTEST_SUITE("schedule_property",
    {"random_sequences_never_duplicate_or_fire_early", test_random_sequences_never_duplicate_or_fire_early})
