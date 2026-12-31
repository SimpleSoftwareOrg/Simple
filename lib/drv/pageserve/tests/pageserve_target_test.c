#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/pageserve/src/pageserve_internal.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { TARGET_ROOM = 8192, LONGEST_AT = 128 };

static pageserve_target target;

static bool pageserve_target_text(const char *query) {
    core_str_t text = core_str_from_cstr(query);
    webhead_bytes bytes = {.bytes = NULL, .len = text.len};
    memcpy(&bytes.bytes, &text.ptr, sizeof bytes.bytes);
    return pageserve_query_read(bytes, &target);
}

static const char *pageserve_target_repeat(const char *front, size_t count, const char *back) {
    static char text[TARGET_ROOM];
    core_buf_t query;
    if (!core_buf_init(&query, text, sizeof text)) return "";
    core_buf_put_str(&query, core_str_from_cstr(front));
    for (size_t index = 0; index < count; index++) core_buf_put_char(&query, 'a');
    core_buf_put_str(&query, core_str_from_cstr(back));
    return core_buf_cstr(&query);
}

static void pageserve_a_whole_target_reaches_the_club(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_kit_told_look("at=/night/2026-12-26&from=/nights&wide=412&line=38&ground=1"
                                               "&holds=p3.9f2c0d1e2a3b4c5d.212.640.9120&trouble=1,6"), 200);
    CHECK_EQ_STR(test, pageserve_kit_asked.address, "/night/2026-12-26");
    CHECK_EQ_STR(test, pageserve_kit_asked.from, "/nights");
    CHECK_EQ_STR(test, pageserve_kit_asked.holds, "p3.9f2c0d1e2a3b4c5d.212.640.9120");
    CHECK_EQ_STR(test, pageserve_kit_asked.email, "caller01@example.org");
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.wide, 412);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.line, 38);
    CHECK(test, pageserve_kit_asked.ask.ground);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.person.number, 1);
    CHECK_EQ_I64(test, pageserve_kit_asked.ask.now_utc, 1800000000);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.starts, 1);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.counter, 1);
}

static void pageserve_only_address_width_and_line_are_needed(ctest_t *test) {
    CHECK(test, pageserve_target_text("line=38&at=/&wide=412"));
    CHECK(test, !target.ground);
    CHECK_EQ_U64(test, target.from_len + target.holds_len + target.trouble_count, 0);
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38&from=&holds=&ground=0"));
    CHECK(test, !target.ground);
    CHECK(test, !pageserve_target_text("wide=412&line=38"));
    CHECK(test, !pageserve_target_text("at=/&line=38"));
    CHECK(test, !pageserve_target_text("at=/&wide=412"));
}

static void pageserve_a_name_stands_once_and_is_known(ctest_t *test) {
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&at=/"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&ground=1&ground=1"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&other=1"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&AT=/"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&&ground=1"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&ground"));
    CHECK(test, !pageserve_target_text(""));
}

static void pageserve_charts_is_only_1(ctest_t *test) {
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38") && !target.charts);
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38&charts=1") && target.charts);
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&charts=0") && !pageserve_target_text("at=/&wide=412&line=38&charts="));
}

static void pageserve_an_address_is_one_of_ours(ctest_t *test) {
    static const char *const wrong[] = {"at=&wide=412&line=38", "at=nights&wide=412&line=38", "at=/look&wide=412&line=38",
                                        "at=/pic/1&wide=412&line=38", "at=/a..b&wide=412&line=38", "at=/Night&wide=412&line=38",
                                        "at=/a%20&wide=412&line=38", "at=/a?q=b+c&wide=412&line=38", "at=/a?q=b;c&wide=412&line=38",
                                        "at=/&from=/press&wide=412&line=38", "at=/&from=/a:b&wide=412&line=38",
                                        "at=//other.example.org/a&wide=412&line=38", "at=/a//b&wide=412&line=38",
                                        "at=/&from=//other.example.org&wide=412&line=38"};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !pageserve_target_text(wrong[index]));
    CHECK(test, pageserve_target_text("at=/pick/person?for=Bar,then=/a&wide=412&line=38"));
    CHECK_EQ_U64(test, target.address_len, 28);
}

static void pageserve_an_address_has_at_most_128_bytes(ctest_t *test) {
    CHECK(test, pageserve_target_text(pageserve_target_repeat("wide=412&line=38&at=/", LONGEST_AT - 1, "")));
    CHECK_EQ_U64(test, target.address_len, 128);
    CHECK(test, !pageserve_target_text(pageserve_target_repeat("wide=412&line=38&at=/", LONGEST_AT, "")));
    CHECK(test, pageserve_target_text(pageserve_target_repeat("wide=412&line=38&at=/?", LONGEST_AT - 2, "")));
    CHECK(test, !pageserve_target_text(pageserve_target_repeat("wide=412&line=38&at=/?", LONGEST_AT - 1, "")));
    CHECK(test, !pageserve_target_text(pageserve_target_repeat("at=/&wide=412&line=38&from=/", LONGEST_AT, "")));
}

static void pageserve_width_is_200_to_9999(ctest_t *test) {
    CHECK(test, !pageserve_target_text("at=/&line=38&wide=199"));
    CHECK(test, pageserve_target_text("at=/&line=38&wide=200"));
    CHECK(test, pageserve_target_text("at=/&line=38&wide=9999"));
    CHECK_EQ_U64(test, target.wide, 9999);
    CHECK(test, !pageserve_target_text("at=/&line=38&wide=10000"));
    CHECK(test, !pageserve_target_text("at=/&line=38&wide=0412"));
    CHECK(test, !pageserve_target_text("at=/&line=38&wide=4294967708"));
    CHECK(test, !pageserve_target_text("at=/&line=38&wide=-412"));
    CHECK(test, !pageserve_target_text("at=/&line=38&wide="));
}

static void pageserve_a_line_is_6_to_80(ctest_t *test) {
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=5"));
    CHECK(test, pageserve_target_text("at=/&wide=412&line=6"));
    CHECK(test, pageserve_target_text("at=/&wide=412&line=80"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=81"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&ground=2"));
}

static void pageserve_the_settings_of_a_page_are_the_fourth_number(ctest_t *test) {
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.512.2047.32768.65536"));
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.512.2047.32768.81920"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.512.2047.32768.81921"));
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38&holds=p123456789012345.9f2c0d1e2a3b4c5d.512.2047.32768.81920"
                                      ",p123456789012346.9f2c0d1e2a3b4c5d.512.2047.32768.81920"));
    CHECK_EQ_U64(test, target.holds_len, 109);
}

static void pageserve_holds_name_at_most_two_surfaces(ctest_t *test) {
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.1.2.3,p4.0000000000000000.0.0.0"));
    CHECK_EQ_U64(test, target.holds_len, 51);
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p1.9f2c0d1e2a3b4c5d.1.2.3,p2.9f2c0d1e2a3b4c5d.1.2.3,"
                                       "p3.9f2c0d1e2a3b4c5d.1.2.3"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.1.2.3,"));
}

static void pageserve_a_hold_stays_in_the_engines_limits(ctest_t *test) {
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.512.2047.32768"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.513.2047.32768"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.512.2048.32768"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.512.2047.32769"));
}

static void pageserve_a_hold_has_five_parts(ctest_t *test) {
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.1.2"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.1.2.3.4.5"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.1.2.3."));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5.1.2.3"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p3.9F2C0D1E2A3B4C5D.1.2.3"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=.9f2c0d1e2a3b4c5d.1.2.3"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&holds=p-3.9f2c0d1e2a3b4c5d.1.2.3"));
}

static void pageserve_trouble_names_1_to_8_once_each(ctest_t *test) {
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38&trouble=8,7,6,5,4,3,2,1"));
    CHECK_EQ_U64(test, target.trouble_count, 8);
    CHECK_EQ_U64(test, target.troubles[0], 8);
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&trouble=9"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&trouble=0"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&trouble=1,1"));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&trouble="));
}

static void pageserve_the_engines_own_name_is_passed_over(ctest_t *test) {
    CHECK(test, pageserve_target_text("a2uiRendererCapabilities=%7B%22v0.9%22:[]}&at=/&wide=412&line=38"));
    CHECK(test, pageserve_target_text(pageserve_target_repeat("at=/&wide=412&line=38&a2uiRendererCapabilities=", 4096, "")));
    CHECK(test, !pageserve_target_text(pageserve_target_repeat("at=/&wide=412&line=38&a2uiRendererCapabilities=", 4097, "")));
    CHECK(test, !pageserve_target_text("at=/&wide=412&line=38&a2uiRendererCapabilities=\x7f"));
}

static const char WAS_ONE[] = "0123456789abcdef0123456789abcdef";
static const char WAS_OTHER[] = "00000000000000000000000000000000";

static bool pageserve_was_query(const char *value) {
    static char query[TARGET_ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, query, sizeof query)) return false;
    core_buf_put_str(&text, core_str_from_cstr("at=/&wide=412&line=38&was="));
    core_buf_put_str(&text, core_str_from_cstr(value));
    return pageserve_target_text(query);
}

static const char *pageserve_was_numbers(uint32_t count) {
    static char was[TARGET_ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, was, sizeof was)) return "";
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&text, '.');
        for (uint32_t sign = 0; sign < 31; sign++) core_buf_put_char(&text, 'f');
        core_buf_put_u64(&text, index);
    }
    return was;
}

static void pageserve_was_holds_one_to_eight_numbers(ctest_t *test) {
    CHECK(test, pageserve_was_query(WAS_ONE));
    CHECK_EQ_U64(test, target.was_len, 32);
    CHECK_EQ_MEM(test, target.was, target.was_len, WAS_ONE, 32);
    CHECK(test, pageserve_was_query(pageserve_was_numbers(8)));
    CHECK_EQ_U64(test, target.was_len, 263);
    CHECK(test, !pageserve_was_query(pageserve_was_numbers(9)));
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38"));
    CHECK_EQ_U64(test, target.was_len, 0);
}

static void pageserve_was_takes_nothing_else(ctest_t *test) {
    static const char *const wrong[] = {
        "", ".", "0123456789abcdef0123456789abcde", "0123456789abcdef0123456789abcdef0", "0123456789ABCDEF0123456789abcdef",
        "0123456789abcdeg0123456789abcdef", "0123456789abcdef0123456789abcdef.", ".0123456789abcdef0123456789abcdef",
        "0123456789abcdef0123456789abcdef..00000000000000000000000000000000",
        "0123456789abcdef0123456789abcdef.0123456789abcdef0123456789abcdef", "0123456789abcdef0123456789abcdef,1"};
    char twice[128];
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !pageserve_was_query(wrong[index]));
    (void)snprintf(twice, sizeof twice, "%s&was=%s", WAS_ONE, WAS_OTHER);
    CHECK(test, !pageserve_was_query(twice));
}

typedef struct pageserve_emoji_case {
    const char *query;
    bool allowed;
    bool claimed;
} pageserve_emoji_case;

static const pageserve_emoji_case EMOJI_CASES[] = {
    {"at=/&wide=412&line=38", true, false},
    {"at=/&wide=412&line=38&emoji=1", true, true},
    {"at=/&wide=412&line=38&emoji=0", true, false},
    {"at=/&wide=412&line=38&emoji=", true, false},
    {"at=/&wide=412&line=38&emoji=2", true, false},
    {"at=/&wide=412&line=38&emoji=01", true, false},
    {"at=/&wide=412&line=38&emoji=yes", true, false},
    {"at=/&wide=412&line=38&emoji=1&emoji=1", true, false},
    {"at=/&wide=412&line=38&emoji=1&emoji=0", true, false},
    {"at=/&wide=412&line=38&emoji=0&emoji=1", true, false},
    {"at=/&wide=412&line=38&emoji=1&emoji=1&emoji=1", true, false},
    {"at=/&wide=412&line=38&emoji=1234567890123456", true, false},
    {"at=/&wide=412&line=38&emoji=12345678901234567", false, false},
    {"at=/&wide=412&line=38&emoji=1&emoji=12345678901234567", false, false},
    {"at=/&wide=412&line=38&emoji=\x20", false, false},
    {"at=/&wide=412&line=38&emoji=\x7f", false, false},
    {"at=/&wide=412&line=38&emoji=1&emoji=\x7f", false, false},
    {"at=/&wide=412&line=38&emoji=1&EMOJI=1", false, false},
    {"at=/&wide=412&line=38&emoji", false, false},
    {"at=/&wide=412&line=38&emoji=1&ground=1&ground=1", false, false}};

static void pageserve_emoji_is_only_a_single_one(ctest_t *test) {
    for (size_t index = 0; index < sizeof EMOJI_CASES / sizeof EMOJI_CASES[0]; index++) {
        CHECK_EQ_I64(test, pageserve_target_text(EMOJI_CASES[index].query) ? 1 : 0, EMOJI_CASES[index].allowed ? 1 : 0);
        if (EMOJI_CASES[index].allowed) CHECK_EQ_I64(test, target.emoji ? 1 : 0, EMOJI_CASES[index].claimed ? 1 : 0);
    }
}

static void pageserve_emoji_stands_anywhere_and_with_all_names(ctest_t *test) {
    CHECK(test, pageserve_target_text("emoji=1&at=/&wide=412&line=38"));
    CHECK(test, target.emoji);
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38&emoji=1"));
    CHECK(test, target.emoji);
    CHECK(test, pageserve_target_text("at=/&from=/nights&wide=412&line=38&ground=1&emoji=1"
                                      "&holds=p3.9f2c0d1e2a3b4c5d.1.2.3&trouble=1&a2uiRendererCapabilities=ok"));
    CHECK(test, target.emoji);
    CHECK(test, target.ground);
    CHECK(test, pageserve_target_text("at=/&wide=412&line=38"));
    CHECK(test, !target.emoji);
}

static void pageserve_a_look_that_a_page_repeats_by_itself_says_so(ctest_t *test) {
    CHECK(test, pageserve_target_text("again=1&at=/system&wide=412&line=38"));
    CHECK(test, pageserve_target_text("at=/system&wide=412&line=38&again=1"));
    CHECK(test, !pageserve_target_text("again=0&at=/system&wide=412&line=38"));
    CHECK(test, !pageserve_target_text("again=&at=/system&wide=412&line=38"));
    CHECK(test, !pageserve_target_text("again=1&again=1&at=/system&wide=412&line=38"));
}

static void pageserve_a_look_ahead_of_time_says_so(ctest_t *test) {
    CHECK(test, pageserve_target_text("ahead=1&at=/nights&wide=412&line=38"));
    CHECK(test, target.ahead);
    CHECK(test, pageserve_target_text("at=/nights&wide=412&line=38"));
    CHECK(test, !target.ahead);
    CHECK(test, !pageserve_target_text("ahead=0&at=/nights&wide=412&line=38"));
    CHECK(test, !pageserve_target_text("ahead=&at=/nights&wide=412&line=38"));
    CHECK(test, !pageserve_target_text("ahead=1&ahead=1&at=/nights&wide=412&line=38"));
}

static void pageserve_emoji_reaches_the_club_and_is_not_kept(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_kit_told_look("at=/night/2026-12-26&wide=412&line=38&ground=1&emoji=1"), 200);
    CHECK(test, pageserve_kit_asked.ask.emoji);
    CHECK_EQ_U64(test, pageserve_kit_told_look("at=/night/2026-12-26&wide=412&line=38&ground=1"), 200);
    CHECK(test, !pageserve_kit_asked.ask.emoji);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 2);
}

CTEST_SUITE("pageserve_target", {"a_whole_target_reaches_the_club", pageserve_a_whole_target_reaches_the_club},
            {"only_address_width_and_line_are_needed", pageserve_only_address_width_and_line_are_needed},
            {"a_name_stands_once_and_is_known", pageserve_a_name_stands_once_and_is_known},
            {"charts_is_only_1", pageserve_charts_is_only_1},
            {"an_address_is_one_of_ours", pageserve_an_address_is_one_of_ours},
            {"an_address_has_at_most_128_bytes", pageserve_an_address_has_at_most_128_bytes},
            {"width_is_200_to_9999", pageserve_width_is_200_to_9999}, {"a_line_is_6_to_80", pageserve_a_line_is_6_to_80},
            {"the_settings_of_a_page_are_the_fourth_number", pageserve_the_settings_of_a_page_are_the_fourth_number},
            {"holds_name_at_most_two_surfaces", pageserve_holds_name_at_most_two_surfaces},
            {"a_hold_stays_in_the_engines_limits", pageserve_a_hold_stays_in_the_engines_limits},
            {"a_hold_has_five_parts", pageserve_a_hold_has_five_parts},
            {"trouble_names_1_to_8_once_each", pageserve_trouble_names_1_to_8_once_each},
            {"the_engines_own_name_is_passed_over", pageserve_the_engines_own_name_is_passed_over},
            {"was_holds_one_to_eight_numbers", pageserve_was_holds_one_to_eight_numbers},
            {"was_takes_nothing_else", pageserve_was_takes_nothing_else},
            {"a_look_that_a_page_repeats_by_itself_says_so", pageserve_a_look_that_a_page_repeats_by_itself_says_so},
            {"a_look_ahead_of_time_says_so", pageserve_a_look_ahead_of_time_says_so},
            {"emoji_is_only_a_single_one", pageserve_emoji_is_only_a_single_one},
            {"emoji_stands_anywhere_and_with_all_names", pageserve_emoji_stands_anywhere_and_with_all_names},
            {"emoji_reaches_the_club_and_is_not_kept", pageserve_emoji_reaches_the_club_and_is_not_kept})
