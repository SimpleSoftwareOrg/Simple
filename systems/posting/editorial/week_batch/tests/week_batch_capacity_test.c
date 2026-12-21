#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_batch/week_batch.h"

static week_batch_state week_batch_capacity_state;

static bool week_batch_capacity_fold_released(uint32_t index) {
    editorial_week_batch_released event;
    ev_head head;
    memset(&event, 0, sizeof event);
    memset(&head, 0, sizeof head);
    event.week_day = (int32_t)(index / 4u);
    event.total = 2u;
    event.left_out = 0u;
    event.channel = (uint8_t)((index % 4u) + 1u);
    head.kind = EDITORIAL_WEEK_BATCH_RELEASED;
    head.len = (uint32_t)sizeof event;
    return week_batch_fold(&week_batch_capacity_state, &head, &event);
}

static void t_week_batch_capacity_limits_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(week_batch_record), 8);
    CHECK_EQ_U64(test, sizeof(week_batch_state), 16400);
    CHECK_EQ_U64(test, WEEK_BATCH_CAP, 2048);
    CHECK_EQ_U64(test, WEEK_BATCH_EMIT_MAX, 16);
    CHECK_EQ_U64(test, WEEK_BATCH_RECORD_BYTES, 8);
}

static void t_week_batch_records_cap_at_2048(ctest_t *test) {
    editorial_week_batch_released extra = {.week_day = 10000, .total = 1, .left_out = 0, .channel = 1};
    ev_head head;
    week_batch_init(&week_batch_capacity_state);
    for (uint32_t index = 0u; index < 2048u; index++) {
        CHECK(test, week_batch_capacity_fold_released(index));
    }
    CHECK_EQ_U64(test, week_batch_count(&week_batch_capacity_state), 2048);
    memset(&head, 0, sizeof head);
    head.kind = EDITORIAL_WEEK_BATCH_RELEASED;
    head.len = (uint32_t)sizeof extra;
    CHECK(test, !week_batch_fold(&week_batch_capacity_state, &head, &extra));
    CHECK_EQ_U64(test, week_batch_count(&week_batch_capacity_state), 2048);
    CHECK_EQ_U64(test, week_batch_unapplied(&week_batch_capacity_state), 1);
}

static void t_week_batch_invalid_release_is_ignored(ctest_t *test) {
    editorial_week_batch_released event = {.week_day = 100, .total = 1, .left_out = 0, .channel = 1};
    ev_head head;
    week_batch_init(&week_batch_capacity_state);
    memset(&head, 0, sizeof head);
    head.kind = EDITORIAL_WEEK_BATCH_RELEASED;
    head.len = (uint32_t)sizeof event;
    CHECK(test, week_batch_fold(&week_batch_capacity_state, &head, &event));
    CHECK(test, week_batch_is_released(&week_batch_capacity_state, 1u, 100));
    event.reserved[0] = 1u;
    CHECK(test, !week_batch_fold(&week_batch_capacity_state, &head, &event));
    CHECK_EQ_U64(test, week_batch_unapplied(&week_batch_capacity_state), 1);
}

CTEST_SUITE("week_batch_capacity",
            {"limits_are_pinned", t_week_batch_capacity_limits_are_pinned},
            {"records_cap_at_2048", t_week_batch_records_cap_at_2048},
            {"invalid_release_is_ignored", t_week_batch_invalid_release_is_ignored})
