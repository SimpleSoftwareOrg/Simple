#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/sets/catalog/sets_subject.h"

static const uint8_t january_2027_brand_2[16] = {0x53, 0x51, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t distinct_bytes[16] = {0x04, 0x03, 0x02, 0x01, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

static void t_the_bytes_are_the_golden_ones(ctest_t *test) {
    sets_span january = {.first_day = 20819, .brand = 2};
    sets_span distinct = {.first_day = 0x01020304, .brand = 8};
    uint8_t subject[16];
    memset(subject, 0xff, sizeof subject);
    CHECK(test, sets_subject_build(3, &january, subject));
    CHECK(test, memcmp(subject, january_2027_brand_2, 16) == 0);
    memset(subject, 0xff, sizeof subject);
    CHECK(test, sets_subject_build(2, &distinct, subject));
    CHECK(test, memcmp(subject, distinct_bytes, 16) == 0);
}

static void t_the_golden_bytes_read_back(ctest_t *test) {
    sets_span span = {0};
    CHECK(test, sets_subject_read(3, january_2027_brand_2, &span));
    CHECK_EQ_U64(test, span.first_day, 20819);
    CHECK_EQ_U64(test, span.brand, 2);
    CHECK(test, sets_subject_read(2, distinct_bytes, &span));
    CHECK_EQ_U64(test, span.first_day, 0x01020304);
    CHECK_EQ_U64(test, span.brand, 8);
}

static void t_a_week_and_a_month_of_one_day_differ_only_by_kind(ctest_t *test) {
    sets_span span = {.first_day = 20819, .brand = 1};
    uint8_t week[16];
    uint8_t month[16];
    CHECK(test, sets_subject_build(2, &span, week));
    CHECK(test, sets_subject_build(3, &span, month));
    CHECK(test, memcmp(week, month, 16) == 0);
}

static void t_only_a_week_and_a_month_have_a_span(ctest_t *test) {
    sets_span span = {.first_day = 5, .brand = 1};
    uint8_t subject[16] = {0};
    for (uint32_t kind = 0; kind < 256; kind++) {
        bool wanted = kind == 2 || kind == 3;
        CHECK(test, sets_subject_build((uint8_t)kind, &span, subject) == wanted);
        CHECK(test, sets_subject_read((uint8_t)kind, january_2027_brand_2, &span) == wanted);
        span = (sets_span){.first_day = 5, .brand = 1};
    }
}

static void t_a_brand_is_1_to_8(ctest_t *test) {
    for (uint32_t brand = 0; brand < 256; brand++) {
        bool wanted = brand >= 1 && brand <= 8;
        sets_span span = {.first_day = 20819, .brand = (uint8_t)brand};
        uint8_t subject[16] = {0x53, 0x51, 0, 0, (uint8_t)brand};
        CHECK(test, sets_subject_read(2, subject, &span) == wanted);
        CHECK(test, sets_subject_build(2, &span, subject) == wanted);
    }
}

static void t_bytes_5_to_15_are_zero(ctest_t *test) {
    for (uint32_t place = 5; place < 16; place++) {
        sets_span span = {.first_day = 9, .brand = 7};
        uint8_t subject[16];
        memcpy(subject, january_2027_brand_2, sizeof subject);
        subject[place] = 1;
        CHECK(test, !sets_subject_read(3, subject, &span));
        CHECK_EQ_U64(test, span.first_day, 9);
        CHECK_EQ_U64(test, span.brand, 7);
    }
}

static void t_any_first_day_is_taken(ctest_t *test) {
    static const uint32_t days[] = {0, 1, 20820, 20821, UINT32_MAX};
    for (uint32_t index = 0; index < sizeof days / sizeof days[0]; index++) {
        sets_span span = {.first_day = days[index], .brand = 1};
        sets_span back = {0};
        uint8_t subject[16];
        CHECK(test, sets_subject_build(2, &span, subject));
        CHECK(test, sets_subject_read(2, subject, &back));
        CHECK_EQ_U64(test, back.first_day, days[index]);
    }
}

static void t_a_refusal_writes_nothing(ctest_t *test) {
    sets_span span = {.first_day = 20819, .brand = 9};
    uint8_t subject[16];
    uint8_t before[16];
    memset(subject, 0xa5, sizeof subject);
    memset(before, 0xa5, sizeof before);
    CHECK(test, !sets_subject_build(3, &span, subject));
    CHECK(test, memcmp(subject, before, 16) == 0);
    CHECK(test, !sets_subject_build(3, NULL, subject));
    CHECK(test, !sets_subject_build(3, &span, NULL));
    CHECK(test, !sets_subject_read(3, NULL, &span));
    CHECK(test, !sets_subject_read(3, january_2027_brand_2, NULL));
}

CTEST_SUITE("sets_subject",
            {"the_bytes_are_the_golden_ones", t_the_bytes_are_the_golden_ones},
            {"the_golden_bytes_read_back", t_the_golden_bytes_read_back},
            {"a_week_and_a_month_of_one_day_differ_only_by_kind", t_a_week_and_a_month_of_one_day_differ_only_by_kind},
            {"only_a_week_and_a_month_have_a_span", t_only_a_week_and_a_month_have_a_span},
            {"a_brand_is_1_to_8", t_a_brand_is_1_to_8},
            {"bytes_5_to_15_are_zero", t_bytes_5_to_15_are_zero},
            {"any_first_day_is_taken", t_any_first_day_is_taken},
            {"a_refusal_writes_nothing", t_a_refusal_writes_nothing})
