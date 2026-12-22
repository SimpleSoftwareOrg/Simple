#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

static rules_state rules_refusal_query_state;

static void rules_refusal_query_setup_zone(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_state_init(&rules_refusal_query_state);
    CHECK_EQ_U64(test, rules_apply_zone(&rules_refusal_query_state, &zone), RULES_OK);
}

static void t_refuse_week_day_null_state(ctest_t *test) {
    int32_t week_day = 4242;
    CHECK(test, !rules_week_day(NULL, 0, &week_day));
    CHECK_EQ_I64(test, week_day, 4242);
}

static void t_refuse_week_day_null_output(ctest_t *test) {
    rules_refusal_query_setup_zone(test);
    CHECK(test, !rules_week_day(&rules_refusal_query_state, 0, NULL));
}

static void t_refuse_week_day_no_zone(ctest_t *test) {
    int32_t week_day = 4242;
    rules_state_init(&rules_refusal_query_state);
    CHECK(test, !rules_week_day(&rules_refusal_query_state, 0, &week_day));
    CHECK_EQ_I64(test, week_day, 4242);
}

static void t_refuse_week_day_invalid_zone(ctest_t *test) {
    int32_t week_day = 4242;
    rules_zone_set bad_zone = {.std_offset_s = 0, .dst_offset_s = 3600};
    rules_state_init(&rules_refusal_query_state);
    rules_refusal_query_state.zone = bad_zone;
    rules_refusal_query_state.zone_set = 1;
    CHECK(test, !rules_week_day(&rules_refusal_query_state, 0, &week_day));
    CHECK_EQ_I64(test, week_day, 4242);
}

static void t_refuse_week_day_before_first_monday(ctest_t *test) {
    int32_t week_day = 4242;
    rules_refusal_query_setup_zone(test);
    CHECK(test, !rules_week_day(&rules_refusal_query_state, 0, &week_day));
    CHECK_EQ_I64(test, week_day, 4242);
}

static void t_refuse_week_batch_enabled_null_state(ctest_t *test) {
    CHECK(test, !rules_week_batch_enabled(NULL, 1));
}

static void t_refuse_week_batch_enabled_bad_channel(ctest_t *test) {
    rules_state_init(&rules_refusal_query_state);
    CHECK(test, !rules_week_batch_enabled(&rules_refusal_query_state, 0));
    CHECK(test, !rules_week_batch_enabled(&rules_refusal_query_state, 17));
}

static void t_refuse_channel_of_null_state(ctest_t *test) {
    CHECK(test, rules_channel_of(NULL, 1) == NULL);
}

static void t_refuse_channel_of_bad_or_unset_channel(ctest_t *test) {
    rules_state_init(&rules_refusal_query_state);
    CHECK(test, rules_channel_of(&rules_refusal_query_state, 0) == NULL);
    CHECK(test, rules_channel_of(&rules_refusal_query_state, 17) == NULL);
    CHECK(test, rules_channel_of(&rules_refusal_query_state, 1) == NULL);
}

static void t_refuse_channel_lead_null_state(ctest_t *test) {
    CHECK_EQ_U64(test, rules_channel_lead_s(NULL, 1), 0);
}

static void t_refuse_channel_lead_bad_or_unset_channel(ctest_t *test) {
    rules_state_init(&rules_refusal_query_state);
    CHECK_EQ_U64(test, rules_channel_lead_s(&rules_refusal_query_state, 0), 0);
    CHECK_EQ_U64(test, rules_channel_lead_s(&rules_refusal_query_state, 17), 0);
    CHECK_EQ_U64(test, rules_channel_lead_s(&rules_refusal_query_state, 1), 0);
}

static void t_refuse_quiet_date_has_null_state(ctest_t *test) {
    CHECK(test, !rules_quiet_date_has(NULL, 0));
}

static void t_refuse_day_post_count_null_state(ctest_t *test) {
    CHECK_EQ_U64(test, rules_day_post_count(NULL, 1, 0), 0);
}

static void t_refuse_day_post_count_bad_channel(ctest_t *test) {
    rules_state_init(&rules_refusal_query_state);
    CHECK_EQ_U64(test, rules_day_post_count(&rules_refusal_query_state, 0, 0), 0);
    CHECK_EQ_U64(test, rules_day_post_count(&rules_refusal_query_state, 17, 0), 0);
}

static void t_post_reject_reason_other_maps_zero(ctest_t *test) {
    CHECK_EQ_U64(test, rules_post_reject_reason(RULES_REFUSE_PRICE), 0);
    CHECK_EQ_U64(test, rules_post_reject_reason(RULES_REFUSE_BAD_INPUT), 0);
}

CTEST_SUITE("rules_refusal_query",
            {"refuse_week_day_null_state", t_refuse_week_day_null_state},
            {"refuse_week_day_null_output", t_refuse_week_day_null_output},
            {"refuse_week_day_no_zone", t_refuse_week_day_no_zone},
            {"refuse_week_day_invalid_zone", t_refuse_week_day_invalid_zone},
            {"refuse_week_day_before_first_monday", t_refuse_week_day_before_first_monday},
            {"refuse_week_batch_enabled_null_state", t_refuse_week_batch_enabled_null_state},
            {"refuse_week_batch_enabled_bad_channel", t_refuse_week_batch_enabled_bad_channel},
            {"refuse_channel_of_null_state", t_refuse_channel_of_null_state},
            {"refuse_channel_of_bad_or_unset_channel", t_refuse_channel_of_bad_or_unset_channel},
            {"refuse_channel_lead_null_state", t_refuse_channel_lead_null_state},
            {"refuse_channel_lead_bad_or_unset_channel", t_refuse_channel_lead_bad_or_unset_channel},
            {"refuse_quiet_date_has_null_state", t_refuse_quiet_date_has_null_state},
            {"refuse_day_post_count_null_state", t_refuse_day_post_count_null_state},
            {"refuse_day_post_count_bad_channel", t_refuse_day_post_count_bad_channel},
            {"post_reject_reason_other_maps_zero", t_post_reject_reason_other_maps_zero})
