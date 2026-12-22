#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static void reviews_answer_audit_time_accept(ctest_t *test, const char *text, int64_t utc, uint32_t nanos) {
    reviews_answer_stamp stamp;
    CHECK(test, reviews_answer_parse_rfc3339(core_str_from_cstr(text), &stamp));
    CHECK_EQ_I64(test, stamp.utc, utc);
    CHECK_EQ_U64(test, stamp.nanos, nanos);
    CHECK_EQ_U64(test, stamp.reserved, 0);
}

static void reviews_answer_audit_time_reject_list(ctest_t *test, const char *const *texts, size_t count) {
    reviews_answer_stamp stamp;
    for (size_t index = 0; index < count; index++) {
        stamp.utc = 12345;
        stamp.nanos = 7;
        stamp.reserved = 0;
        CHECK(test, !reviews_answer_parse_rfc3339(core_str_from_cstr(texts[index]), &stamp));
        CHECK_EQ_I64(test, stamp.utc, 12345);
        CHECK_EQ_U64(test, stamp.nanos, 7);
    }
}

static void reviews_answer_audit_time_rfc3339_offsets(ctest_t *test) {
    reviews_answer_audit_time_accept(test, "2026-02-01T00:00:00Z", 1769904000, 0);
    reviews_answer_audit_time_accept(test, "2026-02-01T00:00:00+00:00", 1769904000, 0);
    reviews_answer_audit_time_accept(test, "2026-02-01T00:00:00-00:00", 1769904000, 0);
    reviews_answer_audit_time_accept(test, "2026-02-01T00:00:00+23:59", 1769817660, 0);
    reviews_answer_audit_time_accept(test, "2026-02-01T00:00:00-23:59", 1769990340, 0);
    reviews_answer_audit_time_accept(test, "2026-02-01T08:00:00+02:00", 1769925600, 0);
    reviews_answer_audit_time_accept(test, "2026-02-01T08:00:00-02:00", 1769940000, 0);
    reviews_answer_audit_time_accept(test, "2026-02-01t10:00:00z", 1769940000, 0);
    reviews_answer_audit_time_accept(test, "1970-01-01T00:00:00-01:00", 3600, 0);
}

static void reviews_answer_audit_time_rfc3339_fractions(ctest_t *test) {
    reviews_answer_audit_time_accept(test, "2026-02-01T08:00:00.000000000Z", 1769932800, 0);
    reviews_answer_audit_time_accept(test, "2026-02-01T08:00:00.000000001Z", 1769932800, 1);
    reviews_answer_audit_time_accept(test, "2026-02-01T08:00:00.123456789Z", 1769932800, 123456789);
    reviews_answer_audit_time_accept(test, "2026-02-01T08:00:00.1234567899Z", 1769932800, 123456789);
    reviews_answer_audit_time_accept(test, "2026-02-01T08:00:00.999999999Z", 1769932800, 999999999);
    reviews_answer_audit_time_accept(test, "2026-02-01T10:00:00.5+02:00", 1769932800, 500000000);
}

static void reviews_answer_audit_time_leap_day_and_year_bounds(ctest_t *test) {
    static const char *const bad_dates[] = {
        "1900-02-29T00:00:00Z", "2100-02-29T00:00:00Z", "2026-02-29T00:00:00Z",
        "2026-04-31T00:00:00Z", "2026-00-01T00:00:00Z", "2026-13-01T00:00:00Z",
        "2026-01-00T00:00:00Z", "0000-01-01T00:00:00Z", "1969-12-31T23:59:59Z",
        "1970-01-01T00:00:00+01:00", "10000-01-01T00:00:00Z"
    };
    reviews_answer_audit_time_accept(test, "2024-02-29T00:00:00Z", 1709164800, 0);
    reviews_answer_audit_time_accept(test, "2000-02-29T00:00:00Z", 951782400, 0);
    reviews_answer_audit_time_accept(test, "1970-01-01T00:00:00Z", 0, 0);
    reviews_answer_audit_time_accept(test, "9999-12-31T23:59:59Z", 253402300799, 0);
    reviews_answer_audit_time_reject_list(test, bad_dates, sizeof bad_dates / sizeof bad_dates[0]);
}

static void reviews_answer_audit_time_leap_second_60_accepted(ctest_t *test) {
    reviews_answer_audit_time_accept(test, "2016-12-31T23:59:60Z", 1483228800, 0);
    reviews_answer_audit_time_accept(test, "2026-06-30T23:59:60Z", 1782864000, 0);
    reviews_answer_audit_time_accept(test, "2026-02-01T08:00:60+00:00", 1769932860, 0);
    reviews_answer_audit_time_accept(test, "2026-02-01T23:59:60Z", 1769990400, 0);
}

static void reviews_answer_audit_time_date_shape_refused(ctest_t *test) {
    static const char *const bad_shapes[] = {
        "not-a-date", "2026-02-01", "2026-02-01 08:00:00Z", "2026-02-01T08:00:00",
        "2026/02/01T08:00:00Z", "2026-2-01T08:00:00Z", "2026-02-1T08:00:00Z",
        "abcd-02-01T08:00:00Z", "2026-ab-01T08:00:00Z", "2026-02-abT08:00:00Z",
        "2026-02-01X08:00:00Z", "2026-02-01T08-00:00Z", "2026-02-01T08:00-00Z"
    };
    reviews_answer_audit_time_reject_list(test, bad_shapes, sizeof bad_shapes / sizeof bad_shapes[0]);
}

static void reviews_answer_audit_time_clock_and_zone_refused(ctest_t *test) {
    static const char *const bad_clock_zone[] = {
        "2026-02-01T24:00:00Z", "2026-02-01T23:60:00Z", "2026-02-01T23:59:61Z",
        "2026-02-01T08:00:00.5", "2026-02-01T08:00:00.", "2026-02-01T08:00:00.Z",
        "2026-02-01T08:00:00.z", "2026-02-01T08:00:00+24:00", "2026-02-01T08:00:00-24:00",
        "2026-02-01T08:00:00+00:60", "2026-02-01T08:00:00+02:00x", "2026-02-01T08:00:00+02:0",
        "2026-02-01T08:00:00+0200", "2026-02-01T08:00:00 02:00", "2026-02-01T08:00:00Z "
    };
    reviews_answer_audit_time_reject_list(test, bad_clock_zone, sizeof bad_clock_zone / sizeof bad_clock_zone[0]);
}

static void reviews_answer_audit_time_rfc3339_argument_refusals(ctest_t *test) {
    reviews_answer_stamp stamp;
    CHECK(test, !reviews_answer_parse_rfc3339((core_str_t){NULL, 0}, &stamp));
    CHECK(test, !reviews_answer_parse_rfc3339((core_str_t){NULL, 20}, &stamp));
    CHECK(test, !reviews_answer_parse_rfc3339(core_str_from_cstr("2026-02-01T08:00:00Z"), NULL));
}

static void reviews_answer_audit_time_rating_valid(ctest_t *test) {
    uint16_t milli = 77;
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("0"), &milli));
    CHECK_EQ_U64(test, milli, 0);
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("5"), &milli));
    CHECK_EQ_U64(test, milli, 5000);
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("5.0000"), &milli));
    CHECK_EQ_U64(test, milli, 5000);
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("5.0001"), &milli));
    CHECK_EQ_U64(test, milli, 5000);
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("4.9999"), &milli));
    CHECK_EQ_U64(test, milli, 4999);
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("0.9999"), &milli));
    CHECK_EQ_U64(test, milli, 999);
    CHECK(test, reviews_answer_parse_rating(core_str_from_cstr("0.0009"), &milli));
    CHECK_EQ_U64(test, milli, 0);
}

static void reviews_answer_audit_time_rating_refused(ctest_t *test) {
    static const char *const bad_ratings[] = {
        "5.001", "6", "-1", "+1", "4e0", "01", ".5", "4.", "4a", "4.5x", "4.5.",
        "4..5", "x", "4. 5", " 4"
    };
    uint16_t milli;
    for (size_t index = 0; index < sizeof bad_ratings / sizeof bad_ratings[0]; index++) {
        milli = 77;
        CHECK(test, !reviews_answer_parse_rating(core_str_from_cstr(bad_ratings[index]), &milli));
        CHECK_EQ_U64(test, milli, 77);
    }
    CHECK(test, !reviews_answer_parse_rating((core_str_t){NULL, 0}, &milli));
    CHECK(test, !reviews_answer_parse_rating((core_str_t){NULL, 1}, &milli));
    CHECK(test, !reviews_answer_parse_rating(core_str_from_cstr("4"), NULL));
}


static reviews_answer_work reviews_answer_audit_time_work;
static reviews_answer_item reviews_answer_audit_time_item;
static char reviews_answer_audit_time_body[512];

static bool reviews_answer_audit_time_item_build(char *room, size_t cap, const char *update) {
    static const char prefix[] =
        "{\"reviewId\":\"rev-1\",\"name\":\"n\",\"starRating\":\"FIVE\","
        "\"comment\":\"ok\",\"updateTime\":\"";
    static const char suffix[] = "\"}";
    size_t prefix_len = sizeof prefix - 1U;
    size_t update_len = strlen(update);
    size_t suffix_len = sizeof suffix - 1U;
    if (prefix_len + update_len + suffix_len + 1U > cap) return false;
    memcpy(room, prefix, prefix_len);
    memcpy(room + prefix_len, update, update_len);
    memcpy(room + prefix_len + update_len, suffix, suffix_len + 1U);
    return true;
}

static uint8_t reviews_answer_audit_time_item_parse(const char *update) {
    if (!reviews_answer_audit_time_item_build(reviews_answer_audit_time_body,
                                              sizeof reviews_answer_audit_time_body, update)) return 255;
    memset(&reviews_answer_audit_time_work, 0, sizeof reviews_answer_audit_time_work);
    memset(&reviews_answer_audit_time_item, 0, sizeof reviews_answer_audit_time_item);
    if (!reviews_answer_reader_open(&reviews_answer_audit_time_work.reader,
                                    core_str_from_cstr(reviews_answer_audit_time_body))) return 254;
    if (reviews_answer_next_tok(&reviews_answer_audit_time_work.reader) != JP_BEGIN_OBJ) return 253;
    return reviews_answer_parse_item(&reviews_answer_audit_time_work,
                                     core_str_from_cstr(reviews_answer_audit_time_body),
                                     &reviews_answer_audit_time_item);
}

static void reviews_answer_audit_time_item_update_edges(ctest_t *test) {
    static const char *const updates[] = {
        "2026-02-01T08:00:00+02:00", "2026-02-01T08:00:00-02:00",
        "2026-02-01T10:00:00.123456789+02:00", "2024-02-29T00:00:00Z",
        "1970-01-01T00:00:00Z", "9999-12-31T23:59:59Z", "2016-12-31T23:59:60Z"
    };
    static const int64_t expected_utc[] = {
        1769925600, 1769940000, 1769932800, 1709164800, 0, 253402300799, 1483228800
    };
    static const uint32_t expected_nanos[] = {0, 0, 123456789, 0, 0, 0, 0};
    for (size_t index = 0; index < sizeof updates / sizeof updates[0]; index++) {
        CHECK_EQ_U64(test, reviews_answer_audit_time_item_parse(updates[index]), 0);
        CHECK_EQ_I64(test, reviews_answer_audit_time_item.updated.utc, expected_utc[index]);
        CHECK_EQ_U64(test, reviews_answer_audit_time_item.updated.nanos, expected_nanos[index]);
    }
}

static void reviews_answer_audit_time_item_update_edges_refused(ctest_t *test) {
    static const char *const bad_updates[] = {
        "1969-12-31T23:59:59Z", "0000-01-01T00:00:00Z", "2026-02-01T23:59:61Z",
        "2026-02-01T24:00:00Z", "2026-02-01T08:00:00+24:00", "not-a-date"
    };
    for (size_t index = 0; index < sizeof bad_updates / sizeof bad_updates[0]; index++) {
        CHECK_EQ_U64(test, reviews_answer_audit_time_item_parse(bad_updates[index]), 3);
        CHECK_EQ_I64(test, reviews_answer_audit_time_item.updated.utc, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_time_item.updated.nanos, 0);
    }
}

CTEST_SUITE("reviews_answer_audit_time",
            {"rfc3339_offsets", reviews_answer_audit_time_rfc3339_offsets},
            {"rfc3339_fractions", reviews_answer_audit_time_rfc3339_fractions},
            {"leap_day_and_year_bounds", reviews_answer_audit_time_leap_day_and_year_bounds},
            {"leap_second_60_accepted", reviews_answer_audit_time_leap_second_60_accepted},
            {"date_shape_refused", reviews_answer_audit_time_date_shape_refused},
            {"clock_and_zone_refused", reviews_answer_audit_time_clock_and_zone_refused},
            {"rfc3339_argument_refusals", reviews_answer_audit_time_rfc3339_argument_refusals},
            {"rating_valid", reviews_answer_audit_time_rating_valid},
            {"rating_refused", reviews_answer_audit_time_rating_refused},
            {"item_update_edges", reviews_answer_audit_time_item_update_edges},
            {"item_update_edges_refused", reviews_answer_audit_time_item_update_edges_refused})
