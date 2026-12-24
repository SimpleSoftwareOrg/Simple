#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_batch/tests/week_batch_bench.h"
#include "systems/posting/editorial/week_batch/week_batch.h"

static const int64_t week_batch_query_start = (int64_t)20619 * 86400;

static posts_state week_batch_query_posts_state;
static rules_state week_batch_query_rules_state;
static week_batch_state week_batch_query_batch_state;

static const week_batch_counts week_batch_query_counts_zero = {.approved = 0u, .total = 0u, .blocking = 0u,
                                                                .reserved = 0u};
static const week_batch_counts week_batch_query_counts_sentinel = {.approved = 7u, .total = 7u, .blocking = 7u,
                                                                     .reserved = 7u};
static const week_batch_counts week_batch_query_counts_unblocked = {.approved = 1u, .total = 1u, .blocking = 0u,
                                                                      .reserved = 0u};
static const week_batch_counts week_batch_query_counts_released = {.approved = 1u, .total = 2u, .blocking = 1u,
                                                                     .reserved = 0u};
static const week_batch_counts week_batch_query_counts_held = {.approved = 2u, .total = 3u, .blocking = 1u,
                                                                 .reserved = 0u};
static const week_batch_counts week_batch_query_counts_group = {.approved = 2u, .total = 4u, .blocking = 2u,
                                                                  .reserved = 0u};

static void week_batch_query_reset(void) {
    posts_init(&week_batch_query_posts_state);
    rules_state_init(&week_batch_query_rules_state);
    week_batch_init(&week_batch_query_batch_state);
}

static void week_batch_query_enable_rule(ctest_t *test, uint8_t channel) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    CHECK_EQ_U64(test, rules_apply_zone(&week_batch_query_rules_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_week_batch(&week_batch_query_rules_state, channel, 1u), RULES_OK);
}

static void week_batch_query_zone(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    CHECK_EQ_U64(test, rules_apply_zone(&week_batch_query_rules_state, &zone), RULES_OK);
}

static const posts_entry *week_batch_query_add_post(uint32_t number, uint8_t channel, uint8_t state,
                                                    int64_t event_start) {
    uint32_t slot = week_batch_query_posts_state.count;
    posts_entry *entry = &week_batch_query_posts_state.entries[slot];
    memset(entry, 0, sizeof *entry);
    week_batch_bench_post_id(entry->post_id, number);
    entry->channel = channel;
    entry->state = state;
    entry->event_start_utc = event_start;
    entry->revision = 1u;
    entry->updated_us = 1000000;
    week_batch_query_posts_state.count = slot + 1u;
    return entry;
}

static week_batch_query week_batch_query_make(const uint8_t *post_id) {
    week_batch_query query = {.posts = &week_batch_query_posts_state, .rules = &week_batch_query_rules_state,
                              .batch = &week_batch_query_batch_state, .post_id = post_id};
    return query;
}

static bool week_batch_query_release(uint8_t channel, int32_t week_day, uint16_t total, uint16_t left_out) {
    editorial_week_batch_released event;
    ev_head head;
    memset(&event, 0, sizeof event);
    memset(&head, 0, sizeof head);
    event.week_day = week_day;
    event.total = total;
    event.left_out = left_out;
    event.channel = channel;
    head.kind = EDITORIAL_WEEK_BATCH_RELEASED;
    head.len = 12u;
    return week_batch_fold(&week_batch_query_batch_state, &head, &event);
}

static void week_batch_query_check_counts(ctest_t *test, const week_batch_counts *counts,
                                          const week_batch_counts *expected) {
    CHECK_EQ_U64(test, counts->approved, expected->approved);
    CHECK_EQ_U64(test, counts->total, expected->total);
    CHECK_EQ_U64(test, counts->blocking, expected->blocking);
    CHECK_EQ_U64(test, counts->reserved, expected->reserved);
}

static void week_batch_query_check_sentinel(ctest_t *test, const week_batch_counts *counts) {
    week_batch_query_check_counts(test, counts, &week_batch_query_counts_sentinel);
}

static week_batch_counts week_batch_query_sentinel(void) {
    return week_batch_query_counts_sentinel;
}

static void t_week_batch_query_post_held_refuses_null_query(ctest_t *test) {
    week_batch_counts counts = week_batch_query_sentinel();
    CHECK(test, !week_batch_post_held(NULL, &counts));
    week_batch_query_check_sentinel(test, &counts);
}

static void t_week_batch_query_post_held_refuses_null_counts(ctest_t *test) {
    week_batch_query query = {0};
    CHECK(test, !week_batch_post_held(&query, NULL));
}

static void t_week_batch_query_post_held_refuses_null_posts(ctest_t *test) {
    week_batch_query query = week_batch_query_make(NULL);
    week_batch_counts counts = week_batch_query_sentinel();
    query.posts = NULL;
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_sentinel(test, &counts);
}

static void t_week_batch_query_post_held_refuses_null_rules(ctest_t *test) {
    week_batch_query query = week_batch_query_make(NULL);
    week_batch_counts counts = week_batch_query_sentinel();
    query.rules = NULL;
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_sentinel(test, &counts);
}

static void t_week_batch_query_post_held_refuses_null_post_id(ctest_t *test) {
    week_batch_query query = week_batch_query_make(NULL);
    week_batch_counts counts = week_batch_query_sentinel();
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_sentinel(test, &counts);
}

static void t_week_batch_query_post_held_refuses_unknown_post(ctest_t *test) {
    uint8_t unknown[EDITORIAL_ID_BYTES];
    week_batch_query query;
    week_batch_counts counts = week_batch_query_sentinel();
    week_batch_query_reset();
    week_batch_query_enable_rule(test, 1u);
    week_batch_bench_post_id(unknown, 9u);
    query = week_batch_query_make(unknown);
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_zero);
    CHECK_EQ_U64(test, week_batch_count(&week_batch_query_batch_state), 0);
}

static void t_week_batch_query_post_held_refuses_unapproved_state(ctest_t *test) {
    const posts_entry *entry;
    week_batch_query query;
    week_batch_counts counts = week_batch_query_sentinel();
    week_batch_query_reset();
    week_batch_query_enable_rule(test, 1u);
    entry = week_batch_query_add_post(1u, 1u, EDITORIAL_POST_DRAFT, (int64_t)20619 * 86400);
    query = week_batch_query_make(entry->post_id);
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_zero);
}

static void t_week_batch_query_post_held_refuses_null_batch(ctest_t *test) {
    const posts_entry *entry;
    week_batch_query query;
    week_batch_counts counts = week_batch_query_sentinel();
    week_batch_query_reset();
    week_batch_query_enable_rule(test, 1u);
    entry = week_batch_query_add_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, (int64_t)20619 * 86400);
    query = week_batch_query_make(entry->post_id);
    query.batch = NULL;
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_zero);
}

static void t_week_batch_query_post_held_refuses_rule_off(ctest_t *test) {
    const posts_entry *entry;
    week_batch_query query;
    week_batch_counts counts = week_batch_query_sentinel();
    week_batch_query_reset();
    entry = week_batch_query_add_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, (int64_t)20619 * 86400);
    query = week_batch_query_make(entry->post_id);
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_zero);
}

static void t_week_batch_query_post_held_refuses_week_day_underflow(ctest_t *test) {
    const posts_entry *entry;
    week_batch_query query;
    week_batch_counts counts = week_batch_query_sentinel();
    week_batch_query_reset();
    week_batch_query_enable_rule(test, 1u);
    entry = week_batch_query_add_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, -86400);
    query = week_batch_query_make(entry->post_id);
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_zero);
}

static void t_week_batch_query_post_held_refuses_no_blocking_posts(ctest_t *test) {
    const posts_entry *entry;
    week_batch_query query;
    week_batch_counts counts = week_batch_query_sentinel();
    week_batch_query_reset();
    week_batch_query_enable_rule(test, 1u);
    entry = week_batch_query_add_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, (int64_t)20619 * 86400);
    query = week_batch_query_make(entry->post_id);
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_unblocked);
}

static void t_week_batch_query_post_held_refuses_released_week(ctest_t *test) {
    const posts_entry *approved;
    week_batch_query query;
    week_batch_counts counts = week_batch_query_sentinel();
    week_batch_query_reset();
    week_batch_query_enable_rule(test, 1u);
    approved = week_batch_query_add_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, (int64_t)20619 * 86400);
    week_batch_query_add_post(2u, 1u, EDITORIAL_POST_DRAFT, (int64_t)20620 * 86400);
    CHECK(test, week_batch_query_release(1u, 20619, 2u, 1u));
    query = week_batch_query_make(approved->post_id);
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_released);
}

static void t_week_batch_query_post_held_counts_held_posts(ctest_t *test) {
    const posts_entry *approved;
    const posts_entry *scheduled;
    week_batch_query query;
    week_batch_counts counts;
    week_batch_query_reset();
    week_batch_query_enable_rule(test, 1u);
    approved = week_batch_query_add_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, (int64_t)20619 * 86400);
    scheduled = week_batch_query_add_post(2u, 1u, EDITORIAL_POST_SCHEDULED_STATE, (int64_t)20620 * 86400);
    week_batch_query_add_post(3u, 1u, EDITORIAL_POST_DRAFT, (int64_t)20621 * 86400);
    query = week_batch_query_make(approved->post_id);
    CHECK(test, week_batch_post_held(&query, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_held);
    query = week_batch_query_make(scheduled->post_id);
    CHECK(test, !week_batch_post_held(&query, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_zero);
}

static void t_week_batch_query_group_counts_refuses_null_query(ctest_t *test) {
    week_batch_counts counts = week_batch_query_sentinel();
    CHECK(test, !week_batch_group_counts(NULL, 1u, 20619, &counts));
    week_batch_query_check_sentinel(test, &counts);
}

static void t_week_batch_query_group_counts_refuses_null_counts(ctest_t *test) {
    week_batch_query query = week_batch_query_make(NULL);
    CHECK(test, !week_batch_group_counts(&query, 1u, 20619, NULL));
}

static void t_week_batch_query_group_counts_refuses_null_posts(ctest_t *test) {
    week_batch_query query = week_batch_query_make(NULL);
    week_batch_counts counts = week_batch_query_sentinel();
    query.posts = NULL;
    CHECK(test, !week_batch_group_counts(&query, 1u, 20619, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_zero);
}

static void t_week_batch_query_group_counts_refuses_null_rules(ctest_t *test) {
    week_batch_query query = week_batch_query_make(NULL);
    week_batch_counts counts = week_batch_query_sentinel();
    query.rules = NULL;
    CHECK(test, !week_batch_group_counts(&query, 1u, 20619, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_zero);
}

static void t_week_batch_query_group_counts_refuses_channel_zero(ctest_t *test) {
    week_batch_query query = week_batch_query_make(NULL);
    week_batch_counts counts = week_batch_query_sentinel();
    week_batch_query_reset();
    week_batch_query_zone(test);
    CHECK(test, !week_batch_group_counts(&query, 0u, 20619, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_zero);
}

static void t_week_batch_query_group_counts_refuses_channel_seventeen(ctest_t *test) {
    week_batch_query query = week_batch_query_make(NULL);
    week_batch_counts counts = week_batch_query_sentinel();
    week_batch_query_reset();
    week_batch_query_zone(test);
    CHECK(test, !week_batch_group_counts(&query, 17u, 20619, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_zero);
}

static void t_week_batch_query_group_counts_totals_states(ctest_t *test) {
    week_batch_query query;
    week_batch_counts counts;
    week_batch_query_reset();
    week_batch_query_zone(test);
    week_batch_query_add_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, (int64_t)20619 * 86400);
    week_batch_query_add_post(2u, 1u, EDITORIAL_POST_SCHEDULED_STATE, (int64_t)20620 * 86400);
    week_batch_query_add_post(3u, 1u, EDITORIAL_POST_DRAFT, (int64_t)20621 * 86400);
    week_batch_query_add_post(4u, 1u, EDITORIAL_POST_STALE_STATE, (int64_t)20622 * 86400);
    week_batch_query_add_post(5u, 1u, EDITORIAL_POST_REJECTED_STATE, (int64_t)20623 * 86400);
    query = week_batch_query_make(NULL);
    CHECK(test, week_batch_group_counts(&query, 1u, 20619, &counts));
    week_batch_query_check_counts(test, &counts, &week_batch_query_counts_group);
}

static void t_week_batch_query_names_the_missing_post(ctest_t *test) {
    const posts_entry *held = NULL;
    const posts_entry *late = NULL;
    const posts_entry *early = NULL;
    week_batch_query query;
    week_batch_query_reset();
    held = week_batch_query_add_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, week_batch_query_start);
    query = week_batch_query_make(held->post_id);
    CHECK(test, week_batch_missing_beside(NULL) == NULL);
    week_batch_query_enable_rule(test, 1u);
    CHECK(test, week_batch_missing_beside(&query) == NULL);
    late = week_batch_query_add_post(2u, 1u, EDITORIAL_POST_DRAFT, week_batch_query_start + 7200);
    CHECK(test, week_batch_missing_beside(&query) == late);
    early = week_batch_query_add_post(3u, 1u, EDITORIAL_POST_STALE_STATE, week_batch_query_start + 3600);
    (void)week_batch_query_add_post(4u, 1u, EDITORIAL_POST_STALE_STATE, week_batch_query_start + 3600);
    (void)week_batch_query_add_post(5u, 2u, EDITORIAL_POST_DRAFT, week_batch_query_start);
    (void)week_batch_query_add_post(6u, 1u, EDITORIAL_POST_DRAFT, week_batch_query_start - 14 * 86400);
    CHECK(test, week_batch_missing_beside(&query) == early);
    query.post_id = late->post_id;
    CHECK(test, week_batch_missing_beside(&query) == NULL);
}

CTEST_SUITE("week_batch_query_refusal",
            {"post_held_null_query", t_week_batch_query_post_held_refuses_null_query},
            {"post_held_null_counts", t_week_batch_query_post_held_refuses_null_counts},
            {"post_held_null_posts", t_week_batch_query_post_held_refuses_null_posts},
            {"post_held_null_rules", t_week_batch_query_post_held_refuses_null_rules},
            {"post_held_null_post_id", t_week_batch_query_post_held_refuses_null_post_id},
            {"post_held_unknown_post", t_week_batch_query_post_held_refuses_unknown_post},
            {"post_held_unapproved_state", t_week_batch_query_post_held_refuses_unapproved_state},
            {"post_held_null_batch", t_week_batch_query_post_held_refuses_null_batch},
            {"post_held_rule_off", t_week_batch_query_post_held_refuses_rule_off},
            {"post_held_week_day_underflow", t_week_batch_query_post_held_refuses_week_day_underflow},
            {"post_held_no_blocking_posts", t_week_batch_query_post_held_refuses_no_blocking_posts},
            {"post_held_released_week", t_week_batch_query_post_held_refuses_released_week},
            {"post_held_counts_held_posts", t_week_batch_query_post_held_counts_held_posts},
            {"names_the_missing_post", t_week_batch_query_names_the_missing_post},
            {"group_counts_null_query", t_week_batch_query_group_counts_refuses_null_query},
            {"group_counts_null_counts", t_week_batch_query_group_counts_refuses_null_counts},
            {"group_counts_null_posts", t_week_batch_query_group_counts_refuses_null_posts},
            {"group_counts_null_rules", t_week_batch_query_group_counts_refuses_null_rules},
            {"group_counts_channel_zero", t_week_batch_query_group_counts_refuses_channel_zero},
            {"group_counts_channel_seventeen", t_week_batch_query_group_counts_refuses_channel_seventeen},
            {"group_counts_totals_states", t_week_batch_query_group_counts_totals_states})
