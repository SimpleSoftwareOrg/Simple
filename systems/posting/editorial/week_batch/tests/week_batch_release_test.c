#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_batch/tests/week_batch_bench.h"

enum {
    WEEK_BATCH_TEST_HOUR = 3600,
    WEEK_BATCH_TEST_DAY = 86400,
    WEEK_BATCH_TEST_CHANNEL = 1
};

static int64_t week_batch_test_monday(int32_t day, int64_t hour_offset_s) {
    return (int64_t)day * WEEK_BATCH_TEST_DAY + hour_offset_s * WEEK_BATCH_TEST_HOUR;
}

static void week_batch_test_configure(ctest_t *test, uint32_t lead_s, uint8_t pref_hour) {
    editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    editorial_rule_cadence_set cadence = {.lead_s = lead_s, .max_per_day = 4, .channel = WEEK_BATCH_TEST_CHANNEL,
                                          .pref_hour = pref_hour, .pref_minute = 0};
    CHECK(test, week_batch_bench_open());
    CHECK_EQ_I64(test, week_batch_bench_zone(&zone), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_cadence(&cadence), EVTEST_OK);
}

static bool week_batch_test_released(ctest_t *test, int32_t week_day, uint16_t left_out, uint16_t total) {
    ev_head head;
    const unsigned char *payload = NULL;
    editorial_week_batch_released event;
    uint32_t count = week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED);
    CHECK_EQ_U64(test, count, 1);
    if (count != 1u) return false;
    if (!week_batch_bench_kind_output(EDITORIAL_WEEK_BATCH_RELEASED, 0u, &head, &payload)) return false;
    if (head.len != sizeof event) return false;
    memcpy(&event, payload, sizeof event);
    return event.channel == 1u && event.week_day == week_day && event.left_out == left_out &&
           event.total == total;
}

static const editorial_post_scheduled *week_batch_test_scheduled(const ev_head *head, const unsigned char *payload,
                                                                 editorial_post_scheduled *event) {
    if (head->kind != EDITORIAL_POST_SCHEDULED || head->len != sizeof *event) return NULL;
    memcpy(event, payload, sizeof *event);
    return event;
}

static bool week_batch_test_has_due(ctest_t *test, uint32_t num, int64_t expected_due) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    ev_head head;
    const unsigned char *payload = NULL;
    editorial_post_scheduled event;
    week_batch_bench_post_id(post_id, num);
    for (uint32_t index = 0u; index < week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED); index++) {
        if (!week_batch_bench_kind_output(EDITORIAL_POST_SCHEDULED, index, &head, &payload)) continue;
        if (week_batch_test_scheduled(&head, payload, &event) == NULL) continue;
        if (memcmp(event.post_id, post_id, EDITORIAL_ID_BYTES) == 0) {
            CHECK_EQ_I64(test, event.due_utc, expected_due);
            CHECK_EQ_U64(test, event.channel, WEEK_BATCH_TEST_CHANNEL);
            return true;
        }
    }
    return false;
}

static void week_batch_test_three_drafts(ctest_t *test) {
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, week_batch_test_monday(20621, 18), "First event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(2u, 1u, week_batch_test_monday(20623, 18), "Second event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(3u, 1u, week_batch_test_monday(20625, 18), "Third event"), EVTEST_OK);
}

static void t_week_batch_releases_three_in_any_order(ctest_t *test) {
    int64_t approval = week_batch_test_monday(20619, 0) * 1000000;
    week_batch_test_configure(test, 86400u, 9u);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval), EVTEST_OK);
    week_batch_test_three_drafts(test);
    CHECK_EQ_I64(test, week_batch_bench_approve(3u, approval), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_I64(test, week_batch_bench_approve(1u, approval + 1000), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_I64(test, week_batch_bench_approve(2u, approval + 2000), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 3);
    CHECK(test, week_batch_test_has_due(test, 1u, week_batch_test_monday(20620, 9)));
    CHECK(test, week_batch_test_has_due(test, 2u, week_batch_test_monday(20622, 9)));
    CHECK(test, week_batch_test_has_due(test, 3u, week_batch_test_monday(20624, 9)));
    CHECK(test, week_batch_test_released(test, 20619, 0u, 3u));
}

static void t_week_batch_withdrawn_draft_does_not_block(ctest_t *test) {
    int64_t approval = week_batch_test_monday(20619, 0) * 1000000;
    week_batch_test_configure(test, 86400u, 9u);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, week_batch_test_monday(20621, 18), "Kept event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(2u, 1u, week_batch_test_monday(20623, 18), "Withdrawn event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_approve(1u, approval), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_I64(test, week_batch_bench_withdraw(2u, approval + 1000), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 1);
    CHECK(test, week_batch_test_has_due(test, 1u, week_batch_test_monday(20620, 9)));
    CHECK(test, week_batch_test_released(test, 20619, 0u, 1u));
}

static void t_week_batch_leaves_a_possible_match_to_a_person(ctest_t *test) {
    int64_t approval = week_batch_test_monday(20619, 0) * 1000000;
    for (uint8_t is_first = 0; is_first < 2u; is_first++) {
        week_batch_test_configure(test, 86400u, 9u);
        if (is_first != 0) CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval), EVTEST_OK);
        week_batch_test_three_drafts(test);
        CHECK_EQ_I64(test, week_batch_bench_found(2u, 1u), EVTEST_OK);
        CHECK_EQ_I64(test, week_batch_bench_approve(3u, approval), EVTEST_OK);
        CHECK_EQ_I64(test, week_batch_bench_approve(1u, approval + 1000), EVTEST_OK);
        CHECK_EQ_I64(test, week_batch_bench_approve(2u, approval + 2000), EVTEST_OK);
        if (is_first == 0) CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval + 3000), EVTEST_OK);
        CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 2);
        CHECK(test, week_batch_test_has_due(test, 1u, week_batch_test_monday(20620, 9)));
        CHECK(test, week_batch_test_has_due(test, 3u, week_batch_test_monday(20624, 9)));
        CHECK(test, week_batch_test_released(test, 20619, 0u, 2u));
    }
}

static void t_week_batch_liveness_releases_approved_and_alerts(ctest_t *test) {
    int64_t approval = week_batch_test_monday(20619, 0);
    int64_t deadline = week_batch_test_monday(20621, 17);
    week_batch_test_configure(test, 3600u, 9u);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, week_batch_test_monday(20621, 18), "First"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(2u, 1u, week_batch_test_monday(20621, 18), "Second"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(3u, 1u, week_batch_test_monday(20621, 18), "Third"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_approve(1u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_tick((deadline - 1) * 1000000, (uint32_t)(deadline - 1)), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_I64(test, week_batch_bench_tick(deadline * 1000000, (uint32_t)deadline), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 1);
    CHECK(test, week_batch_test_has_due(test, 1u, deadline));
    CHECK(test, week_batch_test_released(test, 20619, 2u, 3u));
    CHECK_EQ_I64(test, week_batch_bench_tick((deadline + 30) * 1000000, (uint32_t)(deadline + 30)), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 0);
}

static void t_week_batch_week_boundary_uses_local_time_across_dst(ctest_t *test) {
    editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 10800,
                                    .dst_start_month = 3, .dst_start_hour_utc = 1,
                                    .dst_end_month = 10, .dst_end_hour_utc = 1};
    editorial_rule_cadence_set cadence = {.lead_s = 1800, .max_per_day = 4, .channel = 1, .pref_hour = 0};
    int64_t approval = week_batch_test_monday(20535, 0) - 5 * WEEK_BATCH_TEST_DAY;
    int64_t previous_event = week_batch_test_monday(20541, 9);
    int64_t local_monday_event = week_batch_test_monday(20541, 21) + 1800;
    int64_t expected_due = week_batch_test_monday(20541, 21);
    CHECK(test, week_batch_bench_open());
    CHECK_EQ_I64(test, week_batch_bench_zone(&zone), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_cadence(&cadence), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, previous_event, "Sunday event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(2u, 1u, local_monday_event, "Monday event"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_approve(2u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 1);
    CHECK(test, week_batch_test_has_due(test, 2u, expected_due));
    CHECK(test, week_batch_test_released(test, 20542, 0u, 1u));
}

static void t_week_batch_rule_off_keeps_today_behavior(ctest_t *test) {
    int64_t approval = week_batch_test_monday(20619, 0) * 1000000;
    week_batch_test_configure(test, 0u, 9u);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, week_batch_test_monday(20621, 18), "First"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(2u, 1u, week_batch_test_monday(20623, 18), "Second"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_approve(1u, approval), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 0);
    {
        uint8_t post_id[EDITORIAL_ID_BYTES];
        week_batch_bench_post_id(post_id, 1u);
        CHECK_EQ_U64(test, posts_find(week_batch_bench_posts(), post_id)->state, EDITORIAL_POST_APPROVED_STATE);
    }
}

static void t_week_batch_second_week_has_its_own_time(ctest_t *test) {
    int64_t approval = week_batch_test_monday(20619, 0);
    int64_t second = week_batch_test_monday(20628, 17);
    week_batch_test_configure(test, 3600u, 9u);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, week_batch_test_monday(20621, 18), "This week"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(2u, 1u, week_batch_test_monday(20628, 18), "Next week"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(3u, 1u, week_batch_test_monday(20628, 18), "Next blocker"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_approve(1u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 1);
    CHECK_EQ_I64(test, week_batch_bench_approve(2u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_tick(second * 1000000, (uint32_t)second), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 1);
    CHECK(test, week_batch_test_has_due(test, 2u, second));
    CHECK(test, week_batch_test_released(test, 20626, 1u, 2u));
}

static void t_week_batch_unplanned_post_wakes_nobody(ctest_t *test) {
    int64_t approval = week_batch_test_monday(20621, 10);
    week_batch_test_configure(test, 3600u, 9u);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, week_batch_test_monday(20621, 11), "Too late"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_approve(1u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 1);
    CHECK_EQ_I64(test, week_batch_bench_tick((approval + 1) * 1000000, (uint32_t)(approval + 1)), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_CLOCK_WAKE), 0);
}

static void t_week_batch_more_than_sixteen_go_at_one_time(ctest_t *test) {
    int64_t approval = week_batch_test_monday(20619, 0);
    int64_t deadline = week_batch_test_monday(20621, 17);
    week_batch_test_configure(test, 3600u, 9u);
    CHECK_EQ_I64(test, week_batch_bench_cadence(&(editorial_rule_cadence_set){.lead_s = 3600u, .max_per_day = 24,
                                                                              .channel = 1, .pref_hour = 9}), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval * 1000000), EVTEST_OK);
    for (uint32_t num = 1u; num <= 19u; num++) {
        CHECK_EQ_I64(test, week_batch_bench_draft(num, 1u, week_batch_test_monday(20621, 18), "Many"), EVTEST_OK);
    }
    for (uint32_t num = 1u; num <= 18u; num++) {
        CHECK_EQ_I64(test, week_batch_bench_approve(num, approval * 1000000), EVTEST_OK);
    }
    CHECK_EQ_I64(test, week_batch_bench_tick(deadline * 1000000, (uint32_t)deadline), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 16);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_WEEK_BATCH_RELEASED), 0);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_CLOCK_WAKE), 1);
    CHECK_EQ_I64(test, week_batch_bench_tick((deadline + 1) * 1000000, (uint32_t)(deadline + 1)), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_POST_SCHEDULED), 2);
    CHECK(test, week_batch_test_released(test, 20619, 1u, 19u));
}

static uint32_t week_batch_test_wake_after(ctest_t *test) {
    clock_wake wake = {0};
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK_EQ_U64(test, week_batch_bench_output_count(EDITORIAL_CLOCK_WAKE), 1);
    CHECK(test, week_batch_bench_kind_output(EDITORIAL_CLOCK_WAKE, 0u, &head, &payload));
    if (payload != NULL) memcpy(&wake, payload, sizeof wake);
    return wake.after_s;
}

static void t_week_batch_check_wait(ctest_t *test, int64_t now_utc, uint32_t wait_s) {
    CHECK_EQ_I64(test, week_batch_bench_tick(now_utc * 1000000, (uint32_t)now_utc), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_test_wake_after(test), wait_s);
}

static void t_week_batch_waits_five_minutes_when_the_time_is_near(ctest_t *test) {
    int64_t approval = week_batch_test_monday(20619, 0);
    int64_t deadline = week_batch_test_monday(20621, 17);
    week_batch_test_configure(test, 3600u, 9u);
    CHECK_EQ_I64(test, week_batch_bench_rule(1u, 1u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(1u, 1u, week_batch_test_monday(20621, 18), "First"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_draft(2u, 1u, week_batch_test_monday(20621, 18), "Second"), EVTEST_OK);
    CHECK_EQ_I64(test, week_batch_bench_approve(1u, approval * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, week_batch_test_wake_after(test), 3600);
    t_week_batch_check_wait(test, deadline - 3 * WEEK_BATCH_TEST_HOUR - 1, 3600u);
    t_week_batch_check_wait(test, deadline - 3 * WEEK_BATCH_TEST_HOUR, 300u);
    t_week_batch_check_wait(test, deadline - 600, 300u);
    t_week_batch_check_wait(test, deadline - 299, 299u);
}

CTEST_SUITE("week_batch_release",
            {"leaves_a_possible_match_to_a_person", t_week_batch_leaves_a_possible_match_to_a_person},
            {"waits_five_minutes_when_the_time_is_near", t_week_batch_waits_five_minutes_when_the_time_is_near},
            {"second_week_has_its_own_time", t_week_batch_second_week_has_its_own_time},
            {"unplanned_post_wakes_nobody", t_week_batch_unplanned_post_wakes_nobody},
            {"more_than_sixteen_go_at_one_time", t_week_batch_more_than_sixteen_go_at_one_time},
            {"releases_three_in_any_order", t_week_batch_releases_three_in_any_order},
            {"withdrawn_draft_does_not_block", t_week_batch_withdrawn_draft_does_not_block},
            {"liveness_releases_approved_and_alerts", t_week_batch_liveness_releases_approved_and_alerts},
            {"week_boundary_uses_local_time_across_dst",
             t_week_batch_week_boundary_uses_local_time_across_dst},
            {"rule_off_keeps_today_behavior", t_week_batch_rule_off_keeps_today_behavior})
