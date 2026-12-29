#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_look/text_look.h"

typedef struct text_look_row {
    const char *text;
    const char *want;
    uint8_t kind;
    uint8_t count;
} text_look_row;

typedef struct text_look_red {
    uint64_t wrong;
    uint64_t none;
} text_look_red;

static text_look_out text_look_reader_out;

static const text_look_row TEXT_LOOK_PHONES[] = {
    {"\xD1\x82\xD0\xB5\xD0\xBB:0000000000", "0000000000", TEXT_LOOK_CONTACT, 1u},
    {"\xD1\x82\xD0\xB5\xD0\xBB.0000000000", "0000000000", TEXT_LOOK_CONTACT, 1u},
    {"(0000) 000 000", "(0000) 000 000", TEXT_LOOK_CONTACT, 1u},
    {"(00) 000 0000", "(00) 000 0000", TEXT_LOOK_CONTACT, 1u},
    {"(+000) 000 000 000", "(+000) 000 000 000", TEXT_LOOK_CONTACT, 1u},
    {"0000000000 / 0000000000", "0000000000", TEXT_LOOK_CONTACT, 2u},
    {"0000000000/0000000000", "0000000000", TEXT_LOOK_CONTACT, 2u},
    {"0000000000 0000000000", "0000000000", TEXT_LOOK_CONTACT, 2u},
    {"+00 000 000 000 +00 000 000 000", "+00 000 000 000", TEXT_LOOK_CONTACT, 2u},
    {"+00 000 000 000 20.12 22:00", "+00 000 000 000", TEXT_LOOK_CONTACT, 1u},
    {"0000  000  000", "0000  000  000", TEXT_LOOK_CONTACT, 1u},
    {"0000\xC2\xA0" "000\xC2\xA0" "000", "0000\xC2\xA0" "000\xC2\xA0" "000", TEXT_LOOK_CONTACT, 1u},
    {"0000\xE2\x80\x89" "000\xE2\x80\x89" "000", "0000\xE2\x80\x89" "000\xE2\x80\x89" "000", TEXT_LOOK_CONTACT, 1u},
    {"0000\xE2\x80\x93" "000\xE2\x80\x93" "000", "0000\xE2\x80\x93" "000\xE2\x80\x93" "000", TEXT_LOOK_CONTACT, 1u},
    {"0000\xE2\x80\x94" "000\xE2\x80\x94" "000", "0000\xE2\x80\x94" "000\xE2\x80\x94" "000", TEXT_LOOK_CONTACT, 1u},
    {"0000 \xE2\x80\x93 000 000", "0000 \xE2\x80\x93 000 000", TEXT_LOOK_CONTACT, 1u},
    {"WhatsApp 100000000000", "100000000000", TEXT_LOOK_CONTACT, 1u},
    {"tel0000000000", "0000000000", TEXT_LOOK_CONTACT, 1u},
    {"\xD1\x82\xD0\xB5\xD0\xBB" "0000000000", "0000000000", TEXT_LOOK_CONTACT, 1u},
    {"0000000000tel", "0000000000", TEXT_LOOK_CONTACT, 1u},
    {"0000000000\xD1\x82\xD0\xB5\xD0\xBB", "0000000000", TEXT_LOOK_CONTACT, 1u},
};

static const text_look_row TEXT_LOOK_LINKS[] = {
    {"example.club/x", "example.club/x", TEXT_LOOK_LINK, 1u},
    {"example.co.uk/a", "example.co.uk/a", TEXT_LOOK_LINK, 1u},
    {"example.ly/abc", "example.ly/abc", TEXT_LOOK_LINK, 1u},
    {"\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x80.\xD0\xB1\xD0\xB3/\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4",
     "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x80.\xD0\xB1\xD0\xB3/\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4", TEXT_LOOK_LINK, 1u},
    {"my_club.example.org/a", "my_club.example.org/a", TEXT_LOOK_LINK, 1u},
    {"example.club", "example.club", TEXT_LOOK_LINK, 1u},
    {"example.events", "example.events", TEXT_LOOK_LINK, 1u},
    {"example.info", "example.info", TEXT_LOOK_LINK, 1u},
    {"example.io", "example.io", TEXT_LOOK_LINK, 1u},
    {"example.app", "example.app", TEXT_LOOK_LINK, 1u},
    {"example.co.uk", "example.co.uk", TEXT_LOOK_LINK, 1u},
    {"\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x80.\xD0\xB1\xD0\xB3",
     "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x80.\xD0\xB1\xD0\xB3", TEXT_LOOK_LINK, 1u},
    {"Example.org", "Example.org", TEXT_LOOK_LINK, 1u},
    {"example.ORG.BG", "example.ORG.BG", TEXT_LOOK_LINK, 1u},
    {"\xD0\xB1\xD0\xB8\xD0\xBB\xD0\xB5\xD1\x82\xD0\xB8https://example.org/a", "https://example.org/a", TEXT_LOOK_LINK, 1u},
    {"example.org\xD0\xB1\xD0\xB8\xD0\xBB\xD0\xB5\xD1\x82\xD0\xB8", "example.org", TEXT_LOOK_LINK, 1u},
    {"a.b/c example.org,example.net", "example.org", TEXT_LOOK_LINK, 2u},
    {"(example.org)", "example.org", TEXT_LOOK_LINK, 1u},
    {"example.org.", "example.org", TEXT_LOOK_LINK, 1u},
};

static const text_look_row TEXT_LOOK_CONTACTS[] = {
    {"@example_club\xD0\xBF\xD0\xB8\xD1\x88\xD0\xB5\xD1\x82\xD0\xB5", "@example_club", TEXT_LOOK_CONTACT, 1u},
    {"\xD0\xBF\xD0\xB8\xD1\x88\xD0\xB5\xD1\x82\xD0\xB5@example_club", "@example_club", TEXT_LOOK_CONTACT, 1u},
    {"some.one@example.org\xD0\xBF\xD0\xB8\xD1\x88\xD0\xB5\xD1\x82\xD0\xB5", "some.one@example.org", TEXT_LOOK_CONTACT, 1u},
    {"email/some.one@example.org", "some.one@example.org", TEXT_LOOK_CONTACT, 1u},
    {"\xD0\xBF\xD0\xB8\xD1\x88\xD0\xB5\xD1\x82\xD0\xB5some.one@example.org", "some.one@example.org", TEXT_LOOK_CONTACT, 1u},
};

static const text_look_row TEXT_LOOK_DASHES[] = {
    {"word \xE2\x80\x95 word", "\xE2\x80\x95", TEXT_LOOK_DASH, 1u},
    {"Come! \xE2\x80\x93 now", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u},
    {"\xF0\x9F\x8E\x89 \xE2\x80\x93 now", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u},
    {"word \xE2\x80\x93", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u},
    {"word \xE2\x80\x93\nnext", "\xE2\x80\x93", TEXT_LOOK_DASH, 1u},
};

static const text_look_row TEXT_LOOK_SILENT[] = {
    {"today.Me", NULL, TEXT_LOOK_NONE, 0u},
    {"music.Link", NULL, TEXT_LOOK_NONE, 0u},
    {"0.33333333", NULL, TEXT_LOOK_NONE, 0u},
    {"01 01 2027", NULL, TEXT_LOOK_NONE, 0u},
    {"01.01.2027", NULL, TEXT_LOOK_NONE, 0u},
    {"01/01/2027", NULL, TEXT_LOOK_NONE, 0u},
    {"00:00-04:00", NULL, TEXT_LOOK_NONE, 0u},
    {"00.00 \xE2\x80\x93 04.00", NULL, TEXT_LOOK_NONE, 0u},
    {"01.12\xE2\x80\x93" "31.12", NULL, TEXT_LOOK_NONE, 0u},
    {"22.00 - 04.00", NULL, TEXT_LOOK_NONE, 0u},
    {"00 000 000 EUR", NULL, TEXT_LOOK_NONE, 0u},
    {"20 000 000 \xD0\xBB\xD0\xB2", NULL, TEXT_LOOK_NONE, 0u},
    {"10 \xE2\x80\x93 20", NULL, TEXT_LOOK_NONE, 0u},
    {"a.b/c", NULL, TEXT_LOOK_NONE, 0u},
    {"example.x/y", NULL, TEXT_LOOK_NONE, 0u},
    {"\xE2\x80\x93 item", NULL, TEXT_LOOK_NONE, 0u},
    {"word \xE2\x80\x93 ,", NULL, TEXT_LOOK_NONE, 0u},
    {"1000000000", NULL, TEXT_LOOK_NONE, 0u},
    {"000000000000000", NULL, TEXT_LOOK_NONE, 0u},
    {"bad@nodot", NULL, TEXT_LOOK_NONE, 0u},
    {"notes.txt", NULL, TEXT_LOOK_NONE, 0u},
};

static uint64_t text_look_test_places(const text_look_out *out) {
    return (uint64_t)out->counts[TEXT_LOOK_LINK] + out->counts[TEXT_LOOK_CONTACT] + out->counts[TEXT_LOOK_DASH];
}

static bool text_look_test_row_ok(const text_look_row *row, const text_look_out *out) {
    if (text_look_test_places(out) != row->count) return false;
    if (row->count == 0u) return true;
    if (out->counts[row->kind] != row->count) return false;
    for (size_t idx = 0u; idx < out->find_count; idx++) {
        const text_look_hit *hit = &out->finds[idx];
        if (hit->kind != row->kind) continue;
        return hit->length == strlen(row->want) && memcmp(row->text + hit->offset, row->want, hit->length) == 0;
    }
    return false;
}

static void text_look_test_rows(ctest_t *test, const text_look_row *rows, size_t count) {
    text_look_red red = {0u, 0u};
    CHECK(test, count <= 64u);
    for (size_t idx = 0u; idx < count && idx < 64u; idx++) {
        text_look_ask ask = {.text = core_str_from_cstr(rows[idx].text)};
        text_look_find(&ask, &text_look_reader_out);
        if (text_look_test_row_ok(&rows[idx], &text_look_reader_out)) continue;
        red.wrong |= (uint64_t)1u << idx;
        if (text_look_test_places(&text_look_reader_out) == 0u) red.none |= (uint64_t)1u << idx;
    }
    CHECK_EQ_U64(test, red.wrong, 0u);
    CHECK_EQ_U64(test, red.none, 0u);
}

static void text_look_test_reader_phones(ctest_t *test) {
    text_look_test_rows(test, TEXT_LOOK_PHONES, sizeof TEXT_LOOK_PHONES / sizeof TEXT_LOOK_PHONES[0]);
}

static void text_look_test_reader_links(ctest_t *test) {
    text_look_test_rows(test, TEXT_LOOK_LINKS, sizeof TEXT_LOOK_LINKS / sizeof TEXT_LOOK_LINKS[0]);
}

static void text_look_test_reader_contacts(ctest_t *test) {
    text_look_test_rows(test, TEXT_LOOK_CONTACTS, sizeof TEXT_LOOK_CONTACTS / sizeof TEXT_LOOK_CONTACTS[0]);
}

static void text_look_test_reader_dashes(ctest_t *test) {
    text_look_test_rows(test, TEXT_LOOK_DASHES, sizeof TEXT_LOOK_DASHES / sizeof TEXT_LOOK_DASHES[0]);
}

static void text_look_test_reader_silent(ctest_t *test) {
    text_look_test_rows(test, TEXT_LOOK_SILENT, sizeof TEXT_LOOK_SILENT / sizeof TEXT_LOOK_SILENT[0]);
}

CTEST_SUITE(
    "text_look_reader",
    {"phones", text_look_test_reader_phones},
    {"links", text_look_test_reader_links},
    {"contacts", text_look_test_reader_contacts},
    {"dashes", text_look_test_reader_dashes},
    {"silent", text_look_test_reader_silent}
)
