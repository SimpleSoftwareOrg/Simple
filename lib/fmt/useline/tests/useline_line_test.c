#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/useline/useline.h"
#include "lib/fmt/useline/useline_good.h"
#include "lib/fmt/useline/useline_refused.h"

enum { LINE_TEST_ROOM = USELINE_LINE_MOST + 16 };

typedef struct line_test_row {
    uint32_t number;
    useline_line line;
} line_test_row;

static char line_test_room[LINE_TEST_ROOM];
static char line_test_made[LINE_TEST_ROOM];
static useline_line line_test_record;
static useline_line line_test_zero;
static core_buf_t line_test_buf;

static bool useline_test_next_line(core_str_t *rest, core_str_t *line) {
    if (rest->len == 0) return false;
    (void)core_str_split_once(*rest, core_str_from_cstr("\n"), line, rest);
    return true;
}

static core_str_t useline_test_good_line(uint32_t wanted) {
    core_str_t rest = core_str_from_cstr((const char *)useline_good);
    core_str_t line = {NULL, 0};
    for (uint32_t number = 1; useline_test_next_line(&rest, &line); number++) {
        if (number == wanted) return line;
    }
    return (core_str_t){NULL, 0};
}

static useline_fault useline_test_fault_of(core_str_t word) {
    if (core_str_eq(word, core_str_from_cstr("kind"))) return USELINE_E_KIND;
    if (core_str_eq(word, core_str_from_cstr("version"))) return USELINE_E_VERSION;
    if (core_str_eq(word, core_str_from_cstr("fields"))) return USELINE_E_FIELDS;
    if (core_str_eq(word, core_str_from_cstr("value"))) return USELINE_E_VALUE;
    if (core_str_eq(word, core_str_from_cstr("sign"))) return USELINE_E_SIGN;
    return USELINE_GOOD;
}

static void useline_test_expect_refused(ctest_t *test, core_str_t text, useline_fault expected) {
    memset(&line_test_record, 0x5A, sizeof line_test_record);
    CHECK_EQ_I64(test, useline_read(text, &line_test_record), expected);
    CHECK(test, memcmp(&line_test_record, &line_test_zero, sizeof line_test_record) == 0);
}

static void useline_test_expect_not_written(ctest_t *test, const useline_line *line) {
    CHECK(test, core_buf_init(&line_test_buf, line_test_room, sizeof line_test_room));
    core_buf_put_str(&line_test_buf, core_str_from_cstr("ab"));
    CHECK(test, !useline_write(&line_test_buf, line));
    CHECK(test, !core_buf_overflow(&line_test_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&line_test_buf), "ab");
}

static void useline_test_replace_field(core_str_t line, uint32_t target, core_str_t *out) {
    core_str_t rest = line;
    core_str_t part = {NULL, 0};
    uint32_t index = 0;
    (void)core_buf_init(&line_test_buf, line_test_made, sizeof line_test_made);
    while (rest.len != 0 || index == target) {
        bool more = core_str_split_once(rest, core_str_from_cstr("\t"), &part, &rest);
        if (index > 0) core_buf_put_char(&line_test_buf, '\t');
        core_buf_put_str(&line_test_buf, index == target ? core_str_from_cstr("marker_name") : part);
        index++;
        if (!more) break;
    }
    *out = core_buf_str(&line_test_buf);
}

static uint32_t useline_test_field_count(core_str_t line) {
    uint32_t count = 1;
    for (size_t index = 0; index < line.len; index++) {
        if (line.ptr[index] == '\t') count++;
    }
    return count;
}

static void t_every_good_line_is_written_back(ctest_t *test) {
    core_str_t rest = core_str_from_cstr((const char *)useline_good);
    core_str_t line = {NULL, 0};
    uint32_t seen = 0;
    while (useline_test_next_line(&rest, &line)) {
        CHECK_EQ_I64(test, useline_read(line, &line_test_record), USELINE_GOOD);
        CHECK(test, core_buf_init(&line_test_buf, line_test_room, sizeof line_test_room));
        CHECK(test, useline_write(&line_test_buf, &line_test_record));
        CHECK(test, core_str_eq(core_buf_str(&line_test_buf), line));
        seen++;
    }
    CHECK_EQ_U64(test, seen, 25);
}

static void t_every_refused_line_says_why(ctest_t *test) {
    core_str_t rest = core_str_from_cstr((const char *)useline_refused);
    core_str_t row = {NULL, 0};
    core_str_t word = {NULL, 0};
    core_str_t line = {NULL, 0};
    uint32_t seen = 0;
    while (useline_test_next_line(&rest, &row)) {
        CHECK(test, core_str_split_once(row, core_str_from_cstr(" "), &word, &line));
        useline_fault expected = useline_test_fault_of(word);
        CHECK(test, expected != USELINE_GOOD);
        useline_test_expect_refused(test, line, expected);
        seen++;
    }
    CHECK_EQ_U64(test, seen, 98);
}

static void useline_test_expect_record(ctest_t *test, const useline_line *expected) {
    CHECK_EQ_I64(test, line_test_record.kind, expected->kind);
    CHECK_EQ_U64(test, line_test_record.session, expected->session);
    CHECK_EQ_I64(test, line_test_record.order, expected->order);
    CHECK_EQ_I64(test, line_test_record.screen, expected->screen);
    CHECK_EQ_I64(test, line_test_record.element, expected->element);
    CHECK_EQ_I64(test, line_test_record.what, expected->what);
    CHECK_EQ_I64(test, line_test_record.touched, expected->touched);
    CHECK_EQ_I64(test, line_test_record.length_s, expected->length_s);
    CHECK_EQ_I64(test, line_test_record.browser, expected->browser);
    CHECK_EQ_I64(test, line_test_record.browser_version, expected->browser_version);
    CHECK_EQ_I64(test, line_test_record.platform, expected->platform);
    CHECK_EQ_I64(test, line_test_record.width_tens, expected->width_tens);
    CHECK_EQ_I64(test, line_test_record.height_tens, expected->height_tens);
    CHECK_EQ_I64(test, line_test_record.brand, expected->brand);
    CHECK_EQ_I64(test, line_test_record.reacted_us, expected->reacted_us);
    CHECK_EQ_I64(test, line_test_record.sent_us, expected->sent_us);
    CHECK_EQ_I64(test, line_test_record.answered_us, expected->answered_us);
    CHECK_EQ_I64(test, line_test_record.drawn_us, expected->drawn_us);
}

static const line_test_row line_test_rows[] = {
    {1, {.kind = USELINE_BEGINS, .session = 0xa1, .browser = 1, .browser_version = 140, .platform = 1,
         .width_tens = 41, .height_tens = 89, .brand = 8}},
    {8, {.kind = USELINE_ENDS, .session = 0xa1, .length_s = 95}},
    {3, {.kind = USELINE_SEEN, .session = 0xa1, .order = 2, .screen = 0x59ffbb85, .element = 0xc4adc675}},
    {4, {.kind = USELINE_USED, .session = 0xa1, .order = 3, .screen = 0x59ffbb85, .element = 0xc4adc675}},
    {6, {.kind = USELINE_GHOST, .session = 0xa1, .order = 5, .what = 2, .screen = 0x59ffbb85, .element = 0xc4adc675}},
    {7, {.kind = USELINE_FORM_LEFT, .session = 0xa1, .order = 6, .touched = 2, .screen = 0x59ffbb85,
         .element = 0x919a0c3d}},
    {9, {.kind = USELINE_TAP, .session = 0xb2, .order = 17, .reacted_us = 8000, .sent_us = 9000, .answered_us = 120000,
         .drawn_us = 136000, .what = 1, .screen = 0x59ffbb85, .element = 0xc4adc675}},
    {10, {.kind = USELINE_TAP, .session = 0xb2, .order = 18, .reacted_us = -1, .sent_us = -1, .answered_us = -1,
          .drawn_us = -1, .what = 4, .screen = 0x59ffbb85, .element = -1}},
};

static void t_the_fields_are_read(ctest_t *test) {
    for (size_t index = 0; index < sizeof line_test_rows / sizeof line_test_rows[0]; index++) {
        core_str_t line = useline_test_good_line(line_test_rows[index].number);
        CHECK_EQ_I64(test, useline_read(line, &line_test_record), USELINE_GOOD);
        useline_test_expect_record(test, &line_test_rows[index].line);
    }
}

static void useline_test_read_visit(ctest_t *test, const char *browser, const char *platform, const char *brand) {
    (void)core_buf_init(&line_test_buf, line_test_made, sizeof line_test_made);
    core_buf_put_str(&line_test_buf, core_str_from_cstr("b\t1\t00000000000000a1\t"));
    core_buf_put_str(&line_test_buf, core_str_from_cstr(browser));
    core_buf_put_str(&line_test_buf, core_str_from_cstr("\t140\t"));
    core_buf_put_str(&line_test_buf, core_str_from_cstr(platform));
    core_buf_put_str(&line_test_buf, core_str_from_cstr("\t41\t89\t"));
    core_buf_put_str(&line_test_buf, core_str_from_cstr(brand));
    CHECK_EQ_I64(test, useline_read(core_buf_str(&line_test_buf), &line_test_record), USELINE_GOOD);
}

static void t_a_browser_has_the_number_of_the_catalog(ctest_t *test) {
    static const char *const words[] = {"other", "chrome", "edge", "firefox", "safari", "samsung", "none"};
    for (int64_t number = 0; number < 7; number++) {
        useline_test_read_visit(test, words[number], "other", "-");
        CHECK_EQ_I64(test, line_test_record.browser, number);
    }
    line_test_record.browser = 7;
    useline_test_expect_not_written(test, &line_test_record);
}

static void t_a_platform_has_the_number_of_the_catalog(ctest_t *test) {
    static const char *const words[] = {"other", "android", "ios", "linux", "macos", "windows"};
    for (int64_t number = 0; number < 6; number++) {
        useline_test_read_visit(test, "other", words[number], "-");
        CHECK_EQ_I64(test, line_test_record.platform, number);
    }
    line_test_record.platform = 6;
    useline_test_expect_not_written(test, &line_test_record);
}

static void t_a_brand_has_the_number_of_its_place(ctest_t *test) {
    static const char *const words[] = {"other",   "apple", "google",  "huawei", "motorola", "nokia",
                                        "oneplus", "oppo",  "samsung", "sony",   "vivo",     "xiaomi"};
    for (int64_t number = 0; number < 12; number++) {
        useline_test_read_visit(test, "other", "other", words[number]);
        CHECK_EQ_I64(test, line_test_record.brand, number);
        CHECK_EQ_STR(test, useline_brand(number), words[number]);
    }
}

static void t_a_number_of_64_bits_is_not_a_missing_one(ctest_t *test) {
    static const char text[] =
        "t\t1\t00000000000000b2\t17\t18446744073709551615\t9000\t120000\t136000\t1\t59ffbb85\tc4adc675";
    useline_test_expect_refused(test, core_str_from_cstr(text), USELINE_E_VALUE);
}

static void t_a_control_sign_is_refused(ctest_t *test) {
    static const unsigned char bad[] = {0x0A, 0x0D, 0x00, 0x7F, 0x80, 0xC3};
    core_str_t base = useline_test_good_line(3);
    for (size_t index = 0; index < sizeof bad; index++) {
        memcpy(line_test_made, base.ptr, base.len);
        line_test_made[base.len] = (char)bad[index];
        useline_test_expect_refused(test, (core_str_t){line_test_made, base.len + 1}, USELINE_E_SIGN);
    }
    memcpy(line_test_made, base.ptr, base.len);
    line_test_made[1] = 0x0A;
    useline_test_expect_refused(test, (core_str_t){line_test_made, base.len}, USELINE_E_SIGN);
}

static void t_the_longest_line_has_a_border(ctest_t *test) {
    memcpy(line_test_made, "u\t1\t", 4);
    memset(line_test_made + 4, 'a', USELINE_LINE_MOST - 4);
    useline_test_expect_refused(test, (core_str_t){line_test_made, USELINE_LINE_MOST}, USELINE_E_FIELDS);
    line_test_made[USELINE_LINE_MOST] = 'a';
    useline_test_expect_refused(test, (core_str_t){line_test_made, USELINE_LINE_MOST + 1}, USELINE_E_LONG);
}

static void t_r11_a_text_fits_into_no_field(ctest_t *test) {
    core_str_t rest = core_str_from_cstr((const char *)useline_good);
    core_str_t line = {NULL, 0};
    while (useline_test_next_line(&rest, &line)) {
        uint32_t fields = useline_test_field_count(line);
        for (uint32_t target = 0; target < fields; target++) {
            core_str_t broken = {NULL, 0};
            useline_test_replace_field(line, target, &broken);
            memset(&line_test_record, 0x5A, sizeof line_test_record);
            CHECK(test, useline_read(broken, &line_test_record) != USELINE_GOOD);
            CHECK(test, memcmp(&line_test_record, &line_test_zero, sizeof line_test_record) == 0);
        }
    }
}

static void t_a_value_out_of_range_is_not_written(ctest_t *test) {
    CHECK_EQ_I64(test, useline_read(useline_test_good_line(17), &line_test_record), USELINE_GOOD);
    line_test_record.order = 0;
    useline_test_expect_not_written(test, &line_test_record);
    line_test_record.order = USELINE_ORDER_MOST + 1;
    useline_test_expect_not_written(test, &line_test_record);
    line_test_record.order = 1;
    line_test_record.screen = -1;
    useline_test_expect_not_written(test, &line_test_record);
    line_test_record.screen = 0;
    line_test_record.element = (int64_t)UINT32_MAX + 1;
    useline_test_expect_not_written(test, &line_test_record);
    CHECK_EQ_I64(test, useline_read(useline_test_good_line(21), &line_test_record), USELINE_GOOD);
    line_test_record.what = USELINE_GHOSTS + 1;
    useline_test_expect_not_written(test, &line_test_record);
    CHECK_EQ_I64(test, useline_read(useline_test_good_line(13), &line_test_record), USELINE_GOOD);
    line_test_record.brand = 12;
    useline_test_expect_not_written(test, &line_test_record);
    line_test_record.brand = 0;
    line_test_record.browser = -1;
    useline_test_expect_not_written(test, &line_test_record);
    line_test_record.kind = USELINE_KINDS;
    useline_test_expect_not_written(test, &line_test_record);
}

static void t_a_full_buffer_is_left_as_it_was(ctest_t *test) {
    core_str_t line = useline_test_good_line(14);
    CHECK_EQ_U64(test, line.len, 22);
    CHECK_EQ_I64(test, useline_read(line, &line_test_record), USELINE_GOOD);
    CHECK(test, core_buf_init(&line_test_buf, line_test_room, 23));
    CHECK(test, useline_write(&line_test_buf, &line_test_record));
    CHECK(test, core_str_eq(core_buf_str(&line_test_buf), line));
    CHECK(test, core_buf_init(&line_test_buf, line_test_room, 22));
    CHECK(test, !useline_write(&line_test_buf, &line_test_record));
    CHECK(test, !core_buf_overflow(&line_test_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&line_test_buf), "");
}

static void t_a_brand_has_a_word(ctest_t *test) {
    CHECK_EQ_STR(test, useline_brand(0), "other");
    CHECK_EQ_STR(test, useline_brand(8), "samsung");
    CHECK_EQ_STR(test, useline_brand(11), "xiaomi");
    CHECK_EQ_STR(test, useline_brand(12), "");
    CHECK_EQ_STR(test, useline_brand(-1), "");
}

CTEST_SUITE(
    "useline_line",
    {"every_good_line_is_written_back", t_every_good_line_is_written_back},
    {"every_refused_line_says_why", t_every_refused_line_says_why},
    {"the_fields_are_read", t_the_fields_are_read},
    {"a_browser_has_the_number_of_the_catalog", t_a_browser_has_the_number_of_the_catalog},
    {"a_platform_has_the_number_of_the_catalog", t_a_platform_has_the_number_of_the_catalog},
    {"a_brand_has_the_number_of_its_place", t_a_brand_has_the_number_of_its_place},
    {"a_number_of_64_bits_is_not_a_missing_one", t_a_number_of_64_bits_is_not_a_missing_one},
    {"a_control_sign_is_refused", t_a_control_sign_is_refused},
    {"the_longest_line_has_a_border", t_the_longest_line_has_a_border},
    {"r11_a_text_fits_into_no_field", t_r11_a_text_fits_into_no_field},
    {"a_value_out_of_range_is_not_written", t_a_value_out_of_range_is_not_written},
    {"a_full_buffer_is_left_as_it_was", t_a_full_buffer_is_left_as_it_was},
    {"a_brand_has_a_word", t_a_brand_has_a_word})
