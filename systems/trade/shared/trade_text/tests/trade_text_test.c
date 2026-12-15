#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/shared/trade_text/trade_text.h"

static void keeps(ctest_t *test, const char *from, const char *kept) {
    char into[8];
    memset(into, 'x', sizeof into);
    trade_text_keep(into, from, sizeof into);
    CHECK_EQ_STR(test, into, kept);
    CHECK_EQ_U64(test, into[sizeof into - 1u], 0);
}

static void t_a_short_text_is_kept_whole(ctest_t *test) {
    keeps(test, "", "");
    keeps(test, "Rum", "Rum");
    keeps(test, "Ром", "Ром");
    keeps(test, "1234567", "1234567");
}

static void t_a_long_text_ends_before_the_letter_that_does_not_fit(ctest_t *test) {
    keeps(test, "12345678", "1234567");
    keeps(test, "ЖЖЖЖ", "ЖЖЖ");
    keeps(test, "aЖЖЖЖ", "aЖЖЖ");
    keeps(test, "12345€", "12345");
    keeps(test, "1234😀", "1234");
}

static void t_bytes_that_are_all_inside_a_letter_leave_nothing(ctest_t *test) {
    keeps(test, "\x80\x80\x80\x80\x80\x80\x80\x80", "");
}

static void t_no_room_writes_nothing(ctest_t *test) {
    char into[2] = {'a', 'b'};
    trade_text_keep(into, "Rum", 0);
    CHECK_EQ_U64(test, into[0], 'a');
    trade_text_keep(into, "Rum", 1);
    CHECK_EQ_U64(test, into[0], 0);
    CHECK_EQ_U64(test, into[1], 'b');
}

CTEST_SUITE("trade_text",
            {"a_short_text_is_kept_whole", t_a_short_text_is_kept_whole},
            {"a_long_text_ends_before_the_letter_that_does_not_fit", t_a_long_text_ends_before_the_letter_that_does_not_fit},
            {"bytes_that_are_all_inside_a_letter_leave_nothing", t_bytes_that_are_all_inside_a_letter_leave_nothing},
            {"no_room_writes_nothing", t_no_room_writes_nothing})
