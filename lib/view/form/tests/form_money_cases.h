#ifndef LIB_VIEW_FORM_TESTS_FORM_MONEY_CASES_H
#define LIB_VIEW_FORM_TESTS_FORM_MONEY_CASES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/form/form_read.h"

typedef struct form_money_case {
    const char *typed;
    int64_t low;
    int64_t high;
    bool required;
    form_rc outcome;
    int64_t cents;
    const char *shown;
    const char *said;
} form_money_case;

enum { FORM_CASES_HIGH = 100000000 };

static const form_money_case form_money_right[] = {
    {"45", 0, FORM_CASES_HIGH, false, FORM_READ, 4500, "45.00 \xe2\x82\xac", ""},
    {"45,5", 0, FORM_CASES_HIGH, false, FORM_READ, 4550, "45.50 \xe2\x82\xac", ""},
    {"45.5", 0, FORM_CASES_HIGH, false, FORM_READ, 4550, "45.50 \xe2\x82\xac", ""},
    {"45,50", 0, FORM_CASES_HIGH, false, FORM_READ, 4550, "45.50 \xe2\x82\xac", ""},
    {"45.50", 0, FORM_CASES_HIGH, false, FORM_READ, 4550, "45.50 \xe2\x82\xac", ""},
    {"45,50 \xe2\x82\xac", 0, FORM_CASES_HIGH, false, FORM_READ, 4550, "45.50 \xe2\x82\xac", ""},
    {"45.50 EUR", 0, FORM_CASES_HIGH, false, FORM_READ, 4550, "45.50 \xe2\x82\xac", ""},
    {"0,05", 0, FORM_CASES_HIGH, false, FORM_READ, 5, "0.05 \xe2\x82\xac", ""},
    {"12,50", 0, FORM_CASES_HIGH, false, FORM_READ, 1250, "12.50 \xe2\x82\xac", ""},
    {"12.50", 0, FORM_CASES_HIGH, false, FORM_READ, 1250, "12.50 \xe2\x82\xac", ""},
    {"1250", 0, FORM_CASES_HIGH, false, FORM_READ, 125000, "1,250.00 \xe2\x82\xac", ""},
    {"1250,00", 0, FORM_CASES_HIGH, false, FORM_READ, 125000, "1,250.00 \xe2\x82\xac", ""},
    {"1250.00", 0, FORM_CASES_HIGH, false, FORM_READ, 125000, "1,250.00 \xe2\x82\xac", ""},
    {"1 250", 0, FORM_CASES_HIGH, false, FORM_READ, 125000, "1,250.00 \xe2\x82\xac", ""},
    {"1 250,00", 0, FORM_CASES_HIGH, false, FORM_READ, 125000, "1,250.00 \xe2\x82\xac", ""},
    {"1\xc2\xa0""250", 0, FORM_CASES_HIGH, false, FORM_READ, 125000, "1,250.00 \xe2\x82\xac", ""},
    {"1\xe2\x80\xaf""250,00", 0, FORM_CASES_HIGH, false, FORM_READ, 125000, "1,250.00 \xe2\x82\xac", ""},
    {"1.250,00", 0, FORM_CASES_HIGH, false, FORM_READ, 125000, "1,250.00 \xe2\x82\xac", ""},
    {"1,250.00", 0, FORM_CASES_HIGH, false, FORM_READ, 125000, "1,250.00 \xe2\x82\xac", ""},
    {"  12,50\xc2\xa0", 0, FORM_CASES_HIGH, false, FORM_READ, 1250, "12.50 \xe2\x82\xac", ""},
    {"1.234.567,89", 0, FORM_CASES_HIGH * 10, false, FORM_READ, 123456789, "1,234,567.89 \xe2\x82\xac", ""},
    {"\xe2\x80\x83""12,50\xe2\xa0\x80", 0, FORM_CASES_HIGH, false, FORM_READ, 1250, "12.50 \xe2\x82\xac", ""},
    {"0", 0, FORM_CASES_HIGH, false, FORM_READ, 0, "0.00 \xe2\x82\xac", ""},
    {"0,00", 0, FORM_CASES_HIGH, false, FORM_READ, 0, "0.00 \xe2\x82\xac", ""},
    {"-1", -10000, FORM_CASES_HIGH, false, FORM_READ, -100, "-1.00 \xe2\x82\xac", ""},
    {"1000,00", 0, 100000, false, FORM_READ, 100000, "1,000.00 \xe2\x82\xac", ""},
    {"0,01", 1, FORM_CASES_HIGH, false, FORM_READ, 1, "0.01 \xe2\x82\xac", ""},
    {"", 0, FORM_CASES_HIGH, false, FORM_EMPTY, 0, "", ""},
};

static const form_money_case form_money_wrong[] = {
    {"1.250", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "",
     "Write 1250 or 1250,00: at most two places after the comma, no sign for thousands."},
    {"1,250", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "",
     "Write 1250 or 1250,00: at most two places after the comma, no sign for thousands."},
    {"12.505", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "",
     "Write 1250 or 1250,00: at most two places after the comma, no sign for thousands."},
    {"0,055", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "",
     "Write 1250 or 1250,00: at most two places after the comma, no sign for thousands."},
    {"1.250.000", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "",
     "Write 1250 or 1250,00: at most two places after the comma, no sign for thousands."},
    {"12a34", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"abc", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"45,", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {",50", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"1 25", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"1,2,3", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"1,250,00", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"1.250.00", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"1250 000", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"1\t250", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"0,250.00", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"0 250", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"1.250 000,00", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"\xe2\x82\xac", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"\xe2\x82\xac""45", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"45 \xd0\xbb\xd0\xb2", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"+45", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"\xef\xbc\x94\xef\xbc\x95", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"4\xd0\x9e", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"4\xe2\x80\x8b""5", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"4\t5", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"1e3", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"45:50", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "Write an amount, for example 45,50."},
    {"-1", 1, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "At least 0,01 \xe2\x82\xac."},
    {"0", 1, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "At least 0,01 \xe2\x82\xac."},
    {"1000,01", 0, 100000, false, FORM_FAULT, 0, "", "At most 1000,00 \xe2\x82\xac."},
    {"1000000000000", 0, 100000, false, FORM_FAULT, 0, "", "At most 1000,00 \xe2\x82\xac."},
    {"-1000000000000", -100, 100000, false, FORM_FAULT, 0, "", "At least -1,00 \xe2\x82\xac."},
    {"\xff", 0, FORM_CASES_HIGH, false, FORM_FAULT, 0, "", "The text holds signs that cannot be saved."},
    {"", 0, FORM_CASES_HIGH, true, FORM_FAULT, 0, "", "Please fill this in."},
    {" \xc2\xa0 ", 0, FORM_CASES_HIGH, true, FORM_FAULT, 0, "", "Please fill this in."},
};

#endif
