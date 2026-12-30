#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/felt/pageserve_felt.h"

enum { FELT_ROOM = 1024 };

static pageserve_felt felt;

static uint32_t felt_count(const char *text) {
    static unsigned char bytes[FELT_ROOM];
    size_t len = strlen(text);
    if (len > sizeof bytes) return UINT32_MAX;
    memcpy(bytes, text, len);
    pageserve_felt_read((webhead_bytes){.bytes = bytes, .len = len}, &felt);
    return felt.count;
}

static bool felt_times(const timetap *tap, const uint32_t *want) {
    const uint32_t found[] = {tap->reacted_ms, tap->sent_ms[0], tap->answered_ms[0], tap->sent_ms[1], tap->answered_ms[1], tap->drawn_ms, tap->missed};
    return memcmp(found, want, sizeof found) == 0;
}

static void t_two_taps_are_read_field_by_field(ctest_t *test) {
    CHECK_EQ_U64(test, felt_count("1800000004000000.1800000004100000.12.15.140.150.260.271.1.1.3,1800000005000000.0.0.20.0.0.0.0.2.4.0"), 2);
    CHECK_EQ_I64(test, felt.taps[0].numbers[0], INT64_C(1800000004000000));
    CHECK_EQ_I64(test, felt.taps[0].numbers[1], INT64_C(1800000004100000));
    CHECK(test, felt_times(&felt.taps[0], (const uint32_t[]){12, 15, 140, 150, 260, 271, 3}));
    CHECK(test, felt_times(&felt.taps[1], (const uint32_t[]){0, 20, 0, 0, 0, 0, 0}));
    CHECK(test, felt.taps[0].ended == TIMETAP_DRAWN && felt.taps[0].kind == TIMETAP_PRESS);
    CHECK(test, felt.taps[1].ended == TIMETAP_FAILED && felt.taps[1].kind == TIMETAP_NEXT);
    CHECK_EQ_I64(test, felt.taps[1].numbers[1], 0);
}

static void t_the_most_of_each_field_is_the_last_that_counts(ctest_t *test) {
    CHECK_EQ_U64(test, felt_count("9007199254740991.0.3600000.0.0.0.0.0.4.4.1000000"), 1);
    CHECK_EQ_U64(test, felt_count("9007199254740992.0.0.0.0.0.0.0.1.1.0"), 0);
    CHECK_EQ_U64(test, felt_count("1.0.3600001.0.0.0.0.0.1.1.0"), 0);
    CHECK_EQ_U64(test, felt_count("1.0.0.0.0.0.0.0.5.1.0"), 0);
    CHECK_EQ_U64(test, felt_count("1.0.0.0.0.0.0.0.1.5.0"), 0);
    CHECK_EQ_U64(test, felt_count("1.0.0.0.0.0.0.0.1.1.1000001"), 0);
}

static void t_one_wrong_sign_and_nothing_counts(ctest_t *test) {
    static const char *const wrong[] = {"", ".", "1", "1.0.0.0.0.0.0.0.1.1", "1.0.0.0.0.0.0.0.1.1.", "1.0.0.0.0.0.0.0.1.1.0.0", "1.0.0.0.0.0.0.0.1.1.0,",
                                        "1.0.0.0.0.0.0.0.1.1.0 ", "01.0.0.0.0.0.0.0.1.1.0", "-1.0.0.0.0.0.0.0.1.1.0", "1.0.0.0.0.0.0.0.0.1.0",
                                        "1.0.0.0.0.0.0.0.1.0.0", "1..0.0.0.0.0.0.1.1.0", "1.0.0.0.0.0.0.0.1.1.0;1.0.0.0.0.0.0.0.1.1.0", "a.0.0.0.0.0.0.0.1.1.0",
                                        "1.0.0.0.0.0.0.0.1.1.0,1.0.0.0.0.0.0.0.1.9.0", "99999999999999999999999999.0.0.0.0.0.0.0.1.1.0"};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK_EQ_U64(test, felt_count(wrong[index]), 0);
}

static void t_four_taps_are_read_and_five_are_none(ctest_t *test) {
    static const char ONE[] = "1.0.0.0.0.0.0.0.1.1.0";
    static char text[FELT_ROOM];
    (void)snprintf(text, sizeof text, "%s,%s,%s,%s", ONE, ONE, ONE, ONE);
    CHECK_EQ_U64(test, felt_count(text), 4);
    (void)snprintf(text, sizeof text, "%s,%s,%s,%s,%s", ONE, ONE, ONE, ONE, ONE);
    CHECK_EQ_U64(test, felt_count(text), 0);
}

CTEST_SUITE("pageserve_felt_read", {"two_taps_are_read_field_by_field", t_two_taps_are_read_field_by_field},
            {"the_most_of_each_field_is_the_last_that_counts", t_the_most_of_each_field_is_the_last_that_counts},
            {"one_wrong_sign_and_nothing_counts", t_one_wrong_sign_and_nothing_counts},
            {"four_taps_are_read_and_five_are_none", t_four_taps_are_read_and_five_are_none})
