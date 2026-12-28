#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_look/text_look.h"

enum { TEXT_LOOK_HOSTILE_LEN = 8192, TEXT_LOOK_HOSTILE_LOOK_CAP = 64 };

static char text_look_hostile_buf[TEXT_LOOK_HOSTILE_LEN];
static char text_look_hostile_copy[TEXT_LOOK_HOSTILE_LEN];
static text_look_out text_look_hostile_out;

static void text_look_test_check_bound(ctest_t *test, core_str_t text) {
    text_look_ask ask = {.text = text};
    memcpy(text_look_hostile_copy, text_look_hostile_buf, text.len);
    text_look_find(&ask, &text_look_hostile_out);
    CHECK_EQ_MEM(test, text_look_hostile_buf, text.len, text_look_hostile_copy, text.len);
    CHECK(test, text_look_hostile_out.looks <= (uint64_t)text.len * TEXT_LOOK_HOSTILE_LOOK_CAP);
}

static void text_look_test_hostile_bytes(ctest_t *test) {
    memset(text_look_hostile_buf, '0', TEXT_LOOK_HOSTILE_LEN);
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN});
    memset(text_look_hostile_buf, '@', TEXT_LOOK_HOSTILE_LEN);
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN});
    memset(text_look_hostile_buf, '(', TEXT_LOOK_HOSTILE_LEN);
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN});
}

static void text_look_test_hostile_links(ctest_t *test) {
    memset(text_look_hostile_buf, ' ', TEXT_LOOK_HOSTILE_LEN);
    for (size_t idx = 0u; idx < 4096u; idx++) {
        text_look_hostile_buf[idx * 2u] = 'h';
    }
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN});
    memset(text_look_hostile_buf, 'a', TEXT_LOOK_HOSTILE_LEN);
    memcpy(text_look_hostile_buf, "http://", 7u);
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN});
    for (size_t idx = 0u; idx < 1024u; idx++) {
        memcpy(text_look_hostile_buf + idx * 8u, "http:// ", 8u);
    }
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN});
}

static void text_look_test_hostile_words(ctest_t *test) {
    core_str_t all = {text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN};
    memset(text_look_hostile_buf, 'a', TEXT_LOOK_HOSTILE_LEN);
    text_look_test_check_bound(test, all);
    for (size_t idx = 0u; idx + 65u <= TEXT_LOOK_HOSTILE_LEN; idx += 65u) {
        memset(text_look_hostile_buf + idx, 'a', 63u);
        text_look_hostile_buf[idx + 63u] = '0';
        text_look_hostile_buf[idx + 64u] = ' ';
    }
    text_look_test_check_bound(test, all);
}

static void text_look_test_hostile_prices(ctest_t *test) {
    memcpy(text_look_hostile_buf, "velvet ", 7u);
    for (size_t idx = 7u; idx + 5u <= TEXT_LOOK_HOSTILE_LEN; idx += 5u) {
        memcpy(text_look_hostile_buf + idx, "1\xE2\x82\xAC ", 5u);
    }
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN});
}

static void text_look_test_check_repeat(ctest_t *test, const char *piece) {
    size_t len = strlen(piece);
    for (size_t idx = 0u; idx < TEXT_LOOK_HOSTILE_LEN; idx++) text_look_hostile_buf[idx] = piece[idx % len];
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN});
}

static void text_look_test_hostile_runs(ctest_t *test) {
    static const char *const pieces[] = {".", "-", "\xE2\x80\x93", "\xE2\x80\x93 ", "0 ", "0  ", "0.", "0/", "(0",
                                         "(0) ", "0000000 ", "00000000 ", "00 ", "0 00 ",
                                         "a.", "a_", "\xD0\xB1.", "a@", "0-"};
    for (size_t idx = 0u; idx < sizeof pieces / sizeof pieces[0]; idx++) {
        text_look_test_check_repeat(test, pieces[idx]);
    }
}

static void text_look_test_hostile_words_mismatch(ctest_t *test) {
    memset(text_look_hostile_buf, ' ', TEXT_LOOK_HOSTILE_LEN);
    for (size_t idx = 0u; idx + 65u <= TEXT_LOOK_HOSTILE_LEN; idx += 65u) {
        memset(text_look_hostile_buf + idx, 'a', 63u);
        text_look_hostile_buf[idx + 63u] = 'z';
    }
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN});
}

static void text_look_test_hostile_title_overlap(ctest_t *test) {
    text_look_test_check_repeat(test, "a ");
}

static void text_look_test_empty_and_broken_utf8(ctest_t *test) {
    text_look_ask ask = {.text = (core_str_t){"", 0u}};
    const char broken[] = "see example.org \xFF https://example.com";
    text_look_find(&ask, &text_look_hostile_out);
    CHECK_EQ_U64(test, text_look_hostile_out.is_broken, 0u);
    CHECK_EQ_U64(test, text_look_hostile_out.find_count, 0u);
    ask.text = (core_str_t){broken, sizeof broken - 1u};
    text_look_find(&ask, &text_look_hostile_out);
    CHECK_EQ_U64(test, text_look_hostile_out.is_broken, 1u);
    CHECK_EQ_U64(test, text_look_hostile_out.find_count, 1u);
    CHECK_EQ_U64(test, text_look_hostile_out.counts[TEXT_LOOK_LINK], 1u);
    ask.text = (core_str_t){"\xFF example.org", 13u};
    text_look_find(&ask, &text_look_hostile_out);
    CHECK_EQ_U64(test, text_look_hostile_out.is_broken, 1u);
    CHECK_EQ_U64(test, text_look_hostile_out.find_count, 0u);
}

static void text_look_test_truncated_utf8(ctest_t *test) {
    const char raw[] = "example.org \xE2\x80";
    text_look_ask ask = {.text = (core_str_t){raw, sizeof raw - 1u}};
    text_look_find(&ask, &text_look_hostile_out);
    CHECK_EQ_U64(test, text_look_hostile_out.is_broken, 1u);
    CHECK_EQ_U64(test, text_look_hostile_out.counts[TEXT_LOOK_LINK], 1u);
}

static void text_look_test_cut_off_ends(ctest_t *test) {
    static const char *const rows[] = {"", "a", "0", "@", "example.", "example.org/", "https://", "0000 000",
                                       "0000 (", "(0", "+", "a@b.", "a \xE2\x80\x93"};
    static const uint32_t want[] = {0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 1u};
    for (size_t idx = 0u; idx < sizeof rows / sizeof rows[0]; idx++) {
        text_look_ask ask = {.text = core_str_from_cstr(rows[idx])};
        text_look_find(&ask, &text_look_hostile_out);
        CHECK_EQ_U64(test, text_look_hostile_out.find_count, want[idx]);
    }
}

CTEST_SUITE(
    "text_look_hostile",
    {"hostile_bytes", text_look_test_hostile_bytes},
    {"hostile_links", text_look_test_hostile_links},
    {"hostile_words", text_look_test_hostile_words},
    {"hostile_prices", text_look_test_hostile_prices},
    {"hostile_runs", text_look_test_hostile_runs},
    {"hostile_words_mismatch", text_look_test_hostile_words_mismatch},
    {"hostile_title_overlap", text_look_test_hostile_title_overlap},
    {"empty_and_broken_utf8", text_look_test_empty_and_broken_utf8},
    {"truncated_utf8", text_look_test_truncated_utf8},
    {"cut_off_ends", text_look_test_cut_off_ends}
)
