#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_dates/text_dates.h"

typedef struct text_dates_months_case {
    const char *text;
    int32_t near_day;
    uint32_t count;
    int32_t days[4];
} text_dates_months_case;

static text_dates_out text_dates_months_out;

static const text_dates_months_case TEXT_DATES_MONTHS_EN[] = {
    {"15 JANUARY", 20635, 1u, {20468, 0, 0, 0}},
    {"15 january", 20635, 1u, {20468, 0, 0, 0}},
    {"15 FEBRUARY", 20635, 1u, {20499, 0, 0, 0}},
    {"15 february", 20635, 1u, {20499, 0, 0, 0}},
    {"15 MARCH", 20635, 1u, {20527, 0, 0, 0}},
    {"15 march", 20635, 1u, {20527, 0, 0, 0}},
    {"15 APRIL", 20635, 1u, {20558, 0, 0, 0}},
    {"15 april", 20635, 1u, {20558, 0, 0, 0}},
    {"15 MAY", 20635, 1u, {20588, 0, 0, 0}},
    {"15 may", 20635, 1u, {20588, 0, 0, 0}},
    {"15 JUNE", 20635, 1u, {20619, 0, 0, 0}},
    {"15 june", 20635, 1u, {20619, 0, 0, 0}},
    {"15 JULY", 20635, 1u, {20649, 0, 0, 0}},
    {"15 july", 20635, 1u, {20649, 0, 0, 0}},
    {"15 AUGUST", 20635, 1u, {20680, 0, 0, 0}},
    {"15 august", 20635, 1u, {20680, 0, 0, 0}},
    {"15 SEPTEMBER", 20635, 1u, {20711, 0, 0, 0}},
    {"15 september", 20635, 1u, {20711, 0, 0, 0}},
    {"15 OCTOBER", 20635, 1u, {20741, 0, 0, 0}},
    {"15 october", 20635, 1u, {20741, 0, 0, 0}},
    {"15 NOVEMBER", 20635, 1u, {20772, 0, 0, 0}},
    {"15 november", 20635, 1u, {20772, 0, 0, 0}},
    {"15 DECEMBER", 20635, 1u, {20802, 0, 0, 0}},
    {"15 december", 20635, 1u, {20802, 0, 0, 0}},
};

static const text_dates_months_case TEXT_DATES_MONTHS_BG[] = {
    {"15 ЯНУАРИ", 20635, 1u, {20468, 0, 0, 0}},
    {"15 януари", 20635, 1u, {20468, 0, 0, 0}},
    {"15 ФЕВРУАРИ", 20635, 1u, {20499, 0, 0, 0}},
    {"15 февруари", 20635, 1u, {20499, 0, 0, 0}},
    {"15 МАРТ", 20635, 1u, {20527, 0, 0, 0}},
    {"15 март", 20635, 1u, {20527, 0, 0, 0}},
    {"15 АПРИЛ", 20635, 1u, {20558, 0, 0, 0}},
    {"15 април", 20635, 1u, {20558, 0, 0, 0}},
    {"15 МАЙ", 20635, 1u, {20588, 0, 0, 0}},
    {"15 май", 20635, 1u, {20588, 0, 0, 0}},
    {"15 ЮНИ", 20635, 1u, {20619, 0, 0, 0}},
    {"15 юни", 20635, 1u, {20619, 0, 0, 0}},
    {"15 ЮЛИ", 20635, 1u, {20649, 0, 0, 0}},
    {"15 юли", 20635, 1u, {20649, 0, 0, 0}},
    {"15 АВГУСТ", 20635, 1u, {20680, 0, 0, 0}},
    {"15 август", 20635, 1u, {20680, 0, 0, 0}},
    {"15 СЕПТЕМВРИ", 20635, 1u, {20711, 0, 0, 0}},
    {"15 септември", 20635, 1u, {20711, 0, 0, 0}},
    {"15 ОКТОМВРИ", 20635, 1u, {20741, 0, 0, 0}},
    {"15 октомври", 20635, 1u, {20741, 0, 0, 0}},
    {"15 НОЕМВРИ", 20635, 1u, {20772, 0, 0, 0}},
    {"15 ноември", 20635, 1u, {20772, 0, 0, 0}},
    {"15 ДЕКЕМВРИ", 20635, 1u, {20802, 0, 0, 0}},
    {"15 декември", 20635, 1u, {20802, 0, 0, 0}},
};

static const text_dates_months_case TEXT_DATES_MONTHS_SHORT[] = {
    {"15 jan", 20635, 1u, {20468, 0, 0, 0}},
    {"15 feb", 20635, 1u, {20499, 0, 0, 0}},
    {"15 mar", 20635, 1u, {20527, 0, 0, 0}},
    {"15 apr", 20635, 1u, {20558, 0, 0, 0}},
    {"15 jun", 20635, 1u, {20619, 0, 0, 0}},
    {"15 jul", 20635, 1u, {20649, 0, 0, 0}},
    {"15 aug", 20635, 1u, {20680, 0, 0, 0}},
    {"15 sep", 20635, 1u, {20711, 0, 0, 0}},
    {"15 sept", 20635, 1u, {20711, 0, 0, 0}},
    {"15 oct", 20635, 1u, {20741, 0, 0, 0}},
    {"15 nov", 20635, 1u, {20772, 0, 0, 0}},
    {"15 dec", 20635, 1u, {20802, 0, 0, 0}},
    {"15 ян.", 20635, 1u, {20468, 0, 0, 0}},
    {"15 фев.", 20635, 1u, {20499, 0, 0, 0}},
    {"15 мар.", 20635, 1u, {20527, 0, 0, 0}},
    {"15 апр.", 20635, 1u, {20558, 0, 0, 0}},
    {"15 авг.", 20635, 1u, {20680, 0, 0, 0}},
    {"15 септ.", 20635, 1u, {20711, 0, 0, 0}},
    {"15 окт.", 20635, 1u, {20741, 0, 0, 0}},
    {"15 ноем.", 20635, 1u, {20772, 0, 0, 0}},
    {"15 дек.", 20635, 1u, {20802, 0, 0, 0}},
};

static const text_dates_months_case TEXT_DATES_MONTHS_DE[] = {
    {"15 Januar", 20635, 1u, {20468, 0, 0, 0}},
    {"15. JANUAR", 20635, 1u, {20468, 0, 0, 0}},
    {"15. Februar", 20635, 1u, {20499, 0, 0, 0}},
    {"15. März", 20635, 1u, {20527, 0, 0, 0}},
    {"15. MÄRZ 2026", 20635, 1u, {20527, 0, 0, 0}},
    {"15. April", 20635, 1u, {20558, 0, 0, 0}},
    {"1. Mai", 20635, 1u, {20574, 0, 0, 0}},
    {"15. Juni", 20635, 1u, {20619, 0, 0, 0}},
    {"15. Juli", 20635, 1u, {20649, 0, 0, 0}},
    {"15. August", 20635, 1u, {20680, 0, 0, 0}},
    {"15. September", 20635, 1u, {20711, 0, 0, 0}},
    {"15. Oktober", 20635, 1u, {20741, 0, 0, 0}},
    {"15. November", 20635, 1u, {20772, 0, 0, 0}},
    {"15. Dezember 2026", 20635, 1u, {20802, 0, 0, 0}},
    {"31. Dez.", 20635, 1u, {20453, 0, 0, 0}},
    {"15 okt", 20635, 1u, {20741, 0, 0, 0}},
    {"Dezember 31", 20635, 1u, {20453, 0, 0, 0}},
    {"30. und 31. Dezember", 20635, 2u, {20817, 20453, 0, 0}},
    {"30. bis 31. Dezember", 20635, 2u, {20817, 20453, 0, 0}},
    {"at 10. May I", 20635, 0u, {0, 0, 0, 0}},
    {"10. March", 20635, 0u, {0, 0, 0, 0}},
    {"31. декември", 20635, 0u, {0, 0, 0, 0}},
    {"31. December", 20635, 0u, {0, 0, 0, 0}},
};

static void text_dates_months_test_check(ctest_t *test, const text_dates_months_case *rows, size_t count) {
    for (size_t row = 0u; row < count; row++) {
        text_dates_ask ask = {.text = core_str_from_cstr(rows[row].text), .near_day = rows[row].near_day};
        text_dates_find(&ask, &text_dates_months_out);
        CHECK_EQ_U64(test, text_dates_months_out.count, rows[row].count);
        for (uint32_t index = 0u; index < rows[row].count && index < 4u; index++) {
            CHECK_EQ_I64(test, text_dates_months_out.finds[index].local_day, rows[row].days[index]);
        }
    }
}

static void text_dates_months_test_english(ctest_t *test) {
    text_dates_months_test_check(test, TEXT_DATES_MONTHS_EN, sizeof TEXT_DATES_MONTHS_EN / sizeof TEXT_DATES_MONTHS_EN[0]);
}

static void text_dates_months_test_bulgarian(ctest_t *test) {
    text_dates_months_test_check(test, TEXT_DATES_MONTHS_BG, sizeof TEXT_DATES_MONTHS_BG / sizeof TEXT_DATES_MONTHS_BG[0]);
}

static void text_dates_months_test_short(ctest_t *test) {
    text_dates_months_test_check(test, TEXT_DATES_MONTHS_SHORT,
                                 sizeof TEXT_DATES_MONTHS_SHORT / sizeof TEXT_DATES_MONTHS_SHORT[0]);
}

static void text_dates_months_test_german(ctest_t *test) {
    text_dates_months_test_check(test, TEXT_DATES_MONTHS_DE, sizeof TEXT_DATES_MONTHS_DE / sizeof TEXT_DATES_MONTHS_DE[0]);
}

static void text_dates_months_test_long_row(ctest_t *test) {
    text_dates_ask ask = {.text = core_str_from_cstr("1, 2, 3, 4, 5 January"), .near_day = 20635};
    text_dates_find(&ask, &text_dates_months_out);
    CHECK_EQ_U64(test, text_dates_months_out.count, 0u);
    CHECK_EQ_U64(test, text_dates_months_out.is_cut, 1u);
    ask.text = core_str_from_cstr("1, 2, 3, 4, 5, 6 January and 7 January");
    text_dates_find(&ask, &text_dates_months_out);
    CHECK_EQ_U64(test, text_dates_months_out.count, 1u);
    CHECK_EQ_U64(test, text_dates_months_out.is_cut, 1u);
    ask.text = core_str_from_cstr("1, 2, 3, 4 January, tables 1, 2, 3, 4, 5 and 6");
    text_dates_find(&ask, &text_dates_months_out);
    CHECK_EQ_U64(test, text_dates_months_out.count, 4u);
    CHECK_EQ_U64(test, text_dates_months_out.is_cut, 0u);
}

CTEST_SUITE(
    "text_dates_months",
    {"rule_2_months_english", text_dates_months_test_english},
    {"rule_2_months_bulgarian", text_dates_months_test_bulgarian},
    {"rule_2_months_german", text_dates_months_test_german},
    {"rule_2_short_months", text_dates_months_test_short},
    {"rule_3_a_row_of_five_days_is_cut", text_dates_months_test_long_row}
)
