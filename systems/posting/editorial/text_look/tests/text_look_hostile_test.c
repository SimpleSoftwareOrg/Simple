#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_look/text_look.h"

enum { TEXT_LOOK_HOSTILE_LEN = 8192, TEXT_LOOK_HOSTILE_LOOK_CAP = 64 };

static char text_look_hostile_buf[TEXT_LOOK_HOSTILE_LEN];
static char text_look_hostile_copy[TEXT_LOOK_HOSTILE_LEN];
static char text_look_hostile_title[4096];
static text_look_word_entry text_look_hostile_words[TEXT_LOOK_WORDS_MAX];
static text_look_out text_look_hostile_out;

static void text_look_test_check_bound(ctest_t *test, core_str_t text, const text_look_ask *spec) {
    text_look_ask ask = {.text = text, .title = spec->title, .words = spec->words, .word_count = spec->word_count};
    memcpy(text_look_hostile_copy, text_look_hostile_buf, text.len);
    text_look_find(&ask, &text_look_hostile_out);
    CHECK_EQ_MEM(test, text_look_hostile_buf, text.len, text_look_hostile_copy, text.len);
    CHECK(test, text_look_hostile_out.looks <= (uint64_t)text.len * TEXT_LOOK_HOSTILE_LOOK_CAP);
}

static void text_look_test_hostile_bytes(ctest_t *test) {
    text_look_ask none = {0};
    memset(text_look_hostile_buf, '0', TEXT_LOOK_HOSTILE_LEN);
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &none);
    memset(text_look_hostile_buf, '@', TEXT_LOOK_HOSTILE_LEN);
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &none);
    memset(text_look_hostile_buf, '(', TEXT_LOOK_HOSTILE_LEN);
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &none);
}

static void text_look_test_hostile_links(ctest_t *test) {
    text_look_ask none = {0};
    memset(text_look_hostile_buf, ' ', TEXT_LOOK_HOSTILE_LEN);
    for (size_t idx = 0u; idx < 4096u; idx++) {
        text_look_hostile_buf[idx * 2u] = 'h';
    }
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &none);
    memset(text_look_hostile_buf, 'a', TEXT_LOOK_HOSTILE_LEN);
    memcpy(text_look_hostile_buf, "http://", 7u);
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &none);
    for (size_t idx = 0u; idx < 1024u; idx++) {
        memcpy(text_look_hostile_buf + idx * 8u, "http:// ", 8u);
    }
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &none);
}

static void text_look_test_hostile_words(ctest_t *test) {
    text_look_ask spec = {.words = text_look_hostile_words, .word_count = TEXT_LOOK_WORDS_MAX};
    for (size_t idx = 0u; idx < TEXT_LOOK_WORDS_MAX; idx++) {
        text_look_word_entry *entry = &text_look_hostile_words[idx];
        memset(entry, 0, sizeof *entry);
        memset(entry->bytes, 'a', 63u);
        entry->bytes[63] = (uint8_t)('0' + (idx % 10u));
        entry->length = 64u;
        entry->used = 1u;
    }
    memset(text_look_hostile_buf, 'a', TEXT_LOOK_HOSTILE_LEN);
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &spec);
    for (size_t idx = 0u; idx + 65u <= TEXT_LOOK_HOSTILE_LEN; idx += 65u) {
        memset(text_look_hostile_buf + idx, 'a', 63u);
        text_look_hostile_buf[idx + 63u] = '0';
        text_look_hostile_buf[idx + 64u] = ' ';
    }
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &spec);
}

static void text_look_test_hostile_prices_and_title(ctest_t *test) {
    text_look_ask spec = {.words = text_look_hostile_words, .word_count = 1u};
    text_look_hostile_words[0] = (text_look_word_entry){.bytes = "velvet", .length = 6u, .used = 1u};
    memcpy(text_look_hostile_buf, "velvet ", 7u);
    for (size_t idx = 7u; idx + 5u <= TEXT_LOOK_HOSTILE_LEN; idx += 5u) {
        memcpy(text_look_hostile_buf + idx, "1\xE2\x82\xAC ", 5u);
    }
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &spec);
    memset(text_look_hostile_title, 'a', sizeof text_look_hostile_title - 1u);
    text_look_hostile_title[sizeof text_look_hostile_title - 1u] = 'b';
    memset(text_look_hostile_buf, 'a', TEXT_LOOK_HOSTILE_LEN);
    spec.title = (core_str_t){text_look_hostile_title, sizeof text_look_hostile_title};
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &spec);
}

static void text_look_test_hostile_words_mismatch(ctest_t *test) {
    text_look_ask spec = {.words = text_look_hostile_words, .word_count = TEXT_LOOK_WORDS_MAX};
    for (size_t idx = 0u; idx < TEXT_LOOK_WORDS_MAX; idx++) {
        text_look_word_entry *entry = &text_look_hostile_words[idx];
        memset(entry, 0, sizeof *entry);
        memset(entry->bytes, 'a', 63u);
        entry->bytes[63] = (uint8_t)('0' + (idx % 10u));
        entry->length = 64u;
        entry->used = 1u;
    }
    memset(text_look_hostile_buf, ' ', TEXT_LOOK_HOSTILE_LEN);
    for (size_t idx = 0u; idx + 65u <= TEXT_LOOK_HOSTILE_LEN; idx += 65u) {
        memset(text_look_hostile_buf + idx, 'a', 63u);
        text_look_hostile_buf[idx + 63u] = 'z';
    }
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &spec);
}

static void text_look_test_hostile_title_overlap(ctest_t *test) {
    text_look_ask spec = {.words = text_look_hostile_words, .word_count = 1u};
    text_look_hostile_words[0] = (text_look_word_entry){.bytes = "a", .length = 1u, .used = 1u};
    for (size_t idx = 0u; idx < TEXT_LOOK_HOSTILE_LEN; idx += 2u) {
        text_look_hostile_buf[idx] = 'a';
        text_look_hostile_buf[idx + 1u] = ' ';
    }
    for (size_t idx = 0u; idx < sizeof text_look_hostile_title; idx += 2u) {
        text_look_hostile_title[idx] = 'a';
        text_look_hostile_title[idx + 1u] = ' ';
    }
    text_look_hostile_title[sizeof text_look_hostile_title - 1u] = 'b';
    spec.title = (core_str_t){text_look_hostile_title, sizeof text_look_hostile_title};
    text_look_test_check_bound(test, (core_str_t){text_look_hostile_buf, TEXT_LOOK_HOSTILE_LEN}, &spec);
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
    const char raw[] = "velvet \xE2\x80";
    static text_look_word_entry word = {.bytes = "velvet", .length = 6u, .used = 1u};
    text_look_ask ask = {.text = (core_str_t){raw, sizeof raw - 1u}, .words = &word, .word_count = 1u};
    text_look_find(&ask, &text_look_hostile_out);
    CHECK_EQ_U64(test, text_look_hostile_out.is_broken, 1u);
    CHECK_EQ_U64(test, text_look_hostile_out.counts[TEXT_LOOK_WORD], 1u);
}

CTEST_SUITE(
    "text_look_hostile",
    {"hostile_bytes", text_look_test_hostile_bytes},
    {"hostile_links", text_look_test_hostile_links},
    {"hostile_words", text_look_test_hostile_words},
    {"hostile_prices_and_title", text_look_test_hostile_prices_and_title},
    {"hostile_words_mismatch", text_look_test_hostile_words_mismatch},
    {"hostile_title_overlap", text_look_test_hostile_title_overlap},
    {"empty_and_broken_utf8", text_look_test_empty_and_broken_utf8},
    {"truncated_utf8", text_look_test_truncated_utf8}
)
