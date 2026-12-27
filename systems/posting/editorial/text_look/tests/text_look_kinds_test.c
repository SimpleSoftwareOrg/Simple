#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_look/text_look.h"

typedef struct text_look_case {
    const char *text;
    const char *title;
    const char *want;
    uint8_t kind;
    uint8_t count;
    uint8_t reserved[6];
} text_look_case;

static text_look_word_entry text_look_test_word(const char *raw) {
    text_look_word_entry entry = {0};
    size_t len = strlen(raw);
    if (len > TEXT_LOOK_WORD_BYTES_MAX) len = TEXT_LOOK_WORD_BYTES_MAX;
    memcpy(entry.bytes, raw, len);
    entry.length = (uint8_t)len;
    entry.used = 1u;
    return entry;
}

static size_t text_look_test_words(text_look_word_entry out[4]) {
    out[0] = text_look_test_word("velvet");
    out[1] = text_look_test_word("amber");
    out[2] = text_look_test_word("\xD0\xB2\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80");
    out[3] = text_look_test_word("\xD0\xBC\xD1\x80\xD0\xB0\xD0\xBA");
    return 4u;
}

static void text_look_test_check_want(ctest_t *test, const text_look_case *row, const text_look_out *out) {
    for (size_t idx = 0u; idx < out->find_count; idx++) {
        if (out->finds[idx].kind == row->kind) {
            CHECK_EQ_MEM(test, row->text + out->finds[idx].offset, out->finds[idx].length,
                         row->want, strlen(row->want));
            return;
        }
    }
    CHECK(test, false);
}

static void text_look_test_run_yes(ctest_t *test, const text_look_case *rows, size_t row_count) {
    static text_look_word_entry words[4];
    static text_look_out out;
    size_t word_count = text_look_test_words(words);
    for (size_t idx = 0u; idx < row_count; idx++) {
        text_look_ask ask = {
            .text = core_str_from_cstr(rows[idx].text),
            .title = core_str_from_cstr(rows[idx].title),
            .words = words,
            .word_count = word_count,
        };
        text_look_find(&ask, &out);
        CHECK_EQ_U64(test, out.is_broken, 0u);
        CHECK_EQ_U64(test, out.counts[rows[idx].kind], rows[idx].count);
        CHECK(test, out.find_count >= 1u);
        if (rows[idx].want != NULL) text_look_test_check_want(test, &rows[idx], &out);
    }
}

static void text_look_test_run_no(ctest_t *test, const char *const *rows, size_t row_count, uint8_t kind) {
    static text_look_word_entry words[4];
    static text_look_out out;
    size_t word_count = text_look_test_words(words);
    for (size_t idx = 0u; idx < row_count; idx++) {
        text_look_ask ask = {
            .text = core_str_from_cstr(rows[idx]),
            .title = core_str_from_cstr("Amber Beats"),
            .words = words,
            .word_count = word_count,
        };
        text_look_find(&ask, &out);
        CHECK_EQ_U64(test, out.is_broken, 0u);
        CHECK_EQ_U64(test, out.counts[kind], 0u);
    }
}

static void text_look_test_links_yes(ctest_t *test) {
    static const text_look_case rows[] = {
        {"https://example.org/a", NULL, "https://example.org/a", TEXT_LOOK_LINK, 1u, {0}},
        {"see http://example.com.", NULL, "http://example.com", TEXT_LOOK_LINK, 1u, {0}},
        {"(https://example.net/x?y=1)!", NULL, "https://example.net/x?y=1", TEXT_LOOK_LINK, 1u, {0}},
        {"www.example.org", NULL, "www.example.org", TEXT_LOOK_LINK, 1u, {0}},
        {"go www.sub.example.bg/page,", NULL, "www.sub.example.bg/page", TEXT_LOOK_LINK, 1u, {0}},
        {"example.org/path", NULL, "example.org/path", TEXT_LOOK_LINK, 1u, {0}},
        {"visit example.eu;", NULL, "example.eu", TEXT_LOOK_LINK, 1u, {0}},
        {"open example.de:", NULL, "example.de", TEXT_LOOK_LINK, 1u, {0}},
        {"link example.me?", NULL, "example.me", TEXT_LOOK_LINK, 1u, {0}},
        {"\xD0\xB2\xD0\xB8\xD0\xB6\nexample.link", NULL, "example.link", TEXT_LOOK_LINK, 1u, {0}},
    };
    text_look_test_run_yes(test, rows, sizeof rows / sizeof rows[0]);
}

static void text_look_test_links_no(ctest_t *test) {
    static const char *const rows[] = {
        "20.12",
        "22.00",
        "notes.txt",
        "archive.zip",
        "photo.png",
        "http://",
        "https://).",
        "www.nodot",
        "person@example.org",
        "xexample.orgx",
    };
    text_look_test_run_no(test, rows, sizeof rows / sizeof rows[0], TEXT_LOOK_LINK);
}

static void text_look_test_contacts_yes(ctest_t *test) {
    static const text_look_case rows[] = {
        {"info@example.org", NULL, "info@example.org", TEXT_LOOK_CONTACT, 1u, {0}},
        {"mail alice.one+tag@sub.example.com.", NULL, "alice.one+tag@sub.example.com", TEXT_LOOK_CONTACT, 1u, {0}},
        {"@amber_beats", NULL, "@amber_beats", TEXT_LOOK_CONTACT, 1u, {0}},
        {"\xD0\xBF\xD0\xB8\xD1\x88\xD0\xB8 @abc.", NULL, "@abc", TEXT_LOOK_CONTACT, 1u, {0}},
        {"+00 000 000 000", NULL, "+00 000 000 000", TEXT_LOOK_CONTACT, 1u, {0}},
        {"00 000 000 000", NULL, "00 000 000 000", TEXT_LOOK_CONTACT, 1u, {0}},
        {"0000 000 000", NULL, "0000 000 000", TEXT_LOOK_CONTACT, 1u, {0}},
        {"+00 (000) 000-000", NULL, "+00 (000) 000-000", TEXT_LOOK_CONTACT, 1u, {0}},
        {"line\n000.000.0000", NULL, "000.000.0000", TEXT_LOOK_CONTACT, 1u, {0}},
        {"call 000/000/000/000", NULL, "000/000/000/000", TEXT_LOOK_CONTACT, 1u, {0}},
    };
    text_look_test_run_yes(test, rows, sizeof rows / sizeof rows[0]);
}

static void text_look_test_contacts_no(ctest_t *test) {
    static const char *const rows[] = {
        "01.02.2026",
        "00:00-04:00",
        "01.00-04.00",
        "00 000 000 EUR",
        "000000000000000",
        "0000000",
        "@ab",
        "@a12345678901234567890123456789012",
        "bad@nodot",
        "22.00 - 04.00",
    };
    text_look_test_run_no(test, rows, sizeof rows / sizeof rows[0], TEXT_LOOK_CONTACT);
}

static void text_look_test_dashes_yes(ctest_t *test) {
    static const text_look_case rows[] = {
        {"Friday \xE2\x80\x93 all night", NULL, "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"Friday \xE2\x80\x94 all night", NULL, "\xE2\x80\x94", TEXT_LOOK_DASH, 1u, {0}},
        {"one\xE2\x80\x93two", NULL, "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"one\xE2\x80\x94two", NULL, "\xE2\x80\x94", TEXT_LOOK_DASH, 1u, {0}},
        {"\xD0\xBF\xD0\xB5\xD1\x82\xD1\x8A\xD0\xBA \xE2\x80\x93 \xD1\x86\xD1\x8F\xD0\xBB\xD0\xB0", NULL, "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"\xD0\xBD\xD0\xBE\xD1\x89 \xE2\x80\x94 \xD0\xB7\xD0\xB2\xD1\x83\xD0\xBA", NULL, "\xE2\x80\x94", TEXT_LOOK_DASH, 1u, {0}},
        {"start \xE2\x80\x93 22:00", NULL, "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"22:00 \xE2\x80\x93 late", NULL, "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"top\nword \xE2\x80\x93 next", NULL, "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"one \xE2\x80\x93\ttwo", NULL, "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
    };
    text_look_test_run_yes(test, rows, sizeof rows / sizeof rows[0]);
}

static void text_look_test_dashes_no(ctest_t *test) {
    static const char *const rows[] = {
        "22:00\xE2\x80\x93" "04:00",
        "2026\xE2\x80\x94" "2027",
        "10 \xE2\x80\x93 20",
        "Friday - all night",
        "one-two",
        "\xE2\x80\x93 leading item",
        "trailing \xE2\x80\x93",
        "line\n\xE2\x80\x93 bullet",
        "end \xE2\x80\x93\nnext",
        "word \xE2\x80\x93 ,",
    };
    text_look_test_run_no(test, rows, sizeof rows / sizeof rows[0], TEXT_LOOK_DASH);
}

static void text_look_test_words_yes(ctest_t *test) {
    static const text_look_case rows[] = {
        {"velvet", NULL, "velvet", TEXT_LOOK_WORD, 1u, {0}},
        {"VELVET", NULL, "VELVET", TEXT_LOOK_WORD, 1u, {0}},
        {"line\nVelvet.", NULL, "Velvet", TEXT_LOOK_WORD, 1u, {0}},
        {"(amber)", NULL, "amber", TEXT_LOOK_WORD, 1u, {0}},
        {"amber beats", "Amber Beats", "amber", TEXT_LOOK_WORD, 1u, {0}},
        {"Amber Beats\namber", "Amber Beats", "amber", TEXT_LOOK_WORD, 1u, {0}},
        {"\xD0\xB2\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80", NULL, "\xD0\xB2\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80", TEXT_LOOK_WORD, 1u, {0}},
        {"\xD0\x92\xD0\x95\xD0\xA7\xD0\x95\xD0\xA0", NULL, "\xD0\x92\xD0\x95\xD0\xA7\xD0\x95\xD0\xA0", TEXT_LOOK_WORD, 1u, {0}},
        {"\xD1\x81\xD1\x82\xD0\xB0\xD1\x8F \xD0\x9C\xD1\x80\xD0\xB0\xD0\xBA!", NULL, "\xD0\x9C\xD1\x80\xD0\xB0\xD0\xBA", TEXT_LOOK_WORD, 1u, {0}},
        {"velvet\n\nhttps://example.org", NULL, "velvet", TEXT_LOOK_WORD, 1u, {0}},
    };
    text_look_test_run_yes(test, rows, sizeof rows / sizeof rows[0]);
}

static void text_look_test_words_no(ctest_t *test) {
    static const char *const rows[] = {
        "velveteen",
        "prevelvet",
        "amber_room",
        "Amber Beats night",
        "night Amber Beats",
        "\xD0\xB2\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80\xD0\xB5\xD0\xBD",
        "\xD0\xB7\xD0\xB0\xD0\xBC\xD1\x80\xD0\xB0\xD0\xBA",
        "plain text",
        "velvet.com",
        "@velvet",
    };
    text_look_test_run_no(test, rows, sizeof rows / sizeof rows[0], TEXT_LOOK_WORD);
}

static void text_look_test_offers_yes(ctest_t *test) {
    static const text_look_case rows[] = {
        {"velvet https://example.org", NULL, "velvet", TEXT_LOOK_WORD_OFFER, 1u, {0}},
        {"https://example.org velvet", NULL, "velvet", TEXT_LOOK_WORD_OFFER, 1u, {0}},
        {"velvet\nexample.org", NULL, "velvet", TEXT_LOOK_WORD_OFFER, 1u, {0}},
        {"velvet info@example.org", NULL, "velvet", TEXT_LOOK_WORD_OFFER, 1u, {0}},
        {"velvet\n@amber_room", NULL, "velvet", TEXT_LOOK_WORD_OFFER, 1u, {0}},
        {"velvet +00 000 000 000", NULL, "velvet", TEXT_LOOK_WORD_OFFER, 1u, {0}},
        {"velvet 20 EUR", NULL, "velvet", TEXT_LOOK_WORD_OFFER, 1u, {0}},
        {"velvet\n20 \xE2\x82\xAC", NULL, "velvet", TEXT_LOOK_WORD_OFFER, 1u, {0}},
        {"\xD0\xB2\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80\nEntry: 15", NULL, "\xD0\xB2\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80", TEXT_LOOK_WORD_OFFER, 1u, {0}},
        {"\xD0\xBC\xD1\x80\xD0\xB0\xD0\xBA 20 \xD0\xBB\xD0\xB2", NULL, "\xD0\xBC\xD1\x80\xD0\xB0\xD0\xBA", TEXT_LOOK_WORD_OFFER, 1u, {0}},
    };
    text_look_test_run_yes(test, rows, sizeof rows / sizeof rows[0]);
}

static void text_look_test_offers_no(ctest_t *test) {
    static const char *const rows[] = {
        "velvet",
        "velvet\n\nhttps://example.org",
        "velvet\n\ninfo@example.org",
        "velvet\n\n+00 000 000 000",
        "velvet\n\n20 EUR",
        "https://example.org\nvelvet",
        "20 EUR\nvelvet",
        "velvet 22:00",
        "velvet 01.02.2026",
        "Amber Beats 20 EUR",
    };
    text_look_test_run_no(test, rows, sizeof rows / sizeof rows[0], TEXT_LOOK_WORD_OFFER);
}

static void text_look_test_offer_replaces_word(ctest_t *test) {
    static text_look_word_entry words[4];
    static text_look_out out;
    size_t word_count = text_look_test_words(words);
    text_look_ask ask = {
        .text = core_str_from_cstr("velvet 20 EUR"),
        .words = words,
        .word_count = word_count,
    };
    text_look_find(&ask, &out);
    CHECK_EQ_U64(test, out.counts[TEXT_LOOK_WORD], 0u);
    CHECK_EQ_U64(test, out.counts[TEXT_LOOK_WORD_OFFER], 1u);
}

CTEST_SUITE(
    "text_look_kinds",
    {"links_yes", text_look_test_links_yes},
    {"links_no", text_look_test_links_no},
    {"contacts_yes", text_look_test_contacts_yes},
    {"contacts_no", text_look_test_contacts_no},
    {"dashes_yes", text_look_test_dashes_yes},
    {"dashes_no", text_look_test_dashes_no},
    {"words_yes", text_look_test_words_yes},
    {"words_no", text_look_test_words_no},
    {"offers_yes", text_look_test_offers_yes},
    {"offers_no", text_look_test_offers_no},
    {"offer_replaces_word", text_look_test_offer_replaces_word}
)
