#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/row/timetap.h"

static timetap made_tap(void) {
    return (timetap){.kind = TIMETAP_GO, .ended = TIMETAP_DRAWN, .told_us = INT64_C(1800000005000000), .numbers = {INT64_C(1800000004000000), 0},
                     .reacted_ms = 12, .sent_ms = {15, 0}, .answered_ms = {140, 0}, .drawn_ms = 171, .missed = 2, .links_ms = {4200, 2, 3, 9, 10, 1014}};
}

static void sealed(const timetap *tap, unsigned char *bytes) {
    timerow row = timetap_row(tap);
    timerow_seal_as(&row, TIMEROW_LAYOUT_TAP);
    memcpy(bytes, &row, sizeof row);
}

static void t_a_tap_is_read_back_and_is_no_request(ctest_t *test) {
    static unsigned char bytes[TIMEROW_BYTES];
    static timerow row;
    const timetap tap = made_tap();
    timetap found;
    sealed(&tap, bytes);
    CHECK(test, timetap_read(bytes, &found));
    CHECK_EQ_I64(test, found.told_us, tap.told_us);
    CHECK_EQ_MEM(test, found.numbers, sizeof found.numbers, tap.numbers, sizeof tap.numbers);
    CHECK(test, found.reacted_ms == 12 && found.sent_ms[0] == 15 && found.answered_ms[0] == 140 && found.drawn_ms == 171 && found.missed == 2);
    CHECK_EQ_MEM(test, found.links_ms, sizeof found.links_ms, tap.links_ms, sizeof tap.links_ms);
    CHECK(test, found.links_ms[TIMETAP_REST] == 4200 && found.links_ms[TIMETAP_ACTED] == 1014);
    CHECK(test, !timerow_read(bytes, &row));
    CHECK_EQ_STR(test, timetap_kind_name(found.kind), "go");
    CHECK_EQ_STR(test, timetap_end_name(found.ended), "drawn");
}

static void t_a_request_is_no_tap_and_a_tap_with_a_changed_byte_neither(ctest_t *test) {
    static unsigned char bytes[TIMEROW_BYTES];
    const timetap tap = made_tap();
    timerow row = {.kind = TIMEROW_PAGE, .ended = TIMEROW_WHOLE};
    timetap found;
    timerow_seal(&row);
    memcpy(bytes, &row, sizeof bytes);
    CHECK(test, !timetap_read(bytes, &found));
    for (size_t place = 0; place < TIMEROW_BYTES; place++) {
        sealed(&tap, bytes);
        bytes[place] ^= 1u;
        CHECK(test, !timetap_read(bytes, &found));
    }
}

static void t_a_tap_of_no_known_kind_or_end_is_no_tap(ctest_t *test) {
    static unsigned char bytes[TIMEROW_BYTES];
    static const uint8_t wrong[][2] = {{0, TIMETAP_DRAWN}, {TIMETAP_KINDS, TIMETAP_DRAWN}, {TIMETAP_GO, 0}, {TIMETAP_GO, TIMETAP_ENDS}};
    timetap found;
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        timetap tap = made_tap();
        tap.kind = wrong[index][0];
        tap.ended = wrong[index][1];
        sealed(&tap, bytes);
        CHECK(test, !timetap_read(bytes, &found));
    }
    CHECK_EQ_STR(test, timetap_kind_name(0), "other");
    CHECK_EQ_STR(test, timetap_end_name(TIMETAP_ENDS), "other");
}

CTEST_SUITE("timetap", {"a_tap_is_read_back_and_is_no_request", t_a_tap_is_read_back_and_is_no_request},
            {"a_request_is_no_tap_and_a_tap_with_a_changed_byte_neither", t_a_request_is_no_tap_and_a_tap_with_a_changed_byte_neither},
            {"a_tap_of_no_known_kind_or_end_is_no_tap", t_a_tap_of_no_known_kind_or_end_is_no_tap})
