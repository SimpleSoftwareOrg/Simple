#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/felt/pageserve_felt.h"

enum { FELT_ROOM = 1024 };

static pageserve_felt felt;

static webhead_bytes felt_bytes(const char *text) {
    static unsigned char bytes[FELT_ROOM];
    size_t len = strlen(text);
    if (len > sizeof bytes) return (webhead_bytes){0};
    memcpy(bytes, text, len);
    return (webhead_bytes){.bytes = bytes, .len = len};
}

static uint32_t felt_count(const char *text) {
    pageserve_felt_read(felt_bytes(text), &felt);
    return felt.count;
}

static bool felt_linked(uint32_t index, const uint32_t *want) {
    return memcmp(felt.taps[index].links_ms, want, sizeof felt.taps[index].links_ms) == 0;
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

static const char FELT_TWO[] = "1.0.12.15.140.0.0.171.1.2.3,2.0.0.20.0.0.0.25.3.3.0";

static void t_the_links_go_to_their_taps_and_change_nothing_else(ctest_t *test) {
    static pageserve_felt before;
    CHECK_EQ_U64(test, felt_count(FELT_TWO), 2);
    before = felt;
    pageserve_felt_links(felt_bytes("4200.2.3.9.10.1014,1.0.0.0.0.3600000"), &felt);
    CHECK(test, felt_linked(0, (const uint32_t[]){4200, 2, 3, 9, 10, 1014}));
    CHECK(test, felt_linked(1, (const uint32_t[]){1, 0, 0, 0, 0, 3600000}));
    for (uint32_t index = 0; index < 2; index++) memset(felt.taps[index].links_ms, 0, sizeof felt.taps[index].links_ms);
    CHECK_EQ_MEM(test, &felt, sizeof felt, &before, sizeof before);
}

static void t_wrong_links_cost_no_tap(ctest_t *test) {
    static const char *const wrong[] = {"", "1.2.3.4.5.6", "1.2.3.4.5.6,", "1.2.3.4.5.6,1.2.3.4.5", "1.2.3.4.5.6,1.2.3.4.5.6.7",
                                        "1.2.3.4.5.6,1.2.3.4.5.6,1.2.3.4.5.6", "1.2.3.4.5.6,1.2.3.4.5.3600001", "01.2.3.4.5.6,1.2.3.4.5.6",
                                        "1.2.3.4.5.6;1.2.3.4.5.6", "1.2.3.4.5.6,1.2.3.4.5.a", "1.2.3.4.5.6,1.2..4.5.6"};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK_EQ_U64(test, felt_count(FELT_TWO), 2);
        pageserve_felt_links(felt_bytes(wrong[index]), &felt);
        CHECK_EQ_U64(test, felt.count, 2);
        CHECK(test, felt.taps[0].drawn_ms == 171 && felt.taps[1].sent_ms[0] == 20);
        CHECK(test, felt_linked(0, (const uint32_t[TIMETAP_LINKS]){0}) && felt_linked(1, (const uint32_t[TIMETAP_LINKS]){0}));
    }
}

static void t_links_without_a_tap_are_none(ctest_t *test) {
    CHECK_EQ_U64(test, felt_count("a"), 0);
    pageserve_felt_links(felt_bytes("1.2.3.4.5.6"), &felt);
    CHECK_EQ_U64(test, felt.count, 0);
    CHECK(test, felt_linked(0, (const uint32_t[TIMETAP_LINKS]){0}));
}

CTEST_SUITE("pageserve_felt_read", {"two_taps_are_read_field_by_field", t_two_taps_are_read_field_by_field},
            {"the_most_of_each_field_is_the_last_that_counts", t_the_most_of_each_field_is_the_last_that_counts},
            {"one_wrong_sign_and_nothing_counts", t_one_wrong_sign_and_nothing_counts},
            {"four_taps_are_read_and_five_are_none", t_four_taps_are_read_and_five_are_none},
            {"the_links_go_to_their_taps_and_change_nothing_else", t_the_links_go_to_their_taps_and_change_nothing_else},
            {"wrong_links_cost_no_tap", t_wrong_links_cost_no_tap},
            {"links_without_a_tap_are_none", t_links_without_a_tap_are_none})
