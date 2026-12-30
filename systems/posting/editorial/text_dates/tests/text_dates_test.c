#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_dates/text_dates.h"

typedef struct text_dates_test_case {
    const char *text;
    int32_t near_day;
    uint32_t count;
    int32_t days[4];
} text_dates_test_case;

typedef struct text_dates_test_span {
    const char *text;
    int32_t near_day;
    uint32_t index;
    size_t offset;
    size_t length;
    const char *piece;
} text_dates_test_span;

static text_dates_out text_dates_test_out;

static const text_dates_test_case TEXT_DATES_TEST_NUMERIC[] = {
    {"31.12", 20635, 1u, {20453, 0, 0, 0}},
    {"31.12.", 20635, 1u, {20453, 0, 0, 0}},
    {"31.12.2026", 20635, 1u, {20818, 0, 0, 0}},
    {"31.12.26", 20635, 1u, {20818, 0, 0, 0}},
    {"1.1", 20635, 1u, {20454, 0, 0, 0}},
    {"01.01", 20635, 1u, {20454, 0, 0, 0}},
    {"31/12", 20635, 1u, {20453, 0, 0, 0}},
    {"31/12/2026", 20635, 1u, {20818, 0, 0, 0}},
    {"31/12/26", 20635, 1u, {20818, 0, 0, 0}},
    {"text 31.12 end", 20635, 1u, {20453, 0, 0, 0}},
    {"(1.1)", 20635, 1u, {20454, 0, 0, 0}},
    {"31.12, next", 20635, 1u, {20453, 0, 0, 0}},
    {"31.12!", 20635, 1u, {20453, 0, 0, 0}},
    {"31.12: party", 20635, 1u, {20453, 0, 0, 0}},
    {"31.12:", 20635, 1u, {20453, 0, 0, 0}},
    {"31.12.2026г.", 20635, 1u, {20818, 0, 0, 0}},
    {"31.12.2026Г", 20635, 1u, {20818, 0, 0, 0}},
    {"1/2/2026", 20635, 1u, {20485, 0, 0, 0}},
    {"29/2/2024", 20635, 1u, {19782, 0, 0, 0}},
    {"1.2.1970", 20635, 1u, {31, 0, 0, 0}},
    {"31.12.2199", 20635, 1u, {84005, 0, 0, 0}},
    {"1.1.2000", 20635, 1u, {10957, 0, 0, 0}},
    {"31.12.99", 20635, 1u, {47481, 0, 0, 0}},
};

static const char *const TEXT_DATES_TEST_BOUNDARY_NONE[] = {
    "a31.12",
    "131.12",
    ".31.12",
    "/31.12",
    ":31.12",
    "-31.12",
    "+31.12",
    "€31.12",
    "$31.12",
    "£31.12",
    "31.12a",
    "31.12г",
    "31.121",
    "31.12/",
    "31.12:30",
    "31.12.2026гости",
    "x31/12",
    "31/12x",
    "31/12/2026a",
    "31.12.2026x",
    "31.12.20261",
    "31.12.202",
    "12.10.12.1",
};

static const text_dates_test_case TEXT_DATES_TEST_WORDS[] = {
    {"31 December", 20635, 1u, {20453, 0, 0, 0}},
    {"31 December 2026", 20635, 1u, {20818, 0, 0, 0}},
    {"31st December", 20635, 1u, {20453, 0, 0, 0}},
    {"31st of December", 20635, 1u, {20453, 0, 0, 0}},
    {"December 31", 20635, 1u, {20453, 0, 0, 0}},
    {"December 31st, 2026", 20635, 1u, {20818, 0, 0, 0}},
    {"31 Dec", 20635, 1u, {20453, 0, 0, 0}},
    {"31 Dec.", 20635, 1u, {20453, 0, 0, 0}},
    {"31 декември", 20635, 1u, {20453, 0, 0, 0}},
    {"31-ви декември", 20635, 1u, {20453, 0, 0, 0}},
    {"1-ви януари", 20635, 1u, {20454, 0, 0, 0}},
    {"2-ри февруари", 20635, 1u, {20486, 0, 0, 0}},
    {"3-ти март", 20635, 1u, {20515, 0, 0, 0}},
    {"20-ти април", 20635, 1u, {20563, 0, 0, 0}},
    {"1ви май", 20635, 1u, {20574, 0, 0, 0}},
    {"31 декември 2026", 20635, 1u, {20818, 0, 0, 0}},
    {"31 дек.", 20635, 1u, {20453, 0, 0, 0}},
    {"31 дек. 2026", 20635, 1u, {20818, 0, 0, 0}},
    {"31st of December 2026", 20635, 1u, {20818, 0, 0, 0}},
    {"DECEMBER 31ST, 2026", 20635, 1u, {20818, 0, 0, 0}},
    {"31 DEC.", 20635, 1u, {20453, 0, 0, 0}},
    {"31 ДЕК.", 20635, 1u, {20453, 0, 0, 0}},
    {"31 December 22:00", 20635, 1u, {20453, 0, 0, 0}},
    {"31 December 22 h", 20635, 1u, {20453, 0, 0, 0}},
    {"31 декември 20 лв", 20635, 1u, {20453, 0, 0, 0}},
    {"December 31, 22:00", 20635, 1u, {20453, 0, 0, 0}},
    {"31 December: party", 20635, 1u, {20453, 0, 0, 0}},
    {"31 декември 2026г.", 20635, 1u, {20818, 0, 0, 0}},
    {"31 декември 2026 г.", 20635, 1u, {20818, 0, 0, 0}},
    {"8-ми декември 2026", 20635, 1u, {20795, 0, 0, 0}},
    {"27-ми декември 2026", 20635, 1u, {20814, 0, 0, 0}},
    {"7-ти декември 2026", 20635, 1u, {20794, 0, 0, 0}},
    {"15 September", 20635, 1u, {20711, 0, 0, 0}},
};

static const text_dates_test_case TEXT_DATES_TEST_ROWS[] = {
    {"30 and 31 December", 20635, 2u, {20817, 20453, 0, 0}},
    {"30, 31 December", 20635, 2u, {20817, 20453, 0, 0}},
    {"30,31 December", 20635, 2u, {20817, 20453, 0, 0}},
    {"30-31 December", 20635, 2u, {20817, 20453, 0, 0}},
    {"30 - 31 December", 20635, 2u, {20817, 20453, 0, 0}},
    {"30–31 December", 20635, 2u, {20817, 20453, 0, 0}},
    {"30 и 31 декември", 20635, 2u, {20817, 20453, 0, 0}},
    {"30-ти и 31-ви декември", 20635, 2u, {20817, 20453, 0, 0}},
    {"28.12 - 31.12", 20635, 2u, {20815, 20453, 0, 0}},
    {"1, 2, 3, 4 January", 20635, 4u, {20454, 20455, 20456, 20457}},
    {"30 and 31 December 2026", 20635, 2u, {20817, 20818, 0, 0}},
    {"1, 1, 2 January 2026", 20635, 2u, {20454, 20455, 0, 0}},
    {"27, 28, 29, 30 February 2024", 20635, 3u, {19780, 19781, 19782, 0}},
    {"1, 2, 3, 4, 5 January", 20635, 0u, {0, 0, 0, 0}},
};

static const text_dates_test_case TEXT_DATES_TEST_YEARS[] = {
    {"3.1", 20815, 1u, {20821, 0, 0, 0}},
    {"28.12", 20456, 1u, {20450, 0, 0, 0}},
    {"3.1", 20456, 1u, {20456, 0, 0, 0}},
    {"28.12", 20815, 1u, {20815, 0, 0, 0}},
    {"1.3", 12295, 1u, {12478, 0, 0, 0}},
    {"1.3.2003", 12295, 1u, {12112, 0, 0, 0}},
    {"31.12.2026", 0, 1u, {20818, 0, 0, 0}},
    {"31.12.26", 0, 1u, {20818, 0, 0, 0}},
    {"31/12/2026", 0, 1u, {20818, 0, 0, 0}},
    {"1.1.1970", 20635, 1u, {0, 0, 0, 0}},
    {"31.12.2199", 20635, 1u, {84005, 0, 0, 0}},
    {"1.1.1969", 20635, 0u, {0, 0, 0, 0}},
    {"31.12.2200", 20635, 0u, {0, 0, 0, 0}},
    {"1.1.99", 20635, 1u, {47117, 0, 0, 0}},
    {"1.1.00", 20635, 1u, {10957, 0, 0, 0}},
    {"31 December 2026", 0, 1u, {20818, 0, 0, 0}},
    {"31 December 1969", 20635, 0u, {0, 0, 0, 0}},
    {"31 December 2200", 20635, 0u, {0, 0, 0, 0}},
    {"31 декември 2026", 0, 1u, {20818, 0, 0, 0}},
    {"31 декември 1969", 20635, 0u, {0, 0, 0, 0}},
    {"29.02", 20815, 1u, {21243, 0, 0, 0}},
    {"29.02", 19768, 1u, {19782, 0, 0, 0}},
    {"29.02", 20512, 1u, {19782, 0, 0, 0}},
};

static const text_dates_test_case TEXT_DATES_TEST_INVALID[] = {
    {"31.11", 20635, 0u, {0, 0, 0, 0}},
    {"31.11.2026", 20635, 0u, {0, 0, 0, 0}},
    {"30.02", 20635, 0u, {0, 0, 0, 0}},
    {"30.02.2026", 20635, 0u, {0, 0, 0, 0}},
    {"29.02.2025", 20635, 0u, {0, 0, 0, 0}},
    {"29.02.2026", 20635, 0u, {0, 0, 0, 0}},
    {"31.04", 20635, 0u, {0, 0, 0, 0}},
    {"31.04.2026", 20635, 0u, {0, 0, 0, 0}},
    {"31.06", 20635, 0u, {0, 0, 0, 0}},
    {"31.09", 20635, 0u, {0, 0, 0, 0}},
    {"32.01", 20635, 0u, {0, 0, 0, 0}},
    {"0.1", 20635, 0u, {0, 0, 0, 0}},
    {"1.0", 20635, 0u, {0, 0, 0, 0}},
    {"1.13", 20635, 0u, {0, 0, 0, 0}},
    {"00.01", 20635, 0u, {0, 0, 0, 0}},
    {"01.00", 20635, 0u, {0, 0, 0, 0}},
    {"31.12.0", 20635, 0u, {0, 0, 0, 0}},
    {"30 February", 20635, 0u, {0, 0, 0, 0}},
    {"31 April", 20635, 0u, {0, 0, 0, 0}},
    {"30 February 2028", 20635, 0u, {0, 0, 0, 0}},
    {"31 April 2026", 20635, 0u, {0, 0, 0, 0}},
    {"29 February 2026", 20635, 0u, {0, 0, 0, 0}},
    {"29 February 2025", 20635, 0u, {0, 0, 0, 0}},
    {"30 February 2024", 20635, 0u, {0, 0, 0, 0}},
    {"31 November 2026", 20635, 0u, {0, 0, 0, 0}},
    {"29 February 2024", 20635, 1u, {19782, 0, 0, 0}},
    {"29.02.2024", 20635, 1u, {19782, 0, 0, 0}},
    {"29/02/2028", 20635, 1u, {21243, 0, 0, 0}},
};

static const char *const TEXT_DATES_TEST_TIME_NONE[] = {
    "22.30",
    "10.11 h",
    "10.11 H",
    "10.11 ч",
    "10.11 ч.",
    "от 10.11 часа",
    "10.11 часа",
    "10.11 час",
    "10.11 hours",
    "10.11:30",
    "22:30",
};

static const char *const TEXT_DATES_TEST_PRICE_NONE[] = {
    "€12.10",
    "$12.10",
    "£12.10",
    "12.10 €",
    "12.10€",
    "12.10 лв",
    "12.10 лв.",
    "12.10 EUR",
    "12.10 eur",
    "12.10 BGN",
    "12.10%",
    "12.10 %",
    "12.10 euro",
    "31 December EUR",
};

static const char *const TEXT_DATES_TEST_VERSION_NONE[] = {
    "1.2.3",
    "1.2.3.4",
    "10.0.0.1",
    "10.12.2026.1",
    "v1.2",
    "version 1.2.3",
    "address 10.0.0.1",
    "1.2.123",
    "10.12.202",
};

static const char *const TEXT_DATES_TEST_LINK_PHONE_NONE[] = {
    "http://example.org/10.11",
    "https://example.org/x?d=31.12",
    "www.example.org/?d=31.12",
    "t.me/dates/10.11",
    "see http://example.org/?d=31.12 ok",
    "+00 000 000 000",
    "000.000.0000",
    "088 123 4567",
    "02/123456",
    "000/000/0000",
    "tel +00-000-000-000",
    "0888.123.456",
    "1234.56.78",
    "24/7",
    "open 24/7!",
    "1/2 price",
};

static const char *const TEXT_DATES_TEST_WORD_NONE[] = {
    "may",
    "march",
    "31",
    "December",
    "31st",
    "st of December",
    "31 Decemberish",
    "31 Decembera",
    "31 Decembers",
    "31 Decx",
    "December 31stx",
    "31 st December",
    "31-ри декември",
    "18-ми декември",
    "6-ми декември",
    "2-ви февруари",
    "1-ти януари",
    "31 декемврих",
};

static const text_dates_test_case TEXT_DATES_TEST_PLAIN[] = {
    {"10.11", 20635, 1u, {20767, 0, 0, 0}},
    {"plain 10.11 here", 20635, 1u, {20767, 0, 0, 0}},
    {"10/11", 20635, 1u, {20767, 0, 0, 0}},
    {"10.11.", 20635, 1u, {20767, 0, 0, 0}},
    {"see http://example.org/?d=1.1 31.12", 20635, 1u, {20453, 0, 0, 0}},
    {"see www.example.org/?d=1.1 31.12", 20635, 1u, {20453, 0, 0, 0}},
};

static const text_dates_test_span TEXT_DATES_TEST_SPANS[] = {
    {"on 31.12.2026 ok", 20635, 0u, 3u, 10u, "31.12.2026"},
    {"31 December 2026", 20635, 0u, 0u, 16u, "31 December 2026"},
    {"31st of December", 20635, 0u, 0u, 16u, "31st of December"},
    {"December 31st, 2026", 20635, 0u, 0u, 19u, "December 31st, 2026"},
    {"31.12.", 20635, 0u, 0u, 6u, "31.12."},
    {"31 Dec.", 20635, 0u, 0u, 7u, "31 Dec."},
    {"30 and 31 December", 20635, 0u, 0u, 2u, "30"},
    {"30 and 31 December", 20635, 1u, 7u, 11u, "31 December"},
    {"30-31 December", 20635, 0u, 0u, 2u, "30"},
    {"30-31 December", 20635, 1u, 3u, 11u, "31 December"},
    {"30–31 December", 20635, 1u, 5u, 11u, "31 December"},
    {"30, 31 December", 20635, 1u, 4u, 11u, "31 December"},
    {"28.12 - 31.12", 20635, 0u, 0u, 5u, "28.12"},
    {"28.12 - 31.12", 20635, 1u, 8u, 5u, "31.12"},
    {"31 дек.", 20635, 0u, 0u, 10u, "31 дек."},
    {"30 и 31 декември", 20635, 1u, 6u, 19u, "31 декември"},
    {"31-ви декември", 20635, 0u, 0u, 24u, "31-ви декември"},
};

static void text_dates_test_check_rows(ctest_t *test, const text_dates_test_case *rows, size_t count) {
    for (size_t row = 0u; row < count; row++) {
        text_dates_ask ask = {.text = core_str_from_cstr(rows[row].text), .near_day = rows[row].near_day};
        text_dates_find(&ask, &text_dates_test_out);
        CHECK_EQ_U64(test, text_dates_test_out.count, rows[row].count);
        for (uint32_t index = 0u; index < rows[row].count && index < 4u; index++) {
            CHECK_EQ_I64(test, text_dates_test_out.finds[index].local_day, rows[row].days[index]);
        }
    }
}

static void text_dates_test_check_none(ctest_t *test, const char *const *rows, size_t count) {
    for (size_t row = 0u; row < count; row++) {
        text_dates_ask ask = {.text = core_str_from_cstr(rows[row]), .near_day = 20635};
        text_dates_find(&ask, &text_dates_test_out);
        CHECK_EQ_U64(test, text_dates_test_out.count, 0u);
    }
}

static void text_dates_test_rule_1_numeric(ctest_t *test) {
    text_dates_test_check_rows(test, TEXT_DATES_TEST_NUMERIC,
                               sizeof TEXT_DATES_TEST_NUMERIC / sizeof TEXT_DATES_TEST_NUMERIC[0]);
}

static void text_dates_test_rule_1_boundaries(ctest_t *test) {
    text_dates_test_check_none(test, TEXT_DATES_TEST_BOUNDARY_NONE,
                               sizeof TEXT_DATES_TEST_BOUNDARY_NONE / sizeof TEXT_DATES_TEST_BOUNDARY_NONE[0]);
}

static void text_dates_test_rule_2_words(ctest_t *test) {
    text_dates_test_check_rows(test, TEXT_DATES_TEST_WORDS,
                               sizeof TEXT_DATES_TEST_WORDS / sizeof TEXT_DATES_TEST_WORDS[0]);
}

static void text_dates_test_rule_3_rows(ctest_t *test) {
    text_dates_test_check_rows(test, TEXT_DATES_TEST_ROWS,
                               sizeof TEXT_DATES_TEST_ROWS / sizeof TEXT_DATES_TEST_ROWS[0]);
}

static void text_dates_test_rule_4_years(ctest_t *test) {
    text_dates_test_check_rows(test, TEXT_DATES_TEST_YEARS,
                               sizeof TEXT_DATES_TEST_YEARS / sizeof TEXT_DATES_TEST_YEARS[0]);
}

static void text_dates_test_rule_5_invalid(ctest_t *test) {
    text_dates_test_check_rows(test, TEXT_DATES_TEST_INVALID,
                               sizeof TEXT_DATES_TEST_INVALID / sizeof TEXT_DATES_TEST_INVALID[0]);
}

static void text_dates_test_rule_6_time(ctest_t *test) {
    text_dates_test_check_none(test, TEXT_DATES_TEST_TIME_NONE,
                               sizeof TEXT_DATES_TEST_TIME_NONE / sizeof TEXT_DATES_TEST_TIME_NONE[0]);
}

static void text_dates_test_rule_6_price(ctest_t *test) {
    text_dates_test_check_none(test, TEXT_DATES_TEST_PRICE_NONE,
                               sizeof TEXT_DATES_TEST_PRICE_NONE / sizeof TEXT_DATES_TEST_PRICE_NONE[0]);
}

static void text_dates_test_rule_6_version(ctest_t *test) {
    text_dates_test_check_none(test, TEXT_DATES_TEST_VERSION_NONE,
                               sizeof TEXT_DATES_TEST_VERSION_NONE / sizeof TEXT_DATES_TEST_VERSION_NONE[0]);
}

static void text_dates_test_rule_6_link_phone(ctest_t *test) {
    text_dates_test_check_none(test, TEXT_DATES_TEST_LINK_PHONE_NONE,
                               sizeof TEXT_DATES_TEST_LINK_PHONE_NONE / sizeof TEXT_DATES_TEST_LINK_PHONE_NONE[0]);
}

static void text_dates_test_rule_6_words(ctest_t *test) {
    text_dates_test_check_none(test, TEXT_DATES_TEST_WORD_NONE,
                               sizeof TEXT_DATES_TEST_WORD_NONE / sizeof TEXT_DATES_TEST_WORD_NONE[0]);
}

static void text_dates_test_rule_6_plain(ctest_t *test) {
    text_dates_test_check_rows(test, TEXT_DATES_TEST_PLAIN,
                               sizeof TEXT_DATES_TEST_PLAIN / sizeof TEXT_DATES_TEST_PLAIN[0]);
}

static void text_dates_test_rule_7_duplicates(ctest_t *test) {
    text_dates_ask ask = {.text = core_str_from_cstr("31 December 2026 then 31.12.2026"), .near_day = 20635};
    text_dates_find(&ask, &text_dates_test_out);
    CHECK_EQ_U64(test, text_dates_test_out.count, 1u);
    CHECK_EQ_I64(test, text_dates_test_out.finds[0].local_day, 20818);
    CHECK_EQ_U64(test, text_dates_test_out.finds[0].offset, 0u);
    ask.text = core_str_from_cstr("1.1.2026 2.1.2026 1.1.2026");
    text_dates_find(&ask, &text_dates_test_out);
    CHECK_EQ_U64(test, text_dates_test_out.count, 2u);
    CHECK_EQ_I64(test, text_dates_test_out.finds[0].local_day, 20454);
    CHECK_EQ_I64(test, text_dates_test_out.finds[1].local_day, 20455);
    CHECK_EQ_U64(test, text_dates_test_out.is_cut, 0u);
}

static void text_dates_test_rule_7_limit_8(ctest_t *test) {
    const char *eight = "1.1.2026 2.1.2026 3.1.2026 4.1.2026 5.1.2026 6.1.2026 7.1.2026 8.1.2026";
    const char *nine = "1.1.2026 2.1.2026 3.1.2026 4.1.2026 5.1.2026 6.1.2026 7.1.2026 8.1.2026 9.1.2026";
    text_dates_ask ask = {.text = core_str_from_cstr(eight), .near_day = 20635};
    text_dates_find(&ask, &text_dates_test_out);
    CHECK_EQ_U64(test, text_dates_test_out.count, 8u);
    CHECK_EQ_U64(test, text_dates_test_out.is_cut, 0u);
    ask.text = core_str_from_cstr(nine);
    text_dates_find(&ask, &text_dates_test_out);
    CHECK_EQ_U64(test, text_dates_test_out.count, 8u);
    CHECK_EQ_U64(test, text_dates_test_out.is_cut, 1u);
}

static void text_dates_test_rule_8_offsets(ctest_t *test) {
    size_t count = sizeof TEXT_DATES_TEST_SPANS / sizeof TEXT_DATES_TEST_SPANS[0];
    for (size_t row = 0u; row < count; row++) {
        const text_dates_test_span *span = &TEXT_DATES_TEST_SPANS[row];
        text_dates_ask ask = {.text = core_str_from_cstr(span->text), .near_day = span->near_day};
        text_dates_find(&ask, &text_dates_test_out);
        CHECK(test, span->index < text_dates_test_out.count);
        size_t offset = text_dates_test_out.finds[span->index].offset;
        size_t length = text_dates_test_out.finds[span->index].length;
        CHECK_EQ_U64(test, offset, span->offset);
        CHECK_EQ_U64(test, length, span->length);
        CHECK_EQ_MEM(test, span->text + offset, length, span->piece, strlen(span->piece));
    }
}

static void text_dates_test_rule_9_inputs(ctest_t *test) {
    text_dates_ask ask = {0};
    text_dates_find(NULL, &text_dates_test_out);
    CHECK_EQ_U64(test, text_dates_test_out.count, 0u);
    text_dates_find(&ask, &text_dates_test_out);
    CHECK_EQ_U64(test, text_dates_test_out.count, 0u);
    CHECK_EQ_U64(test, text_dates_test_out.looks, 0u);
    text_dates_find(&ask, NULL);
    ask.near_day = 20635;
    ask.text = (core_str_t){NULL, 0u};
    text_dates_find(&ask, &text_dates_test_out);
    CHECK_EQ_U64(test, text_dates_test_out.count, 0u);
    static const char zero_text[] = {'3', '1', '.', '1', '2', '\0', ' ', '1', '.', '1'};
    ask.text = (core_str_t){zero_text, sizeof zero_text};
    text_dates_find(&ask, &text_dates_test_out);
    CHECK_EQ_U64(test, text_dates_test_out.count, 2u);
    CHECK_EQ_I64(test, text_dates_test_out.finds[0].local_day, 20453);
    CHECK_EQ_I64(test, text_dates_test_out.finds[1].local_day, 20454);
    static const char broken[] = "31.12 \xFF 1.1";
    ask.text = (core_str_t){broken, sizeof broken - 1u};
    text_dates_find(&ask, &text_dates_test_out);
    CHECK_EQ_U64(test, text_dates_test_out.count, 2u);
    CHECK_EQ_I64(test, text_dates_test_out.finds[0].local_day, 20453);
    CHECK_EQ_I64(test, text_dates_test_out.finds[1].local_day, 20454);
    static const char truncated[] = "31.12 \xE2\x80";
    ask.text = (core_str_t){truncated, sizeof truncated - 1u};
    text_dates_find(&ask, &text_dates_test_out);
    CHECK_EQ_U64(test, text_dates_test_out.count, 1u);
    CHECK_EQ_I64(test, text_dates_test_out.finds[0].local_day, 20453);
}

static void text_dates_test_fill(char *buffer, size_t length, const char *piece) {
    size_t piece_len = strlen(piece);
    for (size_t index = 0u; index < length; index++) {
        buffer[index] = piece[index % piece_len];
    }
}

static void text_dates_test_check_work(ctest_t *test, char *buffer, size_t length, const char *piece) {
    text_dates_test_fill(buffer, length, piece);
    text_dates_ask ask = {.text = (core_str_t){buffer, length}, .near_day = 20635};
    text_dates_find(&ask, &text_dates_test_out);
    CHECK(test, text_dates_test_out.looks <= 32u * 8192u + 256u);
    CHECK(test, text_dates_test_out.count <= 8u);
}

static void text_dates_test_rule_9_hostile(ctest_t *test) {
    static char buffer[8192];
    text_dates_test_check_work(test, buffer, sizeof buffer, "1.");
    text_dates_test_check_work(test, buffer, sizeof buffer, "31 ");
    text_dates_test_check_work(test, buffer, sizeof buffer, "д");
    text_dates_test_check_work(test, buffer, sizeof buffer, "1,");
    text_dates_test_check_work(test, buffer, sizeof buffer, "a ");
    text_dates_test_check_work(test, buffer, sizeof buffer, "www");
    text_dates_test_check_work(test, buffer, sizeof buffer, "30 and ");
    text_dates_test_check_work(test, buffer, sizeof buffer, "12.12.12.12 ");
}

CTEST_SUITE(
    "text_dates",
    {"rule_1_numeric", text_dates_test_rule_1_numeric},
    {"rule_1_boundaries", text_dates_test_rule_1_boundaries},
    {"rule_2_words", text_dates_test_rule_2_words},
    {"rule_3_rows", text_dates_test_rule_3_rows},
    {"rule_4_years", text_dates_test_rule_4_years},
    {"rule_5_invalid", text_dates_test_rule_5_invalid},
    {"rule_6_time", text_dates_test_rule_6_time},
    {"rule_6_price", text_dates_test_rule_6_price},
    {"rule_6_version", text_dates_test_rule_6_version},
    {"rule_6_link_phone", text_dates_test_rule_6_link_phone},
    {"rule_6_words", text_dates_test_rule_6_words},
    {"rule_6_plain", text_dates_test_rule_6_plain},
    {"rule_7_duplicates", text_dates_test_rule_7_duplicates},
    {"rule_7_limit_8", text_dates_test_rule_7_limit_8},
    {"rule_8_offsets", text_dates_test_rule_8_offsets},
    {"rule_9_inputs", text_dates_test_rule_9_inputs},
    {"rule_9_hostile", text_dates_test_rule_9_hostile}
)
