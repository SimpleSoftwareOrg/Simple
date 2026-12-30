#include "tools/measure/times/timesprint.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/row/timelife.h"

enum { TEXT_BYTES = 4096 };

static char text[TEXT_BYTES];
static size_t text_len;
static bool refusing;
static timesprint print;

static bool keep_text(void *context, const char *bytes, size_t length) {
    (void)context;
    if (refusing || length > sizeof text - 1u - text_len) return false;
    memcpy(text + text_len, bytes, length);
    text_len += length;
    text[text_len] = '\0';
    return true;
}

static void print_anew(void) {
    text_len = 0;
    text[0] = '\0';
    refusing = false;
    memset(&print, 0, sizeof print);
    print.write = keep_text;
}

static void row_put(unsigned char *bytes, uint32_t whole_us) {
    timerow row = {.kind = TIMEROW_CALL, .ended = TIMEROW_WHOLE, .status = 200, .failed = 1, .lost = 7, .began_us = INT64_C(1800000005000000),
                   .whole_us = whole_us, .wait_us = 1, .own_us = 2, .sync_us = 3, .outside_us = 4, .still_us = 5, .send_us = 6, .reader_us = 7, .longest_us = 8,
                   .bytes_in = 9, .bytes_out = 10, .syncs = 11, .calls = 12};
    timerow_name(&row, core_str_from_cstr("calendar.upcoming"));
    timerow_seal(&row);
    memcpy(bytes, &row, sizeof row);
}

static void t_a_row_is_one_line_of_named_columns(ctest_t *test) {
    static unsigned char bytes[TIMEROW_BYTES];
    print_anew();
    row_put(bytes, 21);
    CHECK(test, timesprint_head(&print) && timesprint_take(&print, bytes, sizeof bytes));
    CHECK_EQ_STR(test, text,
                 "began_us,kind,name,status,ended,failed,whole_us,wait_us,own_us,sync_us,outside_us,still_us,send_us,reader_us,longest_us,bytes_in,"
                 "bytes_out,syncs,calls,lost\n1800000005000000,call,calendar.upcoming,200,whole,1,21,1,2,3,4,5,6,7,8,9,10,11,12,7\n");
}

static void tap_put(unsigned char *bytes) {
    const timetap tap = {.kind = TIMETAP_PRESS, .ended = TIMETAP_DRAWN, .told_us = INT64_C(1800000005000000), .numbers = {21, 22}, .reacted_ms = 1,
                         .sent_ms = {2, 4}, .answered_ms = {3, 5}, .drawn_ms = 6, .missed = 7, .lost = 8};
    timerow row = timetap_row(&tap);
    timerow_seal_as(&row, TIMEROW_LAYOUT_TAP);
    memcpy(bytes, &row, sizeof row);
}

static void life_put(unsigned char *bytes) {
    const timelife life = {.kind = TIMELIFE_START, .ended = TIMEROW_WHOLE, .began_us = INT64_C(1800000005000000)};
    timerow row = timelife_row(&life);
    timerow_seal_as(&row, TIMEROW_LAYOUT_LIFE);
    memcpy(bytes, &row, sizeof row);
}

static void t_taps_and_requests_are_printed_apart_and_counted(ctest_t *test) {
    static unsigned char bytes[3 * TIMEROW_BYTES];
    row_put(bytes, 1);
    tap_put(bytes + TIMEROW_BYTES);
    row_put(bytes + 2 * TIMEROW_BYTES, 2);
    print_anew();
    print.taps = true;
    CHECK(test, timesprint_head(&print) && timesprint_take(&print, bytes, sizeof bytes));
    CHECK_EQ_STR(test, text,
                 "told_us,kind,ended,number,number_2,reacted_ms,sent_ms,answered_ms,sent_2_ms,answered_2_ms,drawn_ms,missed,lost\n"
                 "1800000005000000,press,drawn,21,22,1,2,3,4,5,6,7,8\n");
    CHECK(test, print.rows == 1 && print.others == 2 && print.skipped == 0);
    print_anew();
    CHECK(test, timesprint_take(&print, bytes, sizeof bytes));
    CHECK(test, print.rows == 2 && print.others == 1 && print.skipped == 0);
}

static void t_a_row_of_a_life_is_of_another_kind_and_not_torn(ctest_t *test) {
    static unsigned char bytes[3 * TIMEROW_BYTES];
    row_put(bytes, 1);
    life_put(bytes + TIMEROW_BYTES);
    row_put(bytes + 2 * TIMEROW_BYTES, 2);
    print_anew();
    CHECK(test, timesprint_take(&print, bytes, sizeof bytes));
    CHECK(test, print.rows == 2 && print.others == 1 && print.skipped == 0);
}

static void t_rows_after_a_torn_one_are_found_again(ctest_t *test) {
    static unsigned char bytes[4 * TIMEROW_BYTES];
    static const size_t torn[] = {1, 3, 4, 50, TIMEROW_BYTES - 1};
    for (size_t index = 0; index < sizeof torn / sizeof torn[0]; index++) {
        print_anew();
        row_put(bytes, 1);
        row_put(bytes + TIMEROW_BYTES, 2);
        row_put(bytes + TIMEROW_BYTES + torn[index], 3);
        row_put(bytes + 2 * TIMEROW_BYTES + torn[index], 4);
        CHECK(test, timesprint_take(&print, bytes, 3 * TIMEROW_BYTES + torn[index]));
        timesprint_end(&print);
        CHECK_EQ_U64(test, print.rows, 3);
        CHECK_EQ_U64(test, print.skipped, torn[index]);
    }
}

static void t_the_cut_of_the_input_changes_nothing(ctest_t *test) {
    static unsigned char bytes[3 * TIMEROW_BYTES];
    for (uint32_t row = 0; row < 3; row++) row_put(bytes + (size_t)row * TIMEROW_BYTES, row);
    for (size_t part = 1; part < 2 * TIMEROW_BYTES; part += 37) {
        print_anew();
        for (size_t place = 0; place < sizeof bytes; place += part) {
            CHECK(test, timesprint_take(&print, bytes + place, sizeof bytes - place < part ? sizeof bytes - place : part));
        }
        timesprint_end(&print);
        CHECK(test, print.rows == 3 && print.skipped == 0);
    }
}

static void t_an_output_that_fails_ends_the_reading(ctest_t *test) {
    static unsigned char bytes[TIMEROW_BYTES];
    print_anew();
    row_put(bytes, 1);
    refusing = true;
    CHECK(test, !timesprint_take(&print, bytes, sizeof bytes));
    refusing = false;
    CHECK(test, !timesprint_take(&print, bytes, sizeof bytes));
    CHECK_EQ_U64(test, print.rows, 0);
}

CTEST_SUITE("timesprint",
            {"taps_and_requests_are_printed_apart_and_counted", t_taps_and_requests_are_printed_apart_and_counted},
            {"a_row_of_a_life_is_of_another_kind_and_not_torn", t_a_row_of_a_life_is_of_another_kind_and_not_torn},
            {"a_row_is_one_line_of_named_columns", t_a_row_is_one_line_of_named_columns},
            {"rows_after_a_torn_one_are_found_again", t_rows_after_a_torn_one_are_found_again},
            {"the_cut_of_the_input_changes_nothing", t_the_cut_of_the_input_changes_nothing},
            {"an_output_that_fails_ends_the_reading", t_an_output_that_fails_ends_the_reading})
