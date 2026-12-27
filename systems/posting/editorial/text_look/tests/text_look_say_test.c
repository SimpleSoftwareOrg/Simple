#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_look/text_look.h"

static text_look_word_entry text_look_test_say_word(const char *raw) {
    text_look_word_entry entry = {0};
    size_t len = strlen(raw);
    if (len > TEXT_LOOK_WORD_BYTES_MAX) len = TEXT_LOOK_WORD_BYTES_MAX;
    memcpy(entry.bytes, raw, len);
    entry.length = (uint8_t)len;
    entry.used = 1u;
    return entry;
}

static text_look_out text_look_say_out;
static char text_look_say_room[256];

static void text_look_test_check_say(ctest_t *test, const char *raw, const char *want) {
    static text_look_word_entry word;
    text_look_ask ask = {.text = core_str_from_cstr(raw), .words = &word, .word_count = 1u};
    posting_view_buf buf = {.data = text_look_say_room, .cap = sizeof text_look_say_room};
    word = text_look_test_say_word("velvet");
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
    text_look_test_check_say(test, "velvet", "a delicate word: \"velvet\"");
    text_look_test_check_say(test, "velvet 20 EUR",
                             "a delicate word beside a link, a contact or a price: \"velvet\"");
}

static void text_look_test_quote_cap_40(ctest_t *test) {
    const char *raw = "https://example.org/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    const char *want = "a link: \"https://example.org/aaaaaaaaaaaaaaaaaaaa\"";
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
    hit = (text_look_hit){.offset = 0u, .length = pos, .kind = TEXT_LOOK_WORD};
    text_look_say(&hit, (core_str_t){raw, pos}, &buf);
    CHECK(test, !buf.overflow);
    CHECK_EQ_U64(test, buf.used, 18u + 80u + 1u);
}

static void text_look_test_quote_unseen(ctest_t *test) {
    const char *raw = "ab\xE2\x80\x8B""cd\xC2\xAD""ef\xE2\xA0\x80""gh";
    text_look_hit hit = {.offset = 0u, .length = strlen(raw), .kind = TEXT_LOOK_WORD};
    char room[128];
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    text_look_say(&hit, core_str_from_cstr(raw), &buf);
    CHECK(test, !buf.overflow);
    CHECK_EQ_MEM(test, room, buf.used, "a delicate word: \"abcdefgh\"", 27u);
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
    static text_look_word_entry word;
    const char *raw = "velvet velvet velvet velvet velvet velvet velvet velvet "
                      "velvet velvet velvet velvet velvet velvet velvet velvet velvet";
    text_look_ask ask = {.text = core_str_from_cstr(raw), .words = &word, .word_count = 1u};
    posting_view_buf buf = {.data = text_look_say_room, .cap = sizeof text_look_say_room};
    word = text_look_test_say_word("velvet");
    text_look_find(&ask, &text_look_say_out);
    CHECK_EQ_U64(test, text_look_say_out.find_count, 16u);
    CHECK_EQ_U64(test, text_look_say_out.counts[TEXT_LOOK_WORD], 17u);
    text_look_say_sum(&text_look_say_out, &buf);
    CHECK_EQ_MEM(test, text_look_say_room, buf.used, "look at 17 places before you say yes", 36u);
}

static void text_look_test_limit_words_64_65(ctest_t *test) {
    static text_look_word_entry words[65];
    char name[4] = "aa";
    text_look_ask ask = {.text = core_str_from_cstr("zz"), .words = words, .word_count = 65u};
    for (size_t idx = 0u; idx < 64u; idx++) {
        name[0] = (char)('a' + (idx / 26u));
        name[1] = (char)('a' + (idx % 26u));
        words[idx] = text_look_test_say_word(name);
    }
    words[64] = text_look_test_say_word("zz");
    text_look_find(&ask, &text_look_say_out);
    CHECK_EQ_U64(test, text_look_say_out.counts[TEXT_LOOK_WORD], 0u);
    ask.text = core_str_from_cstr("aa");
    text_look_find(&ask, &text_look_say_out);
    CHECK_EQ_U64(test, text_look_say_out.counts[TEXT_LOOK_WORD], 1u);
}

static void text_look_test_limit_word_len_64_65(ctest_t *test) {
    char long_word[66];
    static text_look_word_entry entry;
    text_look_ask ask = {.words = &entry, .word_count = 1u};
    memset(long_word, 'a', 65u);
    long_word[65] = '\0';
    entry = text_look_test_say_word(long_word);
    entry.length = 64u;
    ask.text = (core_str_t){long_word, 64u};
    text_look_find(&ask, &text_look_say_out);
    CHECK_EQ_U64(test, text_look_say_out.counts[TEXT_LOOK_WORD], 1u);
    ask.text = (core_str_t){long_word, 65u};
    text_look_find(&ask, &text_look_say_out);
    CHECK_EQ_U64(test, text_look_say_out.counts[TEXT_LOOK_WORD], 0u);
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
    {"limit_words_64_65", text_look_test_limit_words_64_65},
    {"limit_word_len_64_65", text_look_test_limit_word_len_64_65},
    {"limit_phone_edges", text_look_test_limit_phone_edges}
)
