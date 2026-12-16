#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_row/d1_row.h"

enum { BYTE_VALUES = 256, LONG_BYTES = 1200, NAME_ROOM = 16 };

static const uint32_t every_column = (1u << D1_ROW_COLS) - 1u;
static const char *const uuid_one = "0a1b2c3d-0000-4000-8000-000000000001";
static const char *const uuid_two = "0a1b2c3d-0000-4000-8000-000000000002";

static d1_row row;
static d1_brand_row brands[D1_BRANDS_MAX];
static d1_row_scope scope;

static jpull_tok_t token(jpull_kind_t kind, const char *text) {
    jpull_tok_t tok;
    memset(&tok, 0, sizeof tok);
    tok.kind = kind;
    tok.text = core_str_from_cstr(text);
    return tok;
}

static void start(uint8_t family) {
    memset(&row, 0, sizeof row);
    memset(brands, 0, sizeof brands);
    scope = (d1_row_scope){.brands = brands, .count = D1_BRANDS_MAX, .family = family};
}

static bool reads_token(uint8_t column, const jpull_tok_t *tok) {
    uint32_t mark = 1u << column;
    row.good &= ~mark;
    row.bad &= ~mark;
    d1_row_value(&row, &scope, column, tok);
    return d1_row_ok(&row, column);
}

static bool reads(uint8_t column, jpull_kind_t kind, const char *text) {
    jpull_tok_t tok = token(kind, text);
    return reads_token(column, &tok);
}

static bool reads_text(uint8_t column, const char *text) { return reads(column, JP_STRING, text); }

static void t_a_key_is_one_column_once(ctest_t *test) {
    start(D1_ROW_RESV);
    CHECK_EQ_U64(test, d1_row_key(&row, every_column, core_str_from_cstr("id")), D1_ROW_COL_ID);
    CHECK_EQ_U64(test, d1_row_key(&row, every_column, core_str_from_cstr("kind")), D1_ROW_COL_KIND);
    CHECK_EQ_U64(test, d1_row_key(&row, every_column, core_str_from_cstr("ident")), D1_ROW_COL_NONE);
    CHECK_EQ_U64(test, d1_row_key(&row, every_column, (core_str_t){NULL, 0}), D1_ROW_COL_NONE);
    CHECK_EQ_U64(test, d1_row_key(&row, 1u << D1_ROW_COL_ID, core_str_from_cstr("tbl")), D1_ROW_COL_NONE);
    CHECK_EQ_U64(test, row.seen, 1u << D1_ROW_COL_ID | 1u << D1_ROW_COL_KIND);
    CHECK_EQ_U64(test, row.bad, 0);
    CHECK_EQ_U64(test, d1_row_key(&row, every_column, core_str_from_cstr("id")), D1_ROW_COL_ID);
    CHECK_EQ_U64(test, row.bad, 1u << D1_ROW_COL_ID);
}

static void t_a_repeated_column_stays_bad(ctest_t *test) {
    jpull_tok_t tok = token(JP_STRING, uuid_one);
    start(D1_ROW_RESV);
    (void)d1_row_key(&row, every_column, core_str_from_cstr("id"));
    (void)d1_row_key(&row, every_column, core_str_from_cstr("id"));
    d1_row_value(&row, &scope, D1_ROW_COL_ID, &tok);
    CHECK(test, !d1_row_ok(&row, D1_ROW_COL_ID));
}

static void t_a_row_is_whole_when_every_needed_column_is_good(ctest_t *test) {
    const uint32_t both = 1u << D1_ROW_COL_ID | 1u << D1_ROW_COL_CANCELLED;
    const uint32_t need = 1u << D1_ROW_COL_ID;
    start(D1_ROW_RESV);
    row.seen = both;
    row.good = need;
    row.bad = both & ~need;
    CHECK(test, d1_row_whole(&row, both, need));
    CHECK(test, !d1_row_whole(&row, both, both));
    row.seen = need;
    CHECK(test, !d1_row_whole(&row, both, need));
    row.seen = both;
    row.bad = both;
    CHECK(test, !d1_row_whole(&row, both, need));
}

static void t_no_object_and_no_list_is_a_value(ctest_t *test) {
    start(D1_ROW_RESV);
    CHECK(test, !reads(D1_ROW_COL_LANG, JP_BEGIN_OBJ, ""));
    CHECK(test, !reads(D1_ROW_COL_KIND, JP_BEGIN_ARR, ""));
    CHECK(test, reads(D1_ROW_COL_LANG, JP_NULL, ""));
    d1_row_value(&row, &scope, D1_ROW_COL_NONE, NULL);
}

static void t_a_party_is_one_to_255(ctest_t *test) {
    start(D1_ROW_RESV);
    CHECK(test, reads(D1_ROW_COL_PARTY, JP_NUMBER, "1"));
    CHECK_EQ_U64(test, row.party, 1);
    CHECK(test, reads(D1_ROW_COL_PARTY, JP_NUMBER, "254"));
    CHECK_EQ_U64(test, row.party, 254);
    CHECK(test, reads(D1_ROW_COL_PARTY, JP_NUMBER, "255"));
    CHECK_EQ_U64(test, row.party, 255);
    CHECK(test, !reads(D1_ROW_COL_PARTY, JP_NUMBER, "0"));
    CHECK(test, !reads(D1_ROW_COL_PARTY, JP_NUMBER, "256"));
    CHECK(test, !reads(D1_ROW_COL_PARTY, JP_NUMBER, "-1"));
    CHECK(test, !reads_text(D1_ROW_COL_PARTY, "4"));
}

static bool language_kept(char first, char second) {
    char text[D1_ROW_LANG_BYTES] = {first, second};
    jpull_tok_t tok = token(JP_STRING, "");
    tok.text = (core_str_t){text, sizeof text};
    memset(row.lang, 0, sizeof row.lang);
    return reads_token(D1_ROW_COL_LANG, &tok) && memcmp(row.lang, text, sizeof text) == 0;
}

static void t_a_language_is_two_small_letters(ctest_t *test) {
    uint32_t wrong = 0;
    start(D1_ROW_RESV);
    for (uint32_t value = 1; value < BYTE_VALUES; value++) {
        unsigned char byte = (unsigned char)value;
        bool small = value >= 'a' && value <= 'z';
        char raw;
        memcpy(&raw, &byte, 1);
        if (language_kept(raw, 'g') != small || language_kept('b', raw) != small) wrong++;
    }
    CHECK_EQ_U64(test, wrong, 0);
    memset(row.lang, 0, sizeof row.lang);
    CHECK(test, reads_text(D1_ROW_COL_LANG, "bul"));
    CHECK_EQ_U64(test, (uint64_t)row.lang[0], 0);
}

static bool status_is(const char *text, uint8_t want) {
    return reads_text(D1_ROW_COL_STATUS, text) && row.status == want;
}

static void t_a_status_depends_on_the_family(ctest_t *test) {
    start(D1_ROW_RESV);
    CHECK(test, status_is("active", D1_ROW_STATUS_ACTIVE));
    CHECK(test, status_is("cancelled", D1_ROW_STATUS_CANCELLED));
    start(D1_ROW_RESV);
    CHECK(test, !reads_text(D1_ROW_COL_STATUS, "published"));
    start(D1_ROW_EVENT);
    CHECK(test, status_is("draft", 0));
    CHECK(test, status_is("published", 1));
    CHECK(test, status_is("hidden", 4));
    CHECK(test, !reads_text(D1_ROW_COL_STATUS, "active"));
}

static void t_a_kind_is_numbered_from_one(ctest_t *test) {
    start(D1_ROW_EVENT);
    CHECK(test, reads_text(D1_ROW_COL_KIND, "party"));
    CHECK_EQ_U64(test, row.kind, 1);
    CHECK(test, reads_text(D1_ROW_COL_KIND, "education"));
    CHECK_EQ_U64(test, row.kind, 3);
    CHECK(test, reads_text(D1_ROW_COL_KIND, "other"));
    CHECK_EQ_U64(test, row.kind, 0);
}

static void number_the_brands(void) {
    for (uint8_t index = 0; index < D1_BRANDS_MAX; index++) {
        brands[index].brand = (uint8_t)(index + 1);
        brands[index].outside[0] = 0x0a;
        brands[index].outside[D1_ID_BYTES - 1] = (uint8_t)(index + 1);
    }
}

static void t_each_brand_has_its_own_bit(ctest_t *test) {
    char ident[] = "0a000000-0000-0000-0000-000000000000";
    start(D1_ROW_EVENT);
    number_the_brands();
    for (uint8_t index = 0; index < D1_BRANDS_MAX; index++) {
        ident[sizeof ident - 2] = "12345678"[index];
        row.extra = 0;
        CHECK(test, reads_text(D1_ROW_COL_BRAND, ident));
        CHECK_EQ_U64(test, row.brand, index + 1u);
        CHECK(test, reads_text(D1_ROW_COL_EXTRA, ident));
        CHECK_EQ_U64(test, row.extra, 1u << index);
    }
    CHECK(test, reads_text(D1_ROW_COL_EXTRA, "0a000000-0000-0000-0000-000000000001,x,"));
    CHECK_EQ_U64(test, row.extra, 0x81);
}

static void t_only_a_usable_brand_is_found(ctest_t *test) {
    const char *first = "0a000000-0000-0000-0000-000000000001";
    start(D1_ROW_EVENT);
    number_the_brands();
    CHECK(test, d1_row_brand_usable(&brands[0]));
    brands[0].name_bytes = D1_BRAND_NAME_MAX + 1;
    CHECK(test, !d1_row_brand_usable(&brands[0]));
    CHECK(test, !reads_text(D1_ROW_COL_BRAND, first));
    brands[0].name_bytes = 0;
    scope.count = 0;
    CHECK(test, !reads_text(D1_ROW_COL_BRAND, first));
    scope.count = UINT8_MAX;
    CHECK(test, reads_text(D1_ROW_COL_BRAND, first));
    scope.brands = NULL;
    CHECK(test, !reads_text(D1_ROW_COL_BRAND, first));
}

static void t_the_texts_are_cut_and_do_not_touch(ctest_t *test) {
    static const uint8_t columns[D1_ROW_TEXTS] = {D1_ROW_COL_NAME, D1_ROW_COL_PHONE, D1_ROW_COL_EMAIL,
                                                  D1_ROW_COL_NOTES, D1_ROW_COL_REASON};
    static const size_t most[D1_ROW_TEXTS] = {D1_ROW_GUEST_MAX, D1_ROW_PHONE_MAX, D1_ROW_EMAIL_MAX, D1_ROW_NOTES_MAX,
                                              D1_ROW_REASON_MAX};
    static char text[LONG_BYTES + 1];
    start(D1_ROW_RESV);
    for (size_t field = 0; field < D1_ROW_TEXTS; field++) {
        memset(text, "abcde"[field], LONG_BYTES);
        CHECK(test, reads_text(columns[field], text));
    }
    for (size_t field = 0; field < D1_ROW_TEXTS; field++) {
        core_str_t kept = d1_row_text(&row, field);
        memset(text, "abcde"[field], LONG_BYTES);
        CHECK_EQ_MEM(test, kept.ptr, kept.len, text, most[field]);
    }
}

static void t_a_text_is_null_or_without_a_nul(ctest_t *test) {
    jpull_tok_t tok = token(JP_STRING, "");
    start(D1_ROW_RESV);
    tok.text = (core_str_t){"a\0b", 3};
    CHECK(test, !reads_token(D1_ROW_COL_NOTES, &tok));
    CHECK(test, reads(D1_ROW_COL_NOTES, JP_NULL, ""));
    CHECK_EQ_U64(test, d1_row_text(&row, D1_ROW_NOTES).len, 0);
    CHECK(test, !reads(D1_ROW_COL_NOTES, JP_NUMBER, "7"));
    tok = token(JP_STRING, "long");
    tok.overlong = true;
    CHECK(test, !reads_token(D1_ROW_COL_NOTES, &tok));
}

static void t_an_event_name_is_trimmed_and_has_a_slug(ctest_t *test) {
    start(D1_ROW_EVENT);
    CHECK(test, reads_text(D1_ROW_COL_NAME, "  Quiet Night "));
    CHECK_EQ_MEM(test, row.name, row.name_len, "Quiet Night", 11);
    CHECK_EQ_MEM(test, row.slug_body, row.slug_len, "quiet-night", 11);
    CHECK(test, row.slug_fits);
}

static void t_ids_are_not_zero_but_for_an_event(ctest_t *test) {
    const char *zero = "00000000-0000-0000-0000-000000000000";
    start(D1_ROW_RESV);
    CHECK(test, reads_text(D1_ROW_COL_ID, uuid_one) && reads_text(D1_ROW_COL_EVENT, uuid_two));
    CHECK_EQ_U64(test, row.ident[D1_ID_BYTES - 1], 1);
    CHECK_EQ_U64(test, row.event[D1_ID_BYTES - 1], 2);
    CHECK(test, !reads_text(D1_ROW_COL_ID, zero));
    CHECK(test, !reads_text(D1_ROW_COL_EVENT, zero));
    start(D1_ROW_EVENT);
    CHECK(test, reads_text(D1_ROW_COL_ID, zero));
    CHECK(test, reads_text(D1_ROW_COL_SERIES, ""));
}

static void t_a_cancelled_time_may_be_absent(ctest_t *test) {
    start(D1_ROW_RESV);
    CHECK(test, reads(D1_ROW_COL_CANCELLED, JP_NULL, "") && !row.cancelled_set);
    CHECK(test, reads_text(D1_ROW_COL_CANCELLED, "2027-01-16T19:30:00Z") && row.cancelled_set);
    CHECK_EQ_I64(test, row.cancelled_ms, 1800127800000);
    CHECK(test, !reads_text(D1_ROW_COL_CANCELLED, "1970-01-01T00:00:00Z") && !row.cancelled_set);
    CHECK(test, !reads(D1_ROW_COL_CREATED, JP_NULL, ""));
}

static void t_a_table_is_one_to_sixteen_bytes(ctest_t *test) {
    char name[NAME_ROOM + 2] = "abcdefghijklmnop";
    start(D1_ROW_RESV);
    CHECK(test, !reads_text(D1_ROW_COL_TBL, ""));
    CHECK(test, reads_text(D1_ROW_COL_TBL, name));
    CHECK_EQ_MEM(test, row.table, D1_TABLE_BYTES, name, NAME_ROOM);
    name[NAME_ROOM] = 'q';
    CHECK(test, !reads_text(D1_ROW_COL_TBL, name));
}

CTEST_SUITE("d1_row",
            {"a_key_is_one_column_once", t_a_key_is_one_column_once},
            {"a_repeated_column_stays_bad", t_a_repeated_column_stays_bad},
            {"a_row_is_whole_when_every_needed_column_is_good", t_a_row_is_whole_when_every_needed_column_is_good},
            {"no_object_and_no_list_is_a_value", t_no_object_and_no_list_is_a_value},
            {"a_party_is_one_to_255", t_a_party_is_one_to_255},
            {"a_language_is_two_small_letters", t_a_language_is_two_small_letters},
            {"a_status_depends_on_the_family", t_a_status_depends_on_the_family},
            {"a_kind_is_numbered_from_one", t_a_kind_is_numbered_from_one},
            {"each_brand_has_its_own_bit", t_each_brand_has_its_own_bit},
            {"only_a_usable_brand_is_found", t_only_a_usable_brand_is_found},
            {"the_texts_are_cut_and_do_not_touch", t_the_texts_are_cut_and_do_not_touch},
            {"a_text_is_null_or_without_a_nul", t_a_text_is_null_or_without_a_nul},
            {"an_event_name_is_trimmed_and_has_a_slug", t_an_event_name_is_trimmed_and_has_a_slug},
            {"ids_are_not_zero_but_for_an_event", t_ids_are_not_zero_but_for_an_event},
            {"a_cancelled_time_may_be_absent", t_a_cancelled_time_may_be_absent},
            {"a_table_is_one_to_sixteen_bytes", t_a_table_is_one_to_sixteen_bytes})
