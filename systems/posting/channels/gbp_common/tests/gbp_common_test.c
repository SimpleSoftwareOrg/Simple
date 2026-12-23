#include "ctest/ctest.h"
#include "systems/posting/channels/gbp_common/gbp_common.h"

static void t_limits_are_pinned_by_value(ctest_t *test) {
    CHECK_EQ_U64(test, GBP_CHANNEL_SLOT, 3);
    CHECK_EQ_U64(test, GBP_SERVICE, 3);
    CHECK_EQ_U64(test, GBP_SUMMARY_MAX_CHARS, 1500);
    CHECK_EQ_U64(test, GBP_TITLE_MAX_CHARS, 58);
    CHECK_EQ_U64(test, GBP_MEDIA_MAX, 1);
    CHECK_EQ_U64(test, GBP_REMOTE_NAME_MAX, 128);
    CHECK_EQ_U64(test, GBP_SEARCH_URL_MAX, 512);
    CHECK_EQ_U64(test, GBP_ERROR_MSG_MAX, 128);
    CHECK_EQ_U64(test, GBP_LIST_PAGE_SIZE, 20);
}

static void t_utc_to_civil_crosses_midnight_with_venue_offset(ctest_t *test) {
    gbp_civil local;
    CHECK(test, gbp_utc_to_civil(1769889600, 7200, &local));
    CHECK_EQ_I64(test, local.year, 2026);
    CHECK_EQ_U64(test, local.month, 1);
    CHECK_EQ_U64(test, local.day, 31);
    CHECK_EQ_U64(test, local.hours, 22);
    CHECK_EQ_U64(test, local.minutes, 0);
    CHECK_EQ_U64(test, local.seconds, 0);
    CHECK(test, gbp_utc_to_civil(1769911200, 7200, &local));
    CHECK_EQ_I64(test, local.year, 2026);
    CHECK_EQ_U64(test, local.month, 2);
    CHECK_EQ_U64(test, local.day, 1);
    CHECK_EQ_U64(test, local.hours, 4);
}

static void t_utc_to_civil_handles_leap_day_and_negative_offset(ctest_t *test) {
    gbp_civil local;
    CHECK(test, gbp_utc_to_civil(1709251199, 0, &local));
    CHECK_EQ_I64(test, local.year, 2024);
    CHECK_EQ_U64(test, local.month, 2);
    CHECK_EQ_U64(test, local.day, 29);
    CHECK_EQ_U64(test, local.hours, 23);
    CHECK_EQ_U64(test, local.minutes, 59);
    CHECK_EQ_U64(test, local.seconds, 59);
    CHECK(test, gbp_utc_to_civil(1769911200, -18000, &local));
    CHECK_EQ_I64(test, local.year, 2026);
    CHECK_EQ_U64(test, local.month, 1);
    CHECK_EQ_U64(test, local.day, 31);
    CHECK_EQ_U64(test, local.hours, 21);
}

static void t_utc_to_civil_rejects_out_of_range(ctest_t *test) {
    gbp_civil local;
    CHECK(test, !gbp_utc_to_civil(0, 0, &local));
    CHECK(test, !gbp_utc_to_civil(-1, 0, &local));
    CHECK(test, !gbp_utc_to_civil(7258032000, 0, &local));
    CHECK(test, !gbp_utc_to_civil(1769889600, -43201, &local));
    CHECK(test, !gbp_utc_to_civil(1769889600, 50401, &local));
}

static void t_rfc3339_parses_z_fraction_and_offsets(ctest_t *test) {
    int64_t utc = 0;
    CHECK(test, gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T20:00:00Z"), &utc));
    CHECK_EQ_I64(test, utc, 1769889600);
    CHECK(test, gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T20:00:00.123456Z"), &utc));
    CHECK_EQ_I64(test, utc, 1769889600);
    CHECK(test, gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T22:00:00+02:00"), &utc));
    CHECK_EQ_I64(test, utc, 1769889600);
    CHECK(test, gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T15:00:00-05:00"), &utc));
    CHECK_EQ_I64(test, utc, 1769889600);
}

static void t_rfc3339_rejects_bad_dates_and_trailing_bytes(ctest_t *test) {
    int64_t utc = 0;
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr(""), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-02-29T12:00:00Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-13-01T12:00:00Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T24:00:00Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T20:00:00.Z"), &utc));
    CHECK(test, !gbp_parse_rfc3339_utc(core_str_from_cstr("2026-01-31T20:00:00Zx"), &utc));
}

static void t_utf8_count_handles_cyrillic_and_rejects_bad_bytes(ctest_t *test) {
    size_t count = 0;
    static const unsigned char bad[] = {'o', 'k', 0xff};
    CHECK(test, gbp_utf8_count(core_str_from_cstr("\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82"), &count));
    CHECK_EQ_U64(test, count, 6);
    CHECK(test, !gbp_utf8_count((core_str_t){(const char *)bad, sizeof bad}, &count));
    CHECK(test, !gbp_utf8_count((core_str_t){NULL, 1}, &count));
}

static void t_valid_post_name_and_short_id(ctest_t *test) {
    core_str_t good = core_str_from_cstr("accounts/100001/locations/200002/localPosts/post-abc_1");
    core_str_t short_id = gbp_short_post_id(good);
    CHECK(test, gbp_valid_post_name(good));
    CHECK(test, core_str_eq(short_id, core_str_from_cstr("post-abc_1")));
    CHECK(test, !gbp_valid_post_name(core_str_from_cstr("accounts//locations/2/localPosts/3")));
    CHECK(test, !gbp_valid_post_name(core_str_from_cstr("accounts/1/locations/2/localPosts/3/extra")));
    CHECK(test, !gbp_valid_post_name(core_str_from_cstr("accounts/1/locations/2/localPosts/")));
}

static void t_location_is_read_from_the_name(ctest_t *test) {
    core_str_t good = core_str_from_cstr("accounts/100001/locations/200002/localPosts/9");
    CHECK(test, core_str_eq(gbp_post_location(good), core_str_from_cstr("200002")));
    CHECK_EQ_U64(test, gbp_post_location(core_str_from_cstr("9")).len, 0);
    CHECK_EQ_U64(test, gbp_post_location(core_str_from_cstr("accounts/1/localPosts/9/locations/2")).len, 0);
}

static void t_place_id_holds_only_letters_digits_and_dashes(ctest_t *test) {
    static const char *const bad[] = {"", ".", "..", "1.2", "1/2", "1?2", "1%2e", "1 2", "1\n"};
    CHECK(test, gbp_valid_place_id(core_str_from_cstr("aZ-09_")));
    CHECK(test, !gbp_valid_place_id((core_str_t){NULL, 1}));
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !gbp_valid_place_id(core_str_from_cstr(bad[index])));
}

static void t_valid_https_url_checks_scheme_and_bytes(ctest_t *test) {
    CHECK(test, gbp_valid_https_url(core_str_from_cstr("https://media.example/poster.jpg")));
    CHECK(test, !gbp_valid_https_url(core_str_from_cstr("http://media.example/poster.jpg")));
    CHECK(test, !gbp_valid_https_url(core_str_from_cstr("https://")));
    CHECK(test, !gbp_valid_https_url(core_str_from_cstr("https:///path")));
    CHECK(test, !gbp_valid_https_url(core_str_from_cstr("https://media.example/a b")));
}

CTEST_SUITE("gbp_common",
            {"limits_are_pinned_by_value", t_limits_are_pinned_by_value},
            {"utc_to_civil_crosses_midnight_with_venue_offset", t_utc_to_civil_crosses_midnight_with_venue_offset},
            {"utc_to_civil_handles_leap_day_and_negative_offset", t_utc_to_civil_handles_leap_day_and_negative_offset},
            {"utc_to_civil_rejects_out_of_range", t_utc_to_civil_rejects_out_of_range},
            {"rfc3339_parses_z_fraction_and_offsets", t_rfc3339_parses_z_fraction_and_offsets},
            {"rfc3339_rejects_bad_dates_and_trailing_bytes", t_rfc3339_rejects_bad_dates_and_trailing_bytes},
            {"utf8_count_handles_cyrillic_and_rejects_bad_bytes", t_utf8_count_handles_cyrillic_and_rejects_bad_bytes},
            {"valid_post_name_and_short_id", t_valid_post_name_and_short_id},
            {"location_is_read_from_the_name", t_location_is_read_from_the_name},
            {"place_id_holds_only_letters_digits_and_dashes", t_place_id_holds_only_letters_digits_and_dashes},
            {"valid_https_url_checks_scheme_and_bytes", t_valid_https_url_checks_scheme_and_bytes})
