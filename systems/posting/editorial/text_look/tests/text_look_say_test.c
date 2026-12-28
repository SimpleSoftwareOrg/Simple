#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_look/text_look.h"

static text_look_out text_look_say_out;
static char text_look_say_room[256];

static void text_look_test_check_say(ctest_t *test, const char *raw, const char *want) {
    text_look_ask ask = {.text = core_str_from_cstr(raw)};
    posting_view_buf buf = {.data = text_look_say_room, .cap = sizeof text_look_say_room};
    text_look_find(&ask, &text_look_say_out);
    CHECK(test, text_look_say_out.find_count >= 1u);
    text_look_say(&text_look_say_out.finds[0], ask.text, &buf);
    CHECK(test, !buf.overflow);
    CHECK_EQ_MEM(test, text_look_say_room, buf.used, want, strlen(want));
}

static void text_look_test_say_lines(ctest_t *test) {
    text_look_test_check_say(test, "https://example.org/a", "a link: \"https://example.org/a\"");
    text_look_test_check_say(test, "+00 000 000 000", "a way to contact: \"+00 000 000 000\"");
    text_look_test_check_say(test, "Friday \xE2\x80\x93 all night",
                             "a long dash: \"Friday \xE2\x80\x93 all night\"");
}

static void text_look_test_quote_cap_40(ctest_t *test) {
    const char *raw = "https://example.org/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    const char *want = "a link: \"https://example.org/aaaaaaaaaaaaaaaaaaaa...\"";
    text_look_test_check_say(test, raw, want);
}

static void text_look_test_quote_utf8_cut(ctest_t *test) {
    char raw[128];
    char room[256];
    size_t pos = 0u;
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    text_look_hit hit;
    for (size_t idx = 0u; idx < 45u; idx++) {
        memcpy(raw + pos, "\xD0\xB0", 2u);
        pos += 2u;
    }
    hit = (text_look_hit){.offset = 0u, .length = pos, .kind = TEXT_LOOK_LINK};
    text_look_say(&hit, (core_str_t){raw, pos}, &buf);
    CHECK(test, !buf.overflow);
    CHECK_EQ_U64(test, buf.used, 9u + 80u + 3u + 1u);
}

static void text_look_test_quote_unseen(ctest_t *test) {
    const char *raw = "ab\xE2\x80\x8B""cd\xC2\xAD""ef\xE2\xA0\x80""gh";
    text_look_hit hit = {.offset = 0u, .length = strlen(raw), .kind = TEXT_LOOK_LINK};
    char room[128];
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    text_look_say(&hit, core_str_from_cstr(raw), &buf);
    CHECK(test, !buf.overflow);
    CHECK_EQ_MEM(test, room, buf.used, "a link: \"abcdefgh\" (an unseen sign in it)", 41u);
}

static void text_look_test_sum_cases(ctest_t *test) {
    posting_view_buf buf = {.data = text_look_say_room, .cap = sizeof text_look_say_room};
    memset(&text_look_say_out, 0, sizeof text_look_say_out);
    text_look_say_sum(&text_look_say_out, &buf);
    CHECK_EQ_U64(test, buf.used, 0u);
    text_look_say_out.counts[TEXT_LOOK_LINK] = 1u;
    text_look_say_sum(&text_look_say_out, &buf);
    CHECK_EQ_MEM(test, text_look_say_room, buf.used, "look at 1 place before you say yes", 34u);
    buf.used = 0u;
    text_look_say_out.counts[TEXT_LOOK_CONTACT] = 2u;
    text_look_say_sum(&text_look_say_out, &buf);
    CHECK_EQ_MEM(test, text_look_say_room, buf.used, "look at 3 places before you say yes", 35u);
}

static void text_look_test_quote_escaping(ctest_t *test) {
    const char *raw = "https://example.org/a\"action=approve\nmore";
    const char *want = "a link: \"https://example.org/a\\\"action=approve\"";
    text_look_hit raw_hit = {.offset = 0u, .length = 12u, .kind = TEXT_LOOK_LINK};
    char room[128];
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    text_look_test_check_say(test, raw, want);
    text_look_say(&raw_hit, core_str_from_cstr("a\"b\nc\rd\tefgh"), &buf);
    CHECK(test, !buf.overflow);
    CHECK_EQ_MEM(test, room, buf.used, "a link: \"a\\\"bcdefgh\"", 20u);
    buf.used = 0u;
    raw_hit.length = 3u;
    text_look_say(&raw_hit, core_str_from_cstr("a\\\""), &buf);
    CHECK_EQ_MEM(test, room, buf.used, "a link: \"a\\\\\\\"\"", 15u);
}

static void text_look_test_limit_finds_16_17(ctest_t *test) {
    const char *raw = "@abc @abc @abc @abc @abc @abc @abc @abc @abc @abc @abc @abc @abc @abc @abc @abc @abc";
    text_look_ask ask = {.text = core_str_from_cstr(raw)};
    posting_view_buf buf = {.data = text_look_say_room, .cap = sizeof text_look_say_room};
    text_look_find(&ask, &text_look_say_out);
    CHECK_EQ_U64(test, text_look_say_out.find_count, 16u);
    CHECK_EQ_U64(test, text_look_say_out.counts[TEXT_LOOK_CONTACT], 17u);
    text_look_say_sum(&text_look_say_out, &buf);
    CHECK_EQ_MEM(test, text_look_say_room, buf.used, "look at 17 places before you say yes", 36u);
}

static void text_look_test_dashes_take_no_room(ctest_t *test) {
    const char *raw = "a \xE2\x80\x93 b @abc @abc @abc @abc @abc @abc @abc @abc "
                      "@abc @abc @abc @abc @abc @abc @abc @abc";
    text_look_ask ask = {.text = core_str_from_cstr(raw)};
    text_look_find(&ask, &text_look_say_out);
    CHECK_EQ_U64(test, text_look_say_out.find_count, 16u);
    CHECK_EQ_U64(test, text_look_say_out.counts[TEXT_LOOK_DASH], 1u);
    for (size_t idx = 0u; idx < 16u; idx++) CHECK_EQ_U64(test, text_look_say_out.finds[idx].kind, TEXT_LOOK_CONTACT);
}

static void text_look_test_dashes_follow_the_rest(ctest_t *test) {
    text_look_ask ask = {.text = core_str_from_cstr("a \xE2\x80\x93 b @abc c \xE2\x80\x94 d @abd")};
    static const uint8_t want[] = {TEXT_LOOK_CONTACT, TEXT_LOOK_CONTACT, TEXT_LOOK_DASH, TEXT_LOOK_DASH};
    text_look_find(&ask, &text_look_say_out);
    CHECK_EQ_U64(test, text_look_say_out.find_count, 4u);
    for (size_t idx = 0u; idx < 4u; idx++) CHECK_EQ_U64(test, text_look_say_out.finds[idx].kind, want[idx]);
    CHECK(test, text_look_say_out.finds[2].offset < text_look_say_out.finds[3].offset);
}

static void text_look_test_check_dashes(ctest_t *test, const char *raw, const char *want) {
    text_look_ask ask = {.text = core_str_from_cstr(raw)};
    posting_view_buf buf = {.data = text_look_say_room, .cap = sizeof text_look_say_room};
    text_look_find(&ask, &text_look_say_out);
    text_look_say_dashes(&text_look_say_out, ask.text, &buf);
    CHECK(test, !buf.overflow);
    CHECK_EQ_MEM(test, text_look_say_room, buf.used, want, strlen(want));
}

static void text_look_test_say_dashes(ctest_t *test) {
    text_look_test_check_dashes(test, "no dash", "");
    text_look_test_check_dashes(test, "one \xE2\x80\x93 two", "a long dash in \"one \xE2\x80\x93 two\"");
    text_look_test_check_dashes(test, "a \xE2\x80\x93 b\nc \xE2\x80\x93 d\ne \xE2\x80\x93 f\n"
                                      "g \xE2\x80\x93 h\ni \xE2\x80\x93 j",
                                "5 long dashes, the first in \"a \xE2\x80\x93 b\"");
    text_look_test_check_dashes(test, "@abc @abc @abc @abc @abc @abc @abc @abc @abc @abc @abc @abc @abc "
                                      "@abc @abc @abc x \xE2\x80\x93 y",
                                "a long dash in \"x \xE2\x80\x93 y\"");
}

static void text_look_test_limit_phone_edges(ctest_t *test) {
    static const char *const cases[] = {"0000000", "00000000", "00000000000000", "000000000000000"};
    static const uint32_t want[] = {0u, 1u, 1u, 0u};
    for (size_t idx = 0u; idx < 4u; idx++) {
        text_look_ask ask = {.text = core_str_from_cstr(cases[idx])};
        text_look_find(&ask, &text_look_say_out);
        CHECK_EQ_U64(test, text_look_say_out.counts[TEXT_LOOK_CONTACT], want[idx]);
    }
}

CTEST_SUITE(
    "text_look_say",
    {"say_lines", text_look_test_say_lines},
    {"quote_cap_40", text_look_test_quote_cap_40},
    {"quote_utf8_cut", text_look_test_quote_utf8_cut},
    {"quote_unseen", text_look_test_quote_unseen},
    {"quote_escaping", text_look_test_quote_escaping},
    {"sum_cases", text_look_test_sum_cases},
    {"limit_finds_16_17", text_look_test_limit_finds_16_17},
    {"dashes_take_no_room", text_look_test_dashes_take_no_room},
    {"dashes_follow_the_rest", text_look_test_dashes_follow_the_rest},
    {"say_dashes", text_look_test_say_dashes},
    {"limit_phone_edges", text_look_test_limit_phone_edges}
)
