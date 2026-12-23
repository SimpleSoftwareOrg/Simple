#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/gbp_common/gbp_common.h"

static char gbp_common_refusal_url[513];
static char gbp_common_refusal_name[130];

static void t_utc_valid_refuses_bounds(ctest_t *test) {
    CHECK(test, !gbp_utc_valid(0));
    CHECK(test, !gbp_utc_valid(-1));
    CHECK(test, gbp_utc_valid(1));
    CHECK(test, gbp_utc_valid(7258031999));
    CHECK(test, !gbp_utc_valid(7258032000));
}

static void t_offset_valid_refuses_bounds(ctest_t *test) {
    CHECK(test, !gbp_offset_valid(-43201));
    CHECK(test, gbp_offset_valid(-43200));
    CHECK(test, gbp_offset_valid(50400));
    CHECK(test, !gbp_offset_valid(50401));
}

static void t_utc_to_civil_refuses_null_output(ctest_t *test) {
    CHECK(test, !gbp_utc_to_civil(1769889600, 0, NULL));
}

static void t_rfc3339_refuses_null_and_bad_components(ctest_t *test) {
    int64_t utc = 0;
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T20:00:00Z"), NULL));
    CHECK(test, !gbp_parse_rfc3339_utc((core_str_t){NULL, 0}, &utc));
    CHECK(test, !gbp_parse_rfc3339_utc((core_str_t){NULL, 10}, &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31 20:00:00Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("1969-12-31T23:59:59Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2200-01-01T00:00:00Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T20:00:00+15:00"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T20:00:00+14:01"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("1970-01-01T00:00:00+01:00"), &utc));
}

static void t_rfc3339_refuses_bad_date_and_time_digits(ctest_t *test) {
    int64_t utc = 0;
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-00-01T00:00:00Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-00T00:00:00Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T20:60:00Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T20:00:60Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T20:00:00.Z"), &utc));
}

static void t_utf8_count_refuses_null_count(ctest_t *test) {
    size_t count = 0;
    CHECK(test, !gbp_utf8_count(core_str_from_cstr("text"), NULL));
    CHECK(test, gbp_utf8_count((core_str_t){NULL, 0}, &count));
    CHECK_EQ_U64(test, count, 0);
}

static void t_https_url_refuses_null_control_and_overlong(ctest_t *test) {
    size_t idx = 0;
    memcpy(gbp_common_refusal_url, "https://", 8);
    for (idx = 8; idx < 513; idx++) {
        gbp_common_refusal_url[idx] = 'a';
    }
    CHECK(test, !gbp_valid_https_url((core_str_t){NULL, 0}));
    CHECK(test, !gbp_valid_https_url((core_str_t){NULL, 12}));
    CHECK(test, gbp_valid_https_url((core_str_t){gbp_common_refusal_url, 512}));
    CHECK(test, !gbp_valid_https_url((core_str_t){gbp_common_refusal_url, 513}));
    CHECK(test, !gbp_valid_https_url(core_str_from_cstr("https://media.example/\x7f")));
}

static void t_post_name_refuses_null_empty_and_overlong(ctest_t *test) {
    static const char prefix[] = "accounts/1/locations/2/localPosts/";
    size_t prefix_len = sizeof prefix - 1u;
    size_t idx = 0;
    memcpy(gbp_common_refusal_name, prefix, prefix_len);
    for (idx = prefix_len; idx < 130; idx++) {
        gbp_common_refusal_name[idx] = 'a';
    }
    CHECK(test, !gbp_valid_post_name((core_str_t){NULL, 0}));
    CHECK(test, !gbp_valid_post_name(core_str_from_cstr("")));
    CHECK(test, gbp_valid_post_name((core_str_t){gbp_common_refusal_name, 128}));
    CHECK(test, !gbp_valid_post_name((core_str_t){gbp_common_refusal_name, 129}));
    CHECK_EQ_U64(test, gbp_short_post_id(core_str_from_cstr("bad-name")).len, 0);
}

CTEST_SUITE("gbp_common_refusal",
            {"utc_valid_refuses_bounds", t_utc_valid_refuses_bounds},
            {"offset_valid_refuses_bounds", t_offset_valid_refuses_bounds},
            {"utc_to_civil_refuses_null_output", t_utc_to_civil_refuses_null_output},
            {"rfc3339_refuses_null_and_bad_components", t_rfc3339_refuses_null_and_bad_components},
            {"rfc3339_refuses_bad_date_and_time_digits", t_rfc3339_refuses_bad_date_and_time_digits},
            {"utf8_count_refuses_null_count", t_utf8_count_refuses_null_count},
            {"https_url_refuses_null_control_and_overlong", t_https_url_refuses_null_control_and_overlong},
            {"post_name_refuses_null_empty_and_overlong", t_post_name_refuses_null_empty_and_overlong})
