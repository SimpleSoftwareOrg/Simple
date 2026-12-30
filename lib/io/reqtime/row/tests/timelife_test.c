#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/row/timelife.h"

static timelife made_life(void) {
    timelife life = {.kind = TIMELIFE_START, .ended = TIMEROW_WHOLE, .began_us = INT64_C(1800000005000000), .log_bytes = 5000000000u, .whole_us = 9000000};
    timelife_digits(life.host, core_str_from_cstr("0123456789abcdef"));
    timelife_digits(life.application, core_str_from_cstr("fedcba987654"));
    return life;
}

static void sealed(const timelife *life, unsigned char *bytes) {
    timerow row = timelife_row(life);
    timerow_seal_as(&row, TIMEROW_LAYOUT_LIFE);
    memcpy(bytes, &row, sizeof row);
}

static void t_a_life_is_read_back_and_is_no_request(ctest_t *test) {
    static unsigned char bytes[TIMEROW_BYTES];
    static timerow row;
    const timelife life = made_life();
    timelife found;
    sealed(&life, bytes);
    CHECK(test, timelife_read(bytes, &found));
    CHECK_EQ_I64(test, found.began_us, life.began_us);
    CHECK_EQ_U64(test, found.log_bytes, 5000000000u);
    CHECK_EQ_U64(test, found.whole_us, 9000000);
    CHECK(test, core_str_eq(timelife_text(found.host), core_str_from_cstr("0123456789ab")));
    CHECK(test, core_str_eq(timelife_text(found.application), core_str_from_cstr("fedcba987654")));
    CHECK_EQ_U64(test, timelife_text(found.before).len, 0);
    CHECK(test, !timerow_read(bytes, &row));
    CHECK_EQ_STR(test, timelife_kind_name(found.kind), "start");
}

static void t_a_request_is_no_life_and_a_life_with_a_changed_byte_neither(ctest_t *test) {
    static unsigned char bytes[TIMEROW_BYTES];
    const timelife life = made_life();
    timerow row = {.kind = TIMEROW_PAGE, .ended = TIMEROW_WHOLE};
    timelife found;
    timerow_seal(&row);
    memcpy(bytes, &row, sizeof bytes);
    CHECK(test, !timelife_read(bytes, &found));
    for (size_t place = 0; place < TIMEROW_BYTES; place++) {
        sealed(&life, bytes);
        bytes[place] ^= 1u;
        CHECK(test, !timelife_read(bytes, &found));
    }
}

static void t_what_is_no_digest_is_left_empty(ctest_t *test) {
    char digits[TIMELIFE_DIGITS];
    timelife_digits(digits, core_str_from_cstr("0123456789a"));
    CHECK_EQ_U64(test, timelife_text(digits).len, 0);
    timelife_digits(digits, core_str_from_cstr("0123456789xy"));
    CHECK_EQ_U64(test, timelife_text(digits).len, 0);
}

static void t_a_life_of_no_known_kind_or_with_other_signs_is_no_life(ctest_t *test) {
    static unsigned char bytes[TIMEROW_BYTES];
    static const uint8_t wrong[][2] = {{0, TIMEROW_WHOLE}, {TIMELIFE_KINDS, TIMEROW_WHOLE}, {TIMELIFE_STOP, 0}, {TIMELIFE_STOP, TIMEROW_ENDS}};
    timelife life;
    timelife found;
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        life = made_life();
        life.kind = wrong[index][0];
        life.ended = wrong[index][1];
        sealed(&life, bytes);
        CHECK(test, !timelife_read(bytes, &found));
    }
    life = made_life();
    life.host[3] = ',';
    sealed(&life, bytes);
    CHECK(test, !timelife_read(bytes, &found));
    CHECK_EQ_STR(test, timelife_kind_name(TIMELIFE_KINDS), "other");
}

CTEST_SUITE("timelife", {"a_life_is_read_back_and_is_no_request", t_a_life_is_read_back_and_is_no_request},
            {"a_request_is_no_life_and_a_life_with_a_changed_byte_neither", t_a_request_is_no_life_and_a_life_with_a_changed_byte_neither},
            {"what_is_no_digest_is_left_empty", t_what_is_no_digest_is_left_empty},
            {"a_life_of_no_known_kind_or_with_other_signs_is_no_life", t_a_life_of_no_known_kind_or_with_other_signs_is_no_life})
