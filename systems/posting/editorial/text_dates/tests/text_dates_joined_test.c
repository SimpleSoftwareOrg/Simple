#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_dates/text_dates.h"

typedef struct text_dates_joined_case {
    const char *text;
    int32_t near_day;
    uint32_t count;
    int32_t days[4];
} text_dates_joined_case;

static text_dates_out text_dates_joined_out;

static const text_dates_joined_case TEXT_DATES_JOINED_JOINED[] = {
    {"28.12-31.12", 20635, 2u, {20815, 20453, 0, 0}},
    {"28.12–31.12", 20635, 2u, {20815, 20453, 0, 0}},
    {"28.12—31.12", 20635, 2u, {20815, 20453, 0, 0}},
    {"28.12.-31.12.", 20635, 2u, {20815, 20453, 0, 0}},
    {"28.12.2026-1.1.2027", 20635, 2u, {20815, 20819, 0, 0}},
    {"28.12/31.12", 20635, 2u, {20815, 20453, 0, 0}},
    {"31.12/1.1.", 20635, 2u, {20453, 20454, 0, 0}},
    {"31/12-01/01", 20635, 2u, {20453, 20454, 0, 0}},
    {"28.12-30.12-31.12", 20635, 3u, {20815, 20817, 20453, 0}},
    {"31 December-1 January", 20635, 2u, {20453, 20454, 0, 0}},
    {"31 December/1 January", 20635, 2u, {20453, 20454, 0, 0}},
    {"December 31–January 1", 20635, 2u, {20453, 20454, 0, 0}},
    {"31.12-1 януари", 20635, 2u, {20453, 20454, 0, 0}},
    {"31.12-22:00", 20635, 1u, {20453, 0, 0, 0}},
    {"31.12-", 20635, 1u, {20453, 0, 0, 0}},
    {"31.12-31", 20635, 1u, {20453, 0, 0, 0}},
    {"31.11-1.12", 20635, 1u, {20788, 0, 0, 0}},
};

static const text_dates_joined_case TEXT_DATES_JOINED_PAIRS[] = {
    {"30.-31.12.", 20635, 2u, {20817, 20453, 0, 0}},
    {"09./10.01.", 20635, 2u, {20462, 20463, 0, 0}},
    {"9./10.1.2027", 20635, 2u, {20827, 20828, 0, 0}},
    {"30-31.12", 20635, 2u, {20817, 20453, 0, 0}},
    {"30/31.12", 20635, 2u, {20817, 20453, 0, 0}},
    {"10/11.12", 20635, 2u, {20797, 20798, 0, 0}},
    {"30-ти/31.12", 20635, 2u, {20817, 20453, 0, 0}},
    {"30–31/12", 20635, 2u, {20817, 20453, 0, 0}},
    {"30/31 December", 20635, 2u, {20817, 20453, 0, 0}},
    {"10/11 December", 20635, 2u, {20797, 20798, 0, 0}},
    {"30./31. Dezember", 20635, 2u, {20817, 20453, 0, 0}},
    {"31.-2.1.", 20635, 1u, {20455, 0, 0, 0}},
    {"24/7 December", 20635, 0u, {0, 0, 0, 0}},
    {"24/7, 31 December", 20635, 1u, {20453, 0, 0, 0}},
    {"10-12.5", 20635, 0u, {0, 0, 0, 0}},
    {"10-12.10 лв", 20635, 0u, {0, 0, 0, 0}},
    {"10-11.12 часа", 20635, 0u, {0, 0, 0, 0}},
    {"30 & 31 December", 20635, 2u, {20817, 20453, 0, 0}},
    {"30 to 31 December", 20635, 2u, {20817, 20453, 0, 0}},
    {"от 30 до 31 декември", 20635, 2u, {20817, 20453, 0, 0}},
};

static const text_dates_joined_case TEXT_DATES_JOINED_AFTER_MONTH[] = {
    {"January 9 and 10", 20635, 2u, {20462, 20463, 0, 0}},
    {"January 9 & 10", 20635, 2u, {20462, 20463, 0, 0}},
    {"January 9-10", 20635, 2u, {20462, 20463, 0, 0}},
    {"January 9 to 10", 20635, 2u, {20462, 20463, 0, 0}},
    {"January 9, 2027", 20635, 1u, {20827, 0, 0, 0}},
    {"January 9 and 10, 2027", 20635, 2u, {20827, 20828, 0, 0}},
    {"January 9, 10 people", 20635, 1u, {20462, 0, 0, 0}},
    {"December 9 - 22:00", 20635, 1u, {20796, 0, 0, 0}},
    {"December 9 - 22.30", 20635, 1u, {20796, 0, 0, 0}},
    {"December 9 - 22 h", 20635, 1u, {20796, 0, 0, 0}},
    {"December 9 - 10 pm", 20635, 1u, {20796, 0, 0, 0}},
    {"December 31 - 22:00", 20635, 1u, {20453, 0, 0, 0}},
    {"December 31 and 10 guests", 20635, 1u, {20453, 0, 0, 0}},
    {"January 9 and 10 February", 20635, 2u, {20462, 20494, 0, 0}},
    {"January 1 and 2 and 3 and 4", 20635, 1u, {20454, 0, 0, 0}},
    {"January 9-10 – Winter party", 20635, 2u, {20462, 20463, 0, 0}},
    {"January 9 and 10\nTickets", 20635, 2u, {20462, 20463, 0, 0}},
    {"January 9-10 (two nights)", 20635, 2u, {20462, 20463, 0, 0}},
    {"January 9 and 10 2027", 20635, 2u, {20827, 20828, 0, 0}},
    {"April 29 and 31", 20635, 1u, {20572, 0, 0, 0}},
};

static const text_dates_joined_case TEXT_DATES_JOINED_AMOUNTS[] = {
    {"1.5 l", 20635, 0u, {0, 0, 0, 0}},
    {"1.5 L", 20635, 0u, {0, 0, 0, 0}},
    {"1.5 л", 20635, 0u, {0, 0, 0, 0}},
    {"2.5 литра", 20635, 0u, {0, 0, 0, 0}},
    {"2.5 litres", 20635, 0u, {0, 0, 0, 0}},
    {"1.5 percent", 20635, 0u, {0, 0, 0, 0}},
    {"1.5 процента", 20635, 0u, {0, 0, 0, 0}},
    {"12.10 usd", 20635, 0u, {0, 0, 0, 0}},
    {"12.10 GBP", 20635, 0u, {0, 0, 0, 0}},
    {"12.10 dollars", 20635, 0u, {0, 0, 0, 0}},
    {"12.10 лева", 20635, 0u, {0, 0, 0, 0}},
    {"10.11 pm", 20635, 0u, {0, 0, 0, 0}},
    {"10.11pm", 20635, 0u, {0, 0, 0, 0}},
    {"10.11 AM", 20635, 0u, {0, 0, 0, 0}},
    {"10.11 p.m.", 20635, 0u, {0, 0, 0, 0}},
    {"1.5 kg", 20635, 0u, {0, 0, 0, 0}},
    {"1.5 км", 20635, 0u, {0, 0, 0, 0}},
    {"31.12 am See", 20635, 1u, {20453, 0, 0, 0}},
    {"10.11. am See", 20635, 1u, {20767, 0, 0, 0}},
    {"10.11.2026 am See", 20635, 1u, {20767, 0, 0, 0}},
    {"10.11 Lounge", 20635, 1u, {20767, 0, 0, 0}},
    {"10.11 парти", 20635, 1u, {20767, 0, 0, 0}},
};

static const text_dates_joined_case TEXT_DATES_JOINED_MAY[] = {
    {"Table 5 may enter", 20635, 0u, {0, 0, 0, 0}},
    {"only 18 may come in", 20635, 0u, {0, 0, 0, 0}},
    {"5 may not", 20635, 0u, {0, 0, 0, 0}},
    {"5 may still", 20635, 0u, {0, 0, 0, 0}},
    {"маса 5 май е свободна", 20635, 0u, {0, 0, 0, 0}},
    {"само 5 май ще дойдат", 20635, 0u, {0, 0, 0, 0}},
    {"5 may", 20635, 1u, {20578, 0, 0, 0}},
    {"on 5 may only for members", 20635, 1u, {20578, 0, 0, 0}},
    {"5 May come to us", 20635, 1u, {20578, 0, 0, 0}},
    {"5 May 2026 not", 20635, 1u, {20578, 0, 0, 0}},
    {"На 5 май ще има парти", 20635, 1u, {20578, 0, 0, 0}},
    {"Събота 5 май е", 20635, 1u, {20578, 0, 0, 0}},
    {"5 may, come", 20635, 1u, {20578, 0, 0, 0}},
    {"5th of may come", 20635, 1u, {20578, 0, 0, 0}},
};

static void text_dates_joined_test_check(ctest_t *test, const text_dates_joined_case *rows, size_t count) {
    for (size_t row = 0u; row < count; row++) {
        text_dates_ask ask = {.text = core_str_from_cstr(rows[row].text), .near_day = rows[row].near_day};
        text_dates_find(&ask, &text_dates_joined_out);
        CHECK_EQ_U64(test, text_dates_joined_out.count, rows[row].count);
        for (uint32_t index = 0u; index < rows[row].count && index < 4u; index++) {
            CHECK_EQ_I64(test, text_dates_joined_out.finds[index].local_day, rows[row].days[index]);
        }
    }
}

static void text_dates_joined_test_joined(ctest_t *test) {
    text_dates_joined_test_check(test, TEXT_DATES_JOINED_JOINED,
                                 sizeof TEXT_DATES_JOINED_JOINED / sizeof TEXT_DATES_JOINED_JOINED[0]);
}

static void text_dates_joined_test_pairs(ctest_t *test) {
    text_dates_joined_test_check(test, TEXT_DATES_JOINED_PAIRS,
                                 sizeof TEXT_DATES_JOINED_PAIRS / sizeof TEXT_DATES_JOINED_PAIRS[0]);
}

static void text_dates_joined_test_after_month(ctest_t *test) {
    text_dates_joined_test_check(test, TEXT_DATES_JOINED_AFTER_MONTH,
                                 sizeof TEXT_DATES_JOINED_AFTER_MONTH / sizeof TEXT_DATES_JOINED_AFTER_MONTH[0]);
}

static void text_dates_joined_test_amounts(ctest_t *test) {
    text_dates_joined_test_check(test, TEXT_DATES_JOINED_AMOUNTS,
                                 sizeof TEXT_DATES_JOINED_AMOUNTS / sizeof TEXT_DATES_JOINED_AMOUNTS[0]);
}

static void text_dates_joined_test_may(ctest_t *test) {
    text_dates_joined_test_check(test, TEXT_DATES_JOINED_MAY,
                                 sizeof TEXT_DATES_JOINED_MAY / sizeof TEXT_DATES_JOINED_MAY[0]);
}

static void text_dates_joined_test_work(ctest_t *test) {
    static const char *const pieces[] = {"1.-",   "1/",    "1.1-",  "1.1/",       "31.12/",       "1./2.1.", "1 & ",
                                         "jun ",  "jan 1-", "1 may ", "may 1 to 2 ", "1 Dezember/", "1-1.1",   "маса 5 май ще "};
    static char buffer[8192];
    for (size_t row = 0u; row < sizeof pieces / sizeof pieces[0]; row++) {
        const size_t length = strlen(pieces[row]);
        for (size_t index = 0u; index < sizeof buffer; index++) buffer[index] = pieces[row][index % length];
        text_dates_ask ask = {.text = {buffer, sizeof buffer}, .near_day = 20635};
        text_dates_find(&ask, &text_dates_joined_out);
        CHECK(test, text_dates_joined_out.looks <= 32u * sizeof buffer + 256u);
    }
}

static void text_dates_joined_test_spans(ctest_t *test) {
    text_dates_ask ask = {.text = core_str_from_cstr("on 30.-31.12. ok"), .near_day = 20635};
    text_dates_find(&ask, &text_dates_joined_out);
    CHECK_EQ_U64(test, text_dates_joined_out.count, 2u);
    CHECK_EQ_U64(test, text_dates_joined_out.finds[0].offset, 3u);
    CHECK_EQ_U64(test, text_dates_joined_out.finds[0].length, 2u);
    CHECK_EQ_U64(test, text_dates_joined_out.finds[1].offset, 7u);
    CHECK_EQ_U64(test, text_dates_joined_out.finds[1].length, 6u);
}

CTEST_SUITE(
    "text_dates_joined",
    {"rule_1_dates_behind_a_dash_or_slash", text_dates_joined_test_joined},
    {"rule_3_two_days_before_one_month", text_dates_joined_test_pairs},
    {"rule_3_more_days_after_the_month", text_dates_joined_test_after_month},
    {"rule_6_amounts_and_clock", text_dates_joined_test_amounts},
    {"rule_6_may_as_a_verb", text_dates_joined_test_may},
    {"rule_8_offsets_of_a_pair", text_dates_joined_test_spans},
    {"rule_9_hostile_joints", text_dates_joined_test_work}
)
