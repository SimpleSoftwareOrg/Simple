#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/form/form_read.h"
#include "lib/view/form/tests/form_money_cases.h"

enum { SHOWN_BYTES = 64, UNTOUCHED = -7777 };

typedef struct number_case {
    const char *typed;
    int64_t low;
    int64_t high;
    const char *said;
} number_case;

static const number_case number_wrong[] = {
    {"1.5", 1, 12, "Write a whole number."},    {"1,5", 1, 12, "Write a whole number."},
    {"abc", 1, 12, "Write a whole number."},    {"12a", 1, 12, "Write a whole number."},
    {"1 000", 1, 12, "Write a whole number."},  {"+5", 1, 12, "Write a whole number."},
    {"--1", 1, 12, "Write a whole number."},    {"- 1", 1, 12, "Write a whole number."},
    {"-", 1, 12, "Write a whole number."},      {"\xc2\xbd", 1, 12, "Write a whole number."},
    {"\xd9\xa1", 1, 12, "Write a whole number."}, {"12.", 1, 12, "Write a whole number."},
    {"0x1", 1, 12, "Write a whole number."},    {"1e1", 1, 12, "Write a whole number."},
    {"\xef\xbc\x91", 1, 12, "Write a whole number."}, {"5%", 1, 12, "Write a whole number."},
    {"five", 1, 12, "Write a whole number."},   {"\xd0\xbf\xd0\xb5\xd1\x82", 1, 12, "Write a whole number."},
    {"1\xe2\x80\x8b""2", 1, 12, "Write a whole number."},
    {"9999999999999999999", 1, 12, "Write a whole number."},
    {"0", 1, 12, "Between 1 and 12."},          {"13", 1, 12, "Between 1 and 12."},
    {"-1", 1, 12, "Between 1 and 12."},         {"-6", -5, 5, "Between -5 and 5."},
};

typedef struct decimal_case {
    const char *typed;
    uint8_t places;
    form_rc outcome;
    int64_t thousandths;
    const char *said;
} decimal_case;

static const decimal_case decimals[] = {
    {"0,5", 2, FORM_READ, 500, ""},
    {"0.5", 2, FORM_READ, 500, ""},
    {"1 250", 2, FORM_READ, 1250000, "At most 100."},
    {"1,25", 2, FORM_READ, 1250, ""},
    {"1.250", 2, FORM_FAULT, 0, "Write 1250 or 1250,00: at most two places after the comma, no sign for thousands."},
    {"1.250", 3, FORM_READ, 1250, ""},
    {"1,005", 3, FORM_READ, 1005, ""},
    {"1,0005", 3, FORM_FAULT, 0, "Write 1250 or 1250,00: at most three places after the comma, no sign for thousands."},
    {"100", 2, FORM_READ, 100000, ""},
    {"100,01", 2, FORM_FAULT, 0, "At most 100."},
    {"0,49", 2, FORM_FAULT, 0, "At least 0,5."},
    {"half", 2, FORM_FAULT, 0, "Write a number, for example 0,5."},
    {"\xd0\x9e,5", 2, FORM_FAULT, 0, "Write a number, for example 0,5."},
};

static core_str_t typed_of(const char *text) {
    return core_str_from_cstr(text);
}

static const char *money_shown(int64_t cents, char place[SHOWN_BYTES]) {
    core_buf_t shown;
    if (!core_buf_init(&shown, place, SHOWN_BYTES) || !form_money_show(cents, &shown)) return "not shown";
    return place;
}

static void money_one(ctest_t *test, const form_money_case *item) {
    form_range range = {item->low, item->high, item->required, {0}};
    form_sentence said;
    char place[SHOWN_BYTES];
    int64_t cents = UNTOUCHED;
    form_rc result = form_read_money(typed_of(item->typed), &range, &cents, &said);
    CHECK_EQ_I64(test, result, item->outcome);
    CHECK_EQ_STR(test, said.text, item->said);
    CHECK_EQ_I64(test, cents, item->outcome == FORM_READ ? item->cents : UNTOUCHED);
    if (item->outcome == FORM_READ) CHECK_EQ_STR(test, money_shown(cents, place), item->shown);
}

static void t_money_reads_every_row_of_the_table(ctest_t *test) {
    for (size_t index = 0; index < sizeof form_money_right / sizeof form_money_right[0]; index++) {
        money_one(test, &form_money_right[index]);
    }
}

static void t_money_refuses_every_wrong_way(ctest_t *test) {
    for (size_t index = 0; index < sizeof form_money_wrong / sizeof form_money_wrong[0]; index++) {
        money_one(test, &form_money_wrong[index]);
    }
}

static void t_money_shows_negative_and_large_amounts(ctest_t *test) {
    char place[SHOWN_BYTES];
    CHECK_EQ_STR(test, money_shown(-5, place), "-0.05 \xe2\x82\xac");
    CHECK_EQ_STR(test, money_shown(100000000000, place), "1,000,000,000.00 \xe2\x82\xac");
}

static void t_money_keeps_twelve_whole_digits_and_no_thirteenth(ctest_t *test) {
    form_range wide = {INT64_MIN, INT64_MAX, false, {0}};
    form_sentence said;
    int64_t cents = 0;
    CHECK_EQ_I64(test, form_read_money(typed_of("999999999999,99"), &wide, &cents, &said), FORM_READ);
    CHECK_EQ_I64(test, cents, 99999999999999);
    CHECK_EQ_I64(test, form_read_money(typed_of("1000000000000"), &wide, &cents, &said), FORM_FAULT);
}

static void number_one(ctest_t *test, const number_case *item) {
    form_range range = {item->low, item->high, false, {0}};
    form_sentence said;
    int64_t number = UNTOUCHED;
    CHECK_EQ_I64(test, form_read_number(typed_of(item->typed), &range, &number, &said), FORM_FAULT);
    CHECK_EQ_STR(test, said.text, item->said);
    CHECK_EQ_I64(test, number, UNTOUCHED);
}

static void t_numbers_refuse_every_wrong_way(ctest_t *test) {
    for (size_t index = 0; index < sizeof number_wrong / sizeof number_wrong[0]; index++) {
        number_one(test, &number_wrong[index]);
    }
}

static void t_numbers_take_both_ends_and_empty_is_no_zero(ctest_t *test) {
    form_range range = {1, 12, false, {0}};
    form_sentence said;
    int64_t number = UNTOUCHED;
    CHECK_EQ_I64(test, form_read_number(typed_of("1"), &range, &number, &said), FORM_READ);
    CHECK_EQ_I64(test, number, 1);
    CHECK_EQ_I64(test, form_read_number(typed_of(" 12 "), &range, &number, &said), FORM_READ);
    CHECK_EQ_I64(test, number, 12);
    CHECK_EQ_I64(test, form_read_number(typed_of(""), &range, &number, &said), FORM_EMPTY);
    CHECK_EQ_I64(test, number, 12);
    range.required = true;
    CHECK_EQ_I64(test, form_read_number(typed_of(""), &range, &number, &said), FORM_FAULT);
    CHECK_EQ_STR(test, said.text, "Please fill this in.");
}

static void decimal_one(ctest_t *test, const decimal_case *item) {
    form_decimal_rule rule = {{500, 100000, false, {0}}, item->places, {0}};
    form_sentence said;
    int64_t value = UNTOUCHED;
    form_rc expected = item->thousandths > rule.thousandths.high ? FORM_FAULT : item->outcome;
    CHECK_EQ_I64(test, form_read_decimal(typed_of(item->typed), &rule, &value, &said), expected);
    CHECK_EQ_STR(test, said.text, item->said);
    CHECK_EQ_I64(test, value, expected == FORM_READ ? item->thousandths : UNTOUCHED);
}

static void t_decimals_take_the_places_of_the_row(ctest_t *test) {
    for (size_t index = 0; index < sizeof decimals / sizeof decimals[0]; index++) decimal_one(test, &decimals[index]);
}

static core_str_t said_part(const form_sentence *said, const char *before, const char *after) {
    core_str_t whole = core_str_from_cstr(said->text);
    size_t first = core_str_find(whole, core_str_from_cstr(before));
    core_str_t rest = {NULL, 0};
    size_t past = 0;
    if (first == CORE_NPOS) return rest;
    first += core_str_from_cstr(before).len;
    rest = (core_str_t){whole.ptr + first, whole.len - first};
    past = core_str_find(rest, core_str_from_cstr(after));
    if (past != CORE_NPOS) rest.len = past;
    return rest;
}

static void money_reads_back(ctest_t *test, core_str_t part, int64_t expected) {
    form_range wide = {INT64_MIN, INT64_MAX, true, {0}};
    form_sentence said;
    int64_t cents = UNTOUCHED;
    CHECK_EQ_I64(test, form_read_money(part, &wide, &cents, &said), FORM_READ);
    CHECK_EQ_I64(test, cents, expected);
}

static void money_limit_reads_back(ctest_t *test, const char *typed, const char *before, int64_t expected) {
    form_range range = {-123456, 100000000, true, {0}};
    form_sentence said;
    int64_t cents = 0;
    CHECK_EQ_I64(test, form_read_money(typed_of(typed), &range, &cents, &said), FORM_FAULT);
    money_reads_back(test, said_part(&said, before, "."), expected);
}

static void t_money_limits_and_examples_are_read_back(ctest_t *test) {
    form_range range = {0, 100, true, {0}};
    form_sentence said;
    int64_t cents = 0;
    money_limit_reads_back(test, "-5000", "At least ", -123456);
    money_limit_reads_back(test, "5000000", "At most ", 100000000);
    CHECK_EQ_I64(test, form_read_money(typed_of("abc"), &range, &cents, &said), FORM_FAULT);
    money_reads_back(test, said_part(&said, "for example ", "."), 4550);
    CHECK_EQ_I64(test, form_read_money(typed_of("1.250"), &range, &cents, &said), FORM_FAULT);
    money_reads_back(test, said_part(&said, "Write ", " or "), 125000);
    money_reads_back(test, said_part(&said, " or ", ":"), 125000);
}

static void decimal_reads_back(ctest_t *test, core_str_t part, int64_t expected) {
    form_decimal_rule rule = {{INT64_MIN, INT64_MAX, true, {0}}, 2, {0}};
    form_sentence said;
    int64_t value = UNTOUCHED;
    CHECK_EQ_I64(test, form_read_decimal(part, &rule, &value, &said), FORM_READ);
    CHECK_EQ_I64(test, value, expected);
}

typedef struct said_cut {
    const char *typed;
    const char *before;
    const char *after;
    int64_t thousandths;
} said_cut;

static const said_cut decimal_cuts[] = {
    {"0,1", "At least ", ".", 500},
    {"2000", "At most ", ".", 1250500},
    {"abc", "for example ", ".", 500},
    {"1.250", "Write ", " or ", 1250000},
    {"1.250", " or ", ":", 1250000},
};

static void decimal_said_reads_back(ctest_t *test, const said_cut *cut) {
    form_decimal_rule rule = {{500, 1250500, true, {0}}, 2, {0}};
    form_sentence said;
    int64_t value = 0;
    CHECK_EQ_I64(test, form_read_decimal(typed_of(cut->typed), &rule, &value, &said), FORM_FAULT);
    decimal_reads_back(test, said_part(&said, cut->before, cut->after), cut->thousandths);
}

static void t_decimal_limits_and_examples_are_read_back(ctest_t *test) {
    for (size_t index = 0; index < sizeof decimal_cuts / sizeof decimal_cuts[0]; index++) {
        decimal_said_reads_back(test, &decimal_cuts[index]);
    }
}

static void number_said_reads_back(ctest_t *test, const char *before, const char *after, int64_t expected) {
    form_range range = {-5, 1200, true, {0}};
    form_sentence said;
    int64_t number = 0;
    core_str_t part = {NULL, 0};
    CHECK_EQ_I64(test, form_read_number(typed_of("9999"), &range, &number, &said), FORM_FAULT);
    part = said_part(&said, before, after);
    CHECK_EQ_I64(test, form_read_number(part, &range, &number, &said), FORM_READ);
    CHECK_EQ_I64(test, number, expected);
}

static void t_number_limits_are_read_back(ctest_t *test) {
    number_said_reads_back(test, "Between ", " and ", -5);
    number_said_reads_back(test, " and ", ".", 1200);
}

CTEST_SUITE("form_read", {"money_reads_every_row_of_the_table", t_money_reads_every_row_of_the_table},
            {"money_refuses_every_wrong_way", t_money_refuses_every_wrong_way},
            {"money_shows_negative_and_large_amounts", t_money_shows_negative_and_large_amounts},
            {"money_keeps_twelve_whole_digits_and_no_thirteenth", t_money_keeps_twelve_whole_digits_and_no_thirteenth},
            {"numbers_refuse_every_wrong_way", t_numbers_refuse_every_wrong_way},
            {"numbers_take_both_ends_and_empty_is_no_zero", t_numbers_take_both_ends_and_empty_is_no_zero},
            {"decimals_take_the_places_of_the_row", t_decimals_take_the_places_of_the_row},
            {"money_limits_and_examples_are_read_back", t_money_limits_and_examples_are_read_back},
            {"decimal_limits_and_examples_are_read_back", t_decimal_limits_and_examples_are_read_back},
            {"number_limits_are_read_back", t_number_limits_are_read_back})
