#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_look/text_look.h"

typedef struct text_look_case {
    const char *text;
    const char *want;
    uint8_t kind;
    uint8_t count;
    uint8_t reserved[6];
} text_look_case;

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
    static text_look_out out;
    for (size_t idx = 0u; idx < row_count; idx++) {
        text_look_ask ask = {.text = core_str_from_cstr(rows[idx].text)};
        text_look_find(&ask, &out);
        CHECK_EQ_U64(test, out.is_broken, 0u);
        CHECK_EQ_U64(test, out.counts[rows[idx].kind], rows[idx].count);
        CHECK(test, out.find_count >= 1u);
        if (rows[idx].want != NULL) text_look_test_check_want(test, &rows[idx], &out);
    }
}

static void text_look_test_run_no(ctest_t *test, const char *const *rows, size_t row_count, uint8_t kind) {
    static text_look_out out;
    for (size_t idx = 0u; idx < row_count; idx++) {
        text_look_ask ask = {.text = core_str_from_cstr(rows[idx])};
        text_look_find(&ask, &out);
        CHECK_EQ_U64(test, out.is_broken, 0u);
        CHECK_EQ_U64(test, out.counts[kind], 0u);
    }
}

static void text_look_test_links_yes(ctest_t *test) {
    static const text_look_case rows[] = {
        {"https://example.org/a", "https://example.org/a", TEXT_LOOK_LINK, 1u, {0}},
        {"see http://example.com.", "http://example.com", TEXT_LOOK_LINK, 1u, {0}},
        {"(https://example.net/x?y=1)!", "https://example.net/x?y=1", TEXT_LOOK_LINK, 1u, {0}},
        {"www.example.org", "www.example.org", TEXT_LOOK_LINK, 1u, {0}},
        {"go www.sub.example.bg/page,", "www.sub.example.bg/page", TEXT_LOOK_LINK, 1u, {0}},
        {"example.org/path", "example.org/path", TEXT_LOOK_LINK, 1u, {0}},
        {"visit example.eu;", "example.eu", TEXT_LOOK_LINK, 1u, {0}},
        {"open example.de:", "example.de", TEXT_LOOK_LINK, 1u, {0}},
        {"link example.me?", "example.me", TEXT_LOOK_LINK, 1u, {0}},
        {"\xD0\xB2\xD0\xB8\xD0\xB6\nexample.link", "example.link", TEXT_LOOK_LINK, 1u, {0}},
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
        {"info@example.org", "info@example.org", TEXT_LOOK_CONTACT, 1u, {0}},
        {"mail alice.one+tag@sub.example.com.", "alice.one+tag@sub.example.com", TEXT_LOOK_CONTACT, 1u, {0}},
        {"@amber_beats", "@amber_beats", TEXT_LOOK_CONTACT, 1u, {0}},
        {"\xD0\xBF\xD0\xB8\xD1\x88\xD0\xB8 @abc.", "@abc", TEXT_LOOK_CONTACT, 1u, {0}},
        {"+00 000 000 000", "+00 000 000 000", TEXT_LOOK_CONTACT, 1u, {0}},
        {"00 000 000 000", "00 000 000 000", TEXT_LOOK_CONTACT, 1u, {0}},
        {"0000 000 000", "0000 000 000", TEXT_LOOK_CONTACT, 1u, {0}},
        {"+00 (000) 000-000", "+00 (000) 000-000", TEXT_LOOK_CONTACT, 1u, {0}},
        {"line\n000.000.0000", "000.000.0000", TEXT_LOOK_CONTACT, 1u, {0}},
        {"call 000/000/000/000", "000/000/000/000", TEXT_LOOK_CONTACT, 1u, {0}},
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
        {"Friday \xE2\x80\x93 all night", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"Friday \xE2\x80\x94 all night", "\xE2\x80\x94", TEXT_LOOK_DASH, 1u, {0}},
        {"one\xE2\x80\x93two", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"one\xE2\x80\x94two", "\xE2\x80\x94", TEXT_LOOK_DASH, 1u, {0}},
        {"\xD0\xBF\xD0\xB5\xD1\x82\xD1\x8A\xD0\xBA \xE2\x80\x93 \xD1\x86\xD1\x8F\xD0\xBB\xD0\xB0", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"\xD0\xBD\xD0\xBE\xD1\x89 \xE2\x80\x94 \xD0\xB7\xD0\xB2\xD1\x83\xD0\xBA", "\xE2\x80\x94", TEXT_LOOK_DASH, 1u, {0}},
        {"start \xE2\x80\x93 22:00", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"22:00 \xE2\x80\x93 late", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"top\nword \xE2\x80\x93 next", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"one \xE2\x80\x93\ttwo", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"trailing \xE2\x80\x93", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
        {"end \xE2\x80\x93\nnext", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u, {0}},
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
        "line\n\xE2\x80\x93 bullet",
        "word \xE2\x80\x93 ,",
    };
    text_look_test_run_no(test, rows, sizeof rows / sizeof rows[0], TEXT_LOOK_DASH);
}

CTEST_SUITE(
    "text_look_kinds",
    {"links_yes", text_look_test_links_yes},
    {"links_no", text_look_test_links_no},
    {"contacts_yes", text_look_test_contacts_yes},
    {"contacts_no", text_look_test_contacts_no},
    {"dashes_yes", text_look_test_dashes_yes},
    {"dashes_no", text_look_test_dashes_no}
)
