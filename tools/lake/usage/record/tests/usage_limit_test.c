#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/record/usage_record.h"

static const char full_line[] = "lamp\tsession-1\tfive_hour\t1700000000000\t720000\t1700000100000\t0\thistory";

static usage_limit given;
static usage_limit found;
static char written[USAGE_LIMIT_LINE_BYTES + 1];

static bool reads(const char *text) {
    return usage_limit_read(&found, core_str_from_cstr(text));
}

static bool writes(const usage_limit *limit) {
    core_buf_t line;
    return core_buf_init(&line, written, sizeof written) && usage_limit_write(limit, &line);
}

static bool same_after_writing(void) {
    return writes(&given) && reads(written) && memcmp(&given, &found, sizeof given) == 0;
}

static void fill(usage_limit *limit) {
    memset(limit, 0, sizeof *limit);
    memcpy(limit->account, "lamp", 5);
    memcpy(limit->session, "session-1", 10);
    memcpy(limit->window, "five_hour", 10);
    memcpy(limit->source, "history", 8);
    limit->time_ms = 1700000000000;
    limit->used_known = true;
    limit->used_ppm = 720000;
    limit->reset_known = true;
    limit->reset_ms = 1700000100000;
}

static void t_a_full_limit_comes_back_equal(ctest_t *test) {
    fill(&given);
    CHECK(test, same_after_writing());
    CHECK_EQ_STR(test, written, full_line);
    given.used_ppm = UINT32_MAX;
    CHECK(test, same_after_writing());
}

static void t_an_unknown_share_stays_unknown(ctest_t *test) {
    CHECK(test, reads("\ts\tseven_day\t5\t\t9\t1\ttranscript"));
    CHECK(test, !found.used_known && found.reset_known && found.refused);
    CHECK(test, writes(&found));
    CHECK_EQ_STR(test, written, "\ts\tseven_day\t5\t\t9\t1\ttranscript");
    fill(&given);
    given.used_known = false;
    given.used_ppm = 0;
    CHECK(test, same_after_writing());
}

static void t_an_unknown_reset_stays_unknown(ctest_t *test) {
    CHECK(test, reads("lamp\t\tseven_day\t5\t0\t\t0\t"));
    CHECK(test, found.used_known && !found.reset_known && !found.refused);
    CHECK(test, writes(&found));
    CHECK_EQ_STR(test, written, "lamp\t\tseven_day\t5\t0\t\t0\t");
    fill(&given);
    given.reset_known = false;
    given.reset_ms = 0;
    CHECK(test, same_after_writing());
}

static void t_an_unknown_window_name_is_kept(ctest_t *test) {
    CHECK(test, reads("lamp\t\tnew window:x\t5\t10\t\t0\thistory"));
    CHECK_EQ_STR(test, found.window, "new window:x");
    CHECK(test, reads("lamp\t\tseven_day_overage_included\t5\t10\t\t0\thistory"));
    CHECK_EQ_STR(test, found.window, "seven_day_overage_included");
}

static char *text_of(usage_limit *limit, uint32_t field, size_t *most) {
    char *const texts[] = {limit->account, limit->session, limit->window, limit->source};
    *most = field == 0 ? USAGE_ACCOUNT_BYTES : USAGE_TEXT_BYTES;
    return texts[field];
}

static void t_a_bad_byte_is_refused_in_each_text(ctest_t *test) {
    static const char bad[] = {'\t', '\n', '\r', '\x01', '\x1f', '\x7f', '\x80', '\xff'};
    uint32_t field;
    uint32_t index;
    size_t most;
    for (field = 0; field < 4; field++) {
        for (index = 0; index < sizeof bad; index++) {
            fill(&given);
            text_of(&given, field, &most)[1] = bad[index];
            CHECK(test, !writes(&given));
            CHECK_EQ_STR(test, written, "");
        }
    }
}

static bool reads_with(uint32_t column, const char *value, size_t length) {
    static char text[1024];
    static const char *const values[] = {"a", "s", "w", "1", "2", "3", "1", "o"};
    core_buf_t line;
    uint32_t index;
    bool begun = core_buf_init(&line, text, sizeof text);
    for (index = 0; index < 8; index++) {
        if (index > 0) core_buf_put_char(&line, '\t');
        if (index == column) core_buf_put(&line, value, length);
        if (index != column) core_buf_put_str(&line, core_str_from_cstr(values[index]));
    }
    return begun && !core_buf_overflow(&line) && usage_limit_read(&found, core_buf_str(&line));
}

static void t_the_reader_refuses_a_bad_byte_in_each_text(ctest_t *test) {
    static const uint32_t columns[] = {0, 1, 2, 7};
    static const char bad[] = {'\t', '\n', '\r', '\0', '\x1f', '\x7f', '\x80', '\xff'};
    char text[2] = {'a', '~'};
    uint32_t place;
    uint32_t index;
    for (place = 0; place < 4; place++) {
        text[1] = '~';
        CHECK(test, reads_with(columns[place], text, 2));
        for (index = 0; index < sizeof bad; index++) {
            text[1] = bad[index];
            CHECK(test, !reads_with(columns[place], text, 2));
        }
    }
}

static void t_a_text_one_byte_too_long_is_refused(ctest_t *test) {
    static const uint32_t columns[] = {0, 1, 2, 7};
    char longest[USAGE_TEXT_BYTES + 1];
    uint32_t field;
    size_t most = 0;
    memset(longest, 'x', sizeof longest);
    for (field = 0; field < 4; field++) {
        fill(&given);
        memset(text_of(&given, field, &most), 'x', most);
        text_of(&given, field, &most)[most] = '\0';
        CHECK(test, same_after_writing());
        text_of(&given, field, &most)[most] = 'x';
        CHECK(test, !writes(&given));
        CHECK(test, reads_with(columns[field], longest, most));
        CHECK(test, !reads_with(columns[field], longest, most + 1));
    }
}

static bool refuses_number(uint32_t column) {
    static const char *const refused[] = {"-1", "+1", "01", "00", " 1", "1 ", "1.0", "18446744073709551616"};
    uint32_t index;
    for (index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        if (reads_with(column, refused[index], strlen(refused[index]))) return false;
    }
    return true;
}

static bool reads_up_to(uint32_t column, const char *most, const char *above) {
    return reads_with(column, "0", 1) && reads_with(column, most, strlen(most)) && !reads_with(column, above, strlen(above));
}

static void t_numbers_are_plain_decimals_in_their_range(ctest_t *test) {
    uint32_t column;
    for (column = 3; column < 7; column++) CHECK(test, refuses_number(column));
    CHECK(test, reads_up_to(3, "9223372036854775807", "9223372036854775808"));
    CHECK(test, reads_up_to(4, "4294967295", "4294967296"));
    CHECK(test, reads_up_to(5, "9223372036854775807", "9223372036854775808"));
    CHECK(test, reads_up_to(6, "1", "2"));
}

static void t_a_limit_needs_window_time_and_flag(ctest_t *test) {
    CHECK(test, !reads_with(2, "", 0));
    CHECK(test, !reads_with(3, "", 0));
    CHECK(test, !reads_with(6, "", 0));
    CHECK(test, reads_with(4, "", 0) && !found.used_known);
    CHECK(test, reads_with(5, "", 0) && !found.reset_known);
}

static void t_a_line_has_eight_fields(ctest_t *test) {
    static const usage_limit empty;
    CHECK(test, reads(full_line));
    CHECK(test, !reads(""));
    CHECK(test, !reads("lamp\t\tseven_day\t5\t0\t\t0"));
    CHECK(test, memcmp(&found, &empty, sizeof empty) == 0);
    CHECK(test, !reads("lamp\t\tseven_day\t5\t0\t\t0\thistory\t"));
    CHECK(test, !reads("lamp\t\tseven_day\t5\t0\t\t0\thistory\n"));
    CHECK(test, !usage_limit_read(NULL, core_str_from_cstr(full_line)));
}

static void t_the_writer_refuses_what_cannot_be_read(ctest_t *test) {
    fill(&given);
    given.window[0] = '\0';
    CHECK(test, !writes(&given));
    fill(&given);
    given.time_ms = -1;
    CHECK(test, !writes(&given));
    fill(&given);
    given.reset_ms = -1;
    CHECK(test, !writes(&given));
    CHECK(test, !writes(NULL));
    fill(&given);
    CHECK(test, !usage_limit_write(&given, NULL));
}

static void t_the_longest_line_fits_exactly(ctest_t *test) {
    core_buf_t line;
    uint32_t field;
    size_t most = 0;
    fill(&given);
    for (field = 0; field < 4; field++) {
        memset(text_of(&given, field, &most), 'x', most);
        text_of(&given, field, &most)[most] = '\0';
    }
    given.used_ppm = UINT32_MAX;
    given.time_ms = INT64_MAX;
    given.reset_ms = INT64_MAX;
    given.refused = true;
    CHECK(test, same_after_writing());
    CHECK_EQ_U64(test, strlen(written), USAGE_LIMIT_LINE_BYTES);
    CHECK(test, core_buf_init(&line, written, sizeof written - 1));
    CHECK(test, !usage_limit_write(&given, &line));
    CHECK_EQ_U64(test, core_buf_len(&line), 0);
}

CTEST_SUITE("usage_limit", {"a_full_limit_comes_back_equal", t_a_full_limit_comes_back_equal},
            {"an_unknown_share_stays_unknown", t_an_unknown_share_stays_unknown},
            {"an_unknown_reset_stays_unknown", t_an_unknown_reset_stays_unknown},
            {"an_unknown_window_name_is_kept", t_an_unknown_window_name_is_kept},
            {"a_bad_byte_is_refused_in_each_text", t_a_bad_byte_is_refused_in_each_text},
            {"the_reader_refuses_a_bad_byte_in_each_text", t_the_reader_refuses_a_bad_byte_in_each_text},
            {"a_text_one_byte_too_long_is_refused", t_a_text_one_byte_too_long_is_refused},
            {"numbers_are_plain_decimals_in_their_range", t_numbers_are_plain_decimals_in_their_range},
            {"a_limit_needs_window_time_and_flag", t_a_limit_needs_window_time_and_flag},
            {"a_line_has_eight_fields", t_a_line_has_eight_fields},
            {"the_writer_refuses_what_cannot_be_read", t_the_writer_refuses_what_cannot_be_read},
            {"the_longest_line_fits_exactly", t_the_longest_line_fits_exactly})
