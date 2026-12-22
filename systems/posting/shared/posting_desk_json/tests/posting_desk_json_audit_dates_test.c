#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static char posting_desk_json_audit_dates_out[128];
static const char posting_desk_json_audit_dates_start_only[] =
    "{\"event_date\":\"2027-01-16\",\"event_time\":\"21:30\"}";
static const char posting_desk_json_audit_dates_full_range[] =
    "{\"event_date\":\"2027-01-16\",\"event_time\":\"21:30-03:30\"}";

static void posting_desk_json_audit_dates_expect(ctest_t *test, const posting_desk_json_fields *fields,
                                                 const char *expected) {
    size_t expected_len = strlen(expected);
    posting_desk_json_result res;
    memset(posting_desk_json_audit_dates_out, 'Z', sizeof posting_desk_json_audit_dates_out);
    res = posting_desk_json_build(fields, posting_desk_json_audit_dates_out,
                                  sizeof posting_desk_json_audit_dates_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, expected_len);
    CHECK_EQ_U64(test, res.field_count, expected_len == 2u ? 0u : 2u);
    CHECK_EQ_MEM(test, posting_desk_json_audit_dates_out, res.bytes, expected, expected_len);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_dates_out[expected_len], 0x5Au);
}

static void posting_desk_json_audit_dates_check_start(ctest_t *test, post_local_date start, const char *expected) {
    posting_desk_json_fields fields = {.has_start_local = 1u, .start_local = start};
    posting_desk_json_audit_dates_expect(test, &fields, expected);
}

static void posting_desk_json_audit_dates_check_end(ctest_t *test, post_local_date end, const char *expected) {
    posting_desk_json_fields fields = {
        .has_start_local = 1u,
        .has_end_local = 1u,
        .start_local = {.year = 2027u, .month = 1u, .day = 16u, .hour = 21u, .minute = 30u},
        .end_local = end,
    };
    posting_desk_json_audit_dates_expect(test, &fields, expected);
}

static void posting_desk_json_audit_dates_year_edges(ctest_t *test) {
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 1969u, .month = 1u, .day = 1u, .hour = 21u, .minute = 30u}, "{}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 1970u, .month = 1u, .day = 1u, .hour = 21u, .minute = 30u},
        "{\"event_date\":\"1970-01-01\",\"event_time\":\"21:30\"}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2199u, .month = 12u, .day = 31u, .hour = 23u, .minute = 59u},
        "{\"event_date\":\"2199-12-31\",\"event_time\":\"23:59\"}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2200u, .month = 1u, .day = 1u, .hour = 21u, .minute = 30u}, "{}");
}

static void posting_desk_json_audit_dates_month_day_edges(ctest_t *test) {
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 0u, .day = 16u, .hour = 21u, .minute = 30u}, "{}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 13u, .day = 16u, .hour = 21u, .minute = 30u}, "{}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 0u, .hour = 21u, .minute = 30u}, "{}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 32u, .hour = 21u, .minute = 30u}, "{}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 31u, .hour = 21u, .minute = 30u},
        "{\"event_date\":\"2027-01-31\",\"event_time\":\"21:30\"}");
}

static void posting_desk_json_audit_dates_day_31_in_30_day_month_omitted(ctest_t *test) {
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 4u, .day = 31u, .hour = 21u, .minute = 30u}, "{}");
}

static void posting_desk_json_audit_dates_feb_29_leap_kept(ctest_t *test) {
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2028u, .month = 2u, .day = 29u, .hour = 21u, .minute = 30u},
        "{\"event_date\":\"2028-02-29\",\"event_time\":\"21:30\"}");
}

static void posting_desk_json_audit_dates_feb_29_non_leap_omitted(ctest_t *test) {
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 2u, .day = 29u, .hour = 21u, .minute = 30u}, "{}");
}

static void posting_desk_json_audit_dates_century_leap_rules(ctest_t *test) {
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2000u, .month = 2u, .day = 29u, .hour = 21u, .minute = 30u},
        "{\"event_date\":\"2000-02-29\",\"event_time\":\"21:30\"}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2100u, .month = 2u, .day = 29u, .hour = 21u, .minute = 30u}, "{}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 31u, .hour = 21u, .minute = 30u},
        "{\"event_date\":\"2027-01-31\",\"event_time\":\"21:30\"}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 6u, .day = 31u, .hour = 21u, .minute = 30u}, "{}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 9u, .day = 30u, .hour = 21u, .minute = 30u},
        "{\"event_date\":\"2027-09-30\",\"event_time\":\"21:30\"}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 11u, .day = 31u, .hour = 21u, .minute = 30u}, "{}");
}

static void posting_desk_json_audit_dates_time_edges(ctest_t *test) {
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 16u, .hour = 24u, .minute = 0u}, "{}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 16u, .hour = 21u, .minute = 60u}, "{}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 16u, .hour = 23u, .minute = 59u},
        "{\"event_date\":\"2027-01-16\",\"event_time\":\"23:59\"}");
    posting_desk_json_audit_dates_check_start(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 16u, .hour = 0u, .minute = 0u},
        "{\"event_date\":\"2027-01-16\",\"event_time\":\"00:00\"}");
}

static void posting_desk_json_audit_dates_start_flag_omits_both(ctest_t *test) {
    posting_desk_json_fields fields = {
        .has_start_local = 0u,
        .has_end_local = 1u,
        .start_local = {.year = 2027u, .month = 1u, .day = 16u, .hour = 21u, .minute = 30u},
        .end_local = {.year = 2027u, .month = 1u, .day = 17u, .hour = 3u, .minute = 30u},
    };
    posting_desk_json_audit_dates_expect(test, &fields, "{}");
}

static void posting_desk_json_audit_dates_end_time_edges(ctest_t *test) {
    posting_desk_json_fields fields = {
        .has_start_local = 1u,
        .has_end_local = 0u,
        .start_local = {.year = 2027u, .month = 1u, .day = 16u, .hour = 21u, .minute = 30u},
        .end_local = {.year = 2027u, .month = 1u, .day = 17u, .hour = 3u, .minute = 30u},
    };
    posting_desk_json_audit_dates_expect(test, &fields, posting_desk_json_audit_dates_start_only);
    posting_desk_json_audit_dates_check_end(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 17u, .hour = 3u, .minute = 30u},
        posting_desk_json_audit_dates_full_range);
    posting_desk_json_audit_dates_check_end(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 17u, .hour = 24u, .minute = 30u},
        posting_desk_json_audit_dates_start_only);
    posting_desk_json_audit_dates_check_end(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 17u, .hour = 3u, .minute = 60u},
        posting_desk_json_audit_dates_start_only);
    posting_desk_json_audit_dates_check_end(
        test, (post_local_date){.year = 1969u, .month = 1u, .day = 17u, .hour = 3u, .minute = 30u},
        posting_desk_json_audit_dates_start_only);
    posting_desk_json_audit_dates_check_end(
        test, (post_local_date){.year = 2027u, .month = 0u, .day = 17u, .hour = 3u, .minute = 30u},
        posting_desk_json_audit_dates_start_only);
    posting_desk_json_audit_dates_check_end(
        test, (post_local_date){.year = 2027u, .month = 1u, .day = 0u, .hour = 3u, .minute = 30u},
        posting_desk_json_audit_dates_start_only);
}

CTEST_SUITE("posting_desk_json_audit_dates",
            {"dates_year_edges", posting_desk_json_audit_dates_year_edges},
            {"dates_month_day_edges", posting_desk_json_audit_dates_month_day_edges},
            {"dates_day_31_in_30_day_month_omitted", posting_desk_json_audit_dates_day_31_in_30_day_month_omitted},
            {"dates_feb_29_leap_kept", posting_desk_json_audit_dates_feb_29_leap_kept},
            {"dates_feb_29_non_leap_omitted", posting_desk_json_audit_dates_feb_29_non_leap_omitted},
            {"dates_century_leap_rules", posting_desk_json_audit_dates_century_leap_rules},
            {"dates_time_edges", posting_desk_json_audit_dates_time_edges},
            {"dates_start_flag_omits_both", posting_desk_json_audit_dates_start_flag_omits_both},
            {"dates_end_time_edges", posting_desk_json_audit_dates_end_time_edges})
