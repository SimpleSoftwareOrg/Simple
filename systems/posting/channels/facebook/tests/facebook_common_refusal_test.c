#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/facebook_common.h"

static void t_refuses_null_and_empty_digits(ctest_t *test) {
    static const char digits[] = "12345";
    static const char with_letter[] = "12a45";
    CHECK(test, facebook_is_digits(core_str_from_cstr(digits)));
    CHECK(test, !facebook_is_digits((core_str_t){NULL, 0}));
    CHECK(test, !facebook_is_digits((core_str_t){"", 0}));
    CHECK(test, !facebook_is_digits((core_str_t){NULL, 3}));
    CHECK(test, !facebook_is_digits(core_str_from_cstr(with_letter)));
}

static void t_refuses_invalid_post_id_shapes(ctest_t *test) {
    char overlong[130];
    memset(overlong, '1', 129);
    overlong[129] = '\0';
    CHECK(test, facebook_is_post_id(core_str_from_cstr("12345")));
    CHECK(test, facebook_is_post_id(core_str_from_cstr("100_200")));
    CHECK(test, facebook_is_post_id((core_str_t){overlong, 128}));
    CHECK(test, !facebook_is_post_id((core_str_t){overlong, 129}));
    CHECK(test, !facebook_is_post_id((core_str_t){NULL, 3}));
    CHECK(test, !facebook_is_post_id((core_str_t){"", 0}));
}

static void t_refuses_invalid_post_id_characters(ctest_t *test) {
    CHECK(test, !facebook_is_post_id(core_str_from_cstr("1a")));
    CHECK(test, !facebook_is_post_id(core_str_from_cstr("_12")));
    CHECK(test, !facebook_is_post_id(core_str_from_cstr("12_")));
    CHECK(test, !facebook_is_post_id(core_str_from_cstr("1__2")));
    CHECK(test, !facebook_is_post_id(core_str_from_cstr("12_34_56")));
}

static void t_refuses_invalid_compound_id_shapes(ctest_t *test) {
    char overlong[130];
    memset(overlong, '1', 128);
    overlong[64] = '_';
    overlong[128] = '\0';
    CHECK(test, facebook_is_compound_post_id(core_str_from_cstr("100_200")));
    CHECK(test, facebook_is_compound_post_id((core_str_t){overlong, 128}));
    CHECK(test, !facebook_is_compound_post_id((core_str_t){overlong, 129}));
    CHECK(test, !facebook_is_compound_post_id(core_str_from_cstr("12345")));
    CHECK(test, !facebook_is_compound_post_id((core_str_t){NULL, 3}));
    CHECK(test, !facebook_is_compound_post_id((core_str_t){"", 0}));
}

static void t_refuses_invalid_compound_id_characters(ctest_t *test) {
    CHECK(test, !facebook_is_compound_post_id(core_str_from_cstr("1a_2")));
    CHECK(test, !facebook_is_compound_post_id(core_str_from_cstr("_12")));
    CHECK(test, !facebook_is_compound_post_id(core_str_from_cstr("12_")));
    CHECK(test, !facebook_is_compound_post_id(core_str_from_cstr("1__2")));
    CHECK(test, !facebook_is_compound_post_id(core_str_from_cstr("12_34_56")));
}

static void t_refuses_url_scheme_and_size(ctest_t *test) {
    CHECK(test, facebook_is_https_url(core_str_from_cstr("https://venue.example.test/event"), 2048));
    CHECK(test, !facebook_is_https_url((core_str_t){NULL, 0}, 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test/event"), 20));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("http://venue.example.test/event"), 2048));
}

static void t_refuses_url_bad_bytes_and_slash(ctest_t *test) {
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test/a b"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test/a\x01"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test/a\x7f"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test/a\\b"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test?x=1"), 2048));
}

static void t_refuses_url_host_forms(ctest_t *test) {
    CHECK(test, facebook_is_https_url(core_str_from_cstr("https://venue.example.test:65535/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://user@venue.example.test/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://[2001]/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https:///event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://.example.test/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://example.test./event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://example..test/event"), 2048));
}

static void t_refuses_url_host_characters(ctest_t *test) {
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://-venue.example.test/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue-.example.test/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://ven_ue.example.test/event"), 2048));
}

static void t_refuses_url_ports(ctest_t *test) {
    CHECK(test, facebook_is_https_url(core_str_from_cstr("https://venue.example.test:80/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test:0/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test:080/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test:65536/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test:80a/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test:123456/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test:/event"), 2048));
    CHECK(test, !facebook_is_https_url(core_str_from_cstr("https://venue.example.test:80:90/event"), 2048));
}

static void t_refuses_bad_utf8_count_arguments(ctest_t *test) {
    static const char invalid[] = "\xFF";
    static const char overlong[] = "\xC0\x80";
    static const char truncated[] = "\xE0\x80";
    size_t count = 77;
    CHECK(test, facebook_count_utf8_chars(core_str_from_cstr("Ab"), &count));
    CHECK_EQ_U64(test, count, 2);
    CHECK(test, !facebook_count_utf8_chars(core_str_from_cstr("Ab"), NULL));
    CHECK(test, !facebook_count_utf8_chars((core_str_t){NULL, 1}, &count));
    count = 77;
    CHECK(test, !facebook_count_utf8_chars((core_str_t){invalid, 1}, &count));
    CHECK_EQ_U64(test, count, 77);
    CHECK(test, !facebook_count_utf8_chars((core_str_t){overlong, 2}, &count));
    CHECK(test, !facebook_count_utf8_chars((core_str_t){truncated, 2}, &count));
    CHECK(test, facebook_count_utf8_chars((core_str_t){NULL, 0}, &count));
    CHECK_EQ_U64(test, count, 0);
}

static void t_refuses_null_or_short_iso_time(ctest_t *test) {
    int64_t utc = 4242;
    CHECK(test, !facebook_parse_iso_utc((core_str_t){NULL, 0}, &utc));
    CHECK_EQ_I64(test, utc, 4242);
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00Z"), NULL));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00"), &utc));
    CHECK_EQ_I64(test, utc, 4242);
}

static void t_refuses_malformed_iso_time_digits(ctest_t *test) {
    int64_t utc = 4242;
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31X20:00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026/01/31T20:00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20-00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00-00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-0a-31T20:00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T2a:00:00Z"), &utc));
    CHECK_EQ_I64(test, utc, 4242);
    CHECK(test, facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00Z"), &utc));
    CHECK(test, utc > 0);
}

static void t_refuses_iso_year_and_month_bounds(ctest_t *test) {
    int64_t utc = 4242;
    CHECK(test, facebook_parse_iso_utc(core_str_from_cstr("1970-01-01T00:00:00Z"), &utc));
    CHECK(test, facebook_parse_iso_utc(core_str_from_cstr("2199-12-31T23:59:59Z"), &utc));
    utc = 4242;
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("1969-12-31T23:59:59Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2200-01-01T00:00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-00-10T00:00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-13-10T00:00:00Z"), &utc));
    CHECK_EQ_I64(test, utc, 4242);
}

static void t_refuses_iso_day_bounds(ctest_t *test) {
    int64_t utc = 4242;
    CHECK(test, facebook_parse_iso_utc(core_str_from_cstr("2024-02-29T23:59:59Z"), &utc));
    utc = 4242;
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-00T00:00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-32T00:00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-02-30T00:00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-02-29T00:00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2100-02-29T00:00:00Z"), &utc));
    CHECK_EQ_I64(test, utc, 4242);
}

static void t_refuses_iso_time_bounds(ctest_t *test) {
    int64_t utc = 4242;
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T24:00:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:60:00Z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:60Z"), &utc));
    CHECK_EQ_I64(test, utc, 4242);
}

static void t_accepts_iso_zone_forms(ctest_t *test) {
    int64_t utc = 0;
    CHECK(test, facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00Z"), &utc));
    CHECK(test, facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00+0000"), &utc));
    CHECK(test, facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00-0000"), &utc));
    CHECK(test, facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00+0130"), &utc));
    CHECK(test, facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00+01:30"), &utc));
    CHECK(test, facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00-05:00"), &utc));
}

static void t_refuses_bad_iso_zone_suffix(ctest_t *test) {
    int64_t utc = 4242;
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00z"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00+2400"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00+0060"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00+01:3"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00+01030"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00Zx"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00Z00"), &utc));
    CHECK(test, !facebook_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:000"), &utc));
    CHECK_EQ_I64(test, utc, 4242);
}

CTEST_SUITE("facebook_common_refusal",
            {"refuses_null_and_empty_digits", t_refuses_null_and_empty_digits},
            {"refuses_invalid_post_id_shapes", t_refuses_invalid_post_id_shapes},
            {"refuses_invalid_post_id_characters", t_refuses_invalid_post_id_characters},
            {"refuses_invalid_compound_id_shapes", t_refuses_invalid_compound_id_shapes},
            {"refuses_invalid_compound_id_characters", t_refuses_invalid_compound_id_characters},
            {"refuses_url_scheme_and_size", t_refuses_url_scheme_and_size},
            {"refuses_url_bad_bytes_and_slash", t_refuses_url_bad_bytes_and_slash},
            {"refuses_url_host_forms", t_refuses_url_host_forms},
            {"refuses_url_host_characters", t_refuses_url_host_characters},
            {"refuses_url_ports", t_refuses_url_ports},
            {"refuses_bad_utf8_count_arguments", t_refuses_bad_utf8_count_arguments},
            {"refuses_null_or_short_iso_time", t_refuses_null_or_short_iso_time},
            {"refuses_malformed_iso_time_digits", t_refuses_malformed_iso_time_digits},
            {"refuses_iso_year_and_month_bounds", t_refuses_iso_year_and_month_bounds},
            {"refuses_iso_day_bounds", t_refuses_iso_day_bounds},
            {"refuses_iso_time_bounds", t_refuses_iso_time_bounds},
            {"accepts_iso_zone_forms", t_accepts_iso_zone_forms},
            {"refuses_bad_iso_zone_suffix", t_refuses_bad_iso_zone_suffix})
