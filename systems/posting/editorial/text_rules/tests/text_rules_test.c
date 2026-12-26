#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

typedef struct text_rules_case {
    const char *text;
    const char *found;
    bool refuse;
    uint8_t reserved[7];
} text_rules_case;

typedef struct text_rules_term_box {
    const char *const *items;
    size_t count;
} text_rules_term_box;

static bool text_rules_test_get_term(const void *context, size_t slot, text_rules_span *out) {
    const text_rules_term_box *box = context;
    if (box == NULL || slot >= box->count) {
        return false;
    }
    out->bytes = (const uint8_t *)box->items[slot];
    out->length = strlen(box->items[slot]);
    return true;
}

static text_rules_span text_rules_test_span(const char *text) {
    return (text_rules_span){(const uint8_t *)text, strlen(text)};
}

static void text_rules_check_price_cases(ctest_t *test, const text_rules_case *cases, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        text_rules_span span = text_rules_test_span(cases[idx].text);
        text_rules_answer answer;
        text_rules_scan_prices(span, &answer);
        CHECK_EQ_U64(test, answer.allowed == 0u, cases[idx].refuse ? 1u : 0u);
        if (cases[idx].refuse && answer.allowed == 0u) {
            CHECK_EQ_U64(test, answer.reason, TEXT_RULES_REFUSE_PRICE);
            CHECK_EQ_MEM(test, span.bytes + answer.match_offset, answer.match_len,
                         cases[idx].found, strlen(cases[idx].found));
        }
    }
}

static void text_rules_check_term_cases(ctest_t *test, const text_rules_terms *terms,
                                        const text_rules_case *cases, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        text_rules_span span = text_rules_test_span(cases[idx].text);
        text_rules_answer answer;
        text_rules_scan_terms(terms, span, &answer);
        CHECK_EQ_U64(test, answer.allowed == 0u, cases[idx].refuse ? 1u : 0u);
        if (cases[idx].refuse && answer.allowed == 0u) {
            CHECK_EQ_U64(test, answer.reason, TEXT_RULES_REFUSE_TERM);
            CHECK_EQ_MEM(test, span.bytes + answer.match_offset, answer.match_len,
                         cases[idx].found, strlen(cases[idx].found));
        }
    }
}

static const text_rules_case TEXT_RULES_PRICE_FOUND_EN[] = {
    {"ticket 20 EUR", "20 EUR", true, {0}},
    {"eur 25.50", "eur 25.50", true, {0}},
    {"30BGN now", "30BGN", true, {0}},
    {"bgn15.00", "bgn15.00", true, {0}},
    {"20 lv.", "20 lv.", true, {0}},
    {"LV 10", "LV 10", true, {0}},
    {"entry \xE2\x82\xAC" "15", "\xE2\x82\xAC" "15", true, {0}},
    {"19,99 \xE2\x82\xAC", "19,99 \xE2\x82\xAC", true, {0}},
    {"10\xE2\x82\xAC", "10\xE2\x82\xAC", true, {0}},
    {"cost $20", "$20", true, {0}},
    {"cost $ 20", "$ 20", true, {0}},
    {"20$ only", "20$", true, {0}},
    {"20 $ only", "20 $", true, {0}},
    {"20euro", "20euro", true, {0}},
    {"20 euro", "20 euro", true, {0}},
    {"euro 20", "euro 20", true, {0}},
    {"20euros", "20euros", true, {0}},
    {"euros 20", "euros 20", true, {0}},
    {"1 200 EUR", "1 200 EUR", true, {0}},
    {"20/30 \xE2\x82\xAC", "20/30 \xE2\x82\xAC", true, {0}},
    {"20 or 30 euro", "20 or 30 euro", true, {0}},
    {"20, 30 or 40 EUR", "20, 30 or 40 EUR", true, {0}},
    {"\xE2\x82\xAC" "20-30", "\xE2\x82\xAC" "20-30", true, {0}},
    {"Entry: 15", "Entry: 15", true, {0}},
    {"  Entry : 20", "Entry : 20", true, {0}},
    {"Entry: 22:00 / 15", "Entry: 22:00 / 15", true, {0}},
    {"FREE ENTRY", "FREE ENTRY", true, {0}},
    {"free\nentrance", "free\nentrance", true, {0}},
    {"free\tentry", "free\tentry", true, {0}},
    {"20\r\nEUR", "20\r\nEUR", true, {0}},
    {"123456789 \xE2\x82\xAC", "123456789 \xE2\x82\xAC", true, {0}},
    {"20 e\xE2\x80\x8Bur", "20 e\xE2\x80\x8Bur", true, {0}},
    {"Entry: 18+ / 12", "Entry: 18+ / 12", true, {0}},
    {"Entry: 3.12 / 10", "Entry: 3.12 / 10", true, {0}},
    {"Entry: 22.00 h / 10", "Entry: 22.00 h / 10", true, {0}},
    {"20\xC2\xA0" "EUR", "20\xC2\xA0" "EUR", true, {0}},
    {"20\xE2\x80\x89" "EUR", "20\xE2\x80\x89" "EUR", true, {0}},
    {"20\xE2\x80\xAF" "EUR", "20\xE2\x80\xAF" "EUR", true, {0}},
    {"free\xE2\x80\x8B" "entry", "free\xE2\x80\x8B" "entry", true, {0}},
    {"US$25", "$25", true, {0}},
    {"US$ 20", "$ 20", true, {0}},
    {"lv.20", "lv.20", true, {0}},
    {"LV.15.50", "LV.15.50", true, {0}},
    {"lv.20-30", "lv.20-30", true, {0}},
    {"\xE2\x82\xAC" "20pp", "\xE2\x82\xAC" "20", true, {0}},
    {"$20k", "$20", true, {0}},
    {"\xE2\x82\xAC" "20p.p.", "\xE2\x82\xAC" "20", true, {0}},
    {"\xC2\xA3" "20pp", "\xC2\xA3" "20", true, {0}},
    {"\xC2\xA3" "20k", "\xC2\xA3" "20", true, {0}},
    {"$20-30pp", "$20-30", true, {0}},
    {"20.-\xE2\x82\xAC", "20.-\xE2\x82\xAC", true, {0}},
    {"20,-EUR", "20,-EUR", true, {0}},
    {"20.\xE2\x80\x93 GBP", "20.\xE2\x80\x93 GBP", true, {0}},
    {"20,\xE2\x80\x93 USD", "20,\xE2\x80\x93 USD", true, {0}},
    {"20.-/30.- \xE2\x82\xAC", "20.-/30.- \xE2\x82\xAC", true, {0}},
    {"Entry: 20.-", "Entry: 20.-", true, {0}},
    {"20 USD", "20 USD", true, {0}},
    {"USD20", "USD20", true, {0}},
    {"20 GBP", "20 GBP", true, {0}},
    {"GBP20", "GBP20", true, {0}},
    {"\xC2\xA3" "20", "\xC2\xA3" "20", true, {0}},
    {"20 \xC2\xA3", "20 \xC2\xA3", true, {0}},
    {"20dollar", "20dollar", true, {0}},
    {"dollar 20", "dollar 20", true, {0}},
    {"20 dollars", "20 dollars", true, {0}},
    {"dollars 20", "dollars 20", true, {0}},
    {"Entry: 25 h", "Entry: 25", true, {0}},
    {"Entry: 24:30", "Entry: 24", true, {0}},
    {"Entry: 22 hours", "Entry: 22", true, {0}},
    {"Entry: 32 December", "Entry: 32", true, {0}},
    {"Entry: 31 Dec 15", "Entry: 31 Dec 15", true, {0}},
    {"Entry: 31 Dec / 15", "Entry: 31 Dec / 15", true, {0}},
    {"Entry: May 100", "Entry: May 100", true, {0}}};

static const text_rules_case TEXT_RULES_PRICE_FOUND_BG[] = {
    {"20 \xD0\xBB\xD0\xB2.", "20 \xD0\xBB\xD0\xB2.", true, {0}},
    {"\xD0\x9B\xD0\x92 15", "\xD0\x9B\xD0\x92 15", true, {0}},
    {"20\xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0", "20\xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0", true, {0}},
    {"20 \xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0", "20 \xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0", true, {0}},
    {"\xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0 20", "\xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0 20", true, {0}},
    {"20\xD0\xBB\xD0\xB5\xD0\xB2", "20\xD0\xBB\xD0\xB5\xD0\xB2", true, {0}},
    {"\xD0\xBB\xD0\xB5\xD0\xB2 20", "\xD0\xBB\xD0\xB5\xD0\xB2 20", true, {0}},
    {"20\xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE", "20\xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE", true, {0}},
    {"\xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE 20", "\xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE 20", true, {0}},
    {"20-30 \xD0\xBB\xD0\xB2", "20-30 \xD0\xBB\xD0\xB2", true, {0}},
    {"20\xE2\x80\x93" "30 \xD0\xBB\xD0\xB2", "20\xE2\x80\x93" "30 \xD0\xBB\xD0\xB2", true, {0}},
    {"20 \xD0\xB8\xD0\xBB\xD0\xB8 30 \xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE",
     "20 \xD0\xB8\xD0\xBB\xD0\xB8 30 \xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE", true, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 10", "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 10", true, {0}},
    {"  \xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4 : 20,50", "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4 : 20,50", true, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22.00 \xD1\x87 / 15",
     "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22.00 \xD1\x87 / 15", true, {0}},
    {"\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4 \xD1\x81\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xB5\xD0\xBD",
     "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4 \xD1\x81\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xB5\xD0\xBD", true, {0}},
    {"\xD0\xA1\xD0\x92\xD0\x9E\xD0\x91\xD0\x9E\xD0\x94\xD0\x95\xD0\x9D \xD0\x92\xD0\xA5\xD0\x9E\xD0\x94",
     "\xD0\xA1\xD0\x92\xD0\x9E\xD0\x91\xD0\x9E\xD0\x94\xD0\x95\xD0\x9D \xD0\x92\xD0\xA5\xD0\x9E\xD0\x94", true, {0}},
    {"\xD0\xB1\xD0\xB5\xD0\xB7\xD0\xBF\xD0\xBB\xD0\xB0\xD1\x82\xD0\xB5\xD0\xBD "
     "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4",
     "\xD0\xB1\xD0\xB5\xD0\xB7\xD0\xBF\xD0\xBB\xD0\xB0\xD1\x82\xD0\xB5\xD0\xBD "
     "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4", true, {0}},
    {"\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4\xD1\x8A\xD1\x82 \xD0\xB5 "
     "\xD1\x81\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xB5\xD0\xBD",
     "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4\xD1\x8A\xD1\x82 \xD0\xB5 "
     "\xD1\x81\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xB5\xD0\xBD", true, {0}},
    {"\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4\xD1\x8A\xD1\x82 \xD0\xB5 "
     "\xD0\xB1\xD0\xB5\xD0\xB7\xD0\xBF\xD0\xBB\xD0\xB0\xD1\x82\xD0\xB5\xD0\xBD",
     "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4\xD1\x8A\xD1\x82 \xD0\xB5 "
     "\xD0\xB1\xD0\xB5\xD0\xB7\xD0\xBF\xD0\xBB\xD0\xB0\xD1\x82\xD0\xB5\xD0\xBD", true, {0}},
    {"\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4\n\xD1\x81\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xB5\xD0\xBD",
     "\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4\n\xD1\x81\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xB5\xD0\xBD", true, {0}},
    {"15\xE2\x80\x8B\xD0\xBB\xD0\xB2", "15\xE2\x80\x8B\xD0\xBB\xD0\xB2", true, {0}},
    {"\xD0\xBB\xD0\xB2.20", "\xD0\xBB\xD0\xB2.20", true, {0}},
    {"\xD0\x9B\xD0\x92.15,50", "\xD0\x9B\xD0\x92.15,50", true, {0}},
    {"\xD0\xBB\xD0\xB2.20/30", "\xD0\xBB\xD0\xB2.20/30", true, {0}},
    {"\xE2\x82\xAC" "20\xD1\x87\xD0\xBE\xD0\xB2\xD0\xB5\xD0\xBA", "\xE2\x82\xAC" "20", true, {0}},
    {"$20\xD1\x87", "$20", true, {0}},
    {"\xC2\xA3" "20\xD0\xBD\xD0\xB0", "\xC2\xA3" "20", true, {0}},
    {"20.- \xD0\xBB\xD0\xB2", "20.- \xD0\xBB\xD0\xB2", true, {0}},
    {"20,- \xD0\xBB\xD0\xB2.", "20,- \xD0\xBB\xD0\xB2.", true, {0}},
    {"20.\xE2\x80\x93 \xD0\xBB\xD0\xB2", "20.\xE2\x80\x93 \xD0\xBB\xD0\xB2", true, {0}},
    {"20,\xE2\x80\x93 \xD0\xBB\xD0\xB2.", "20,\xE2\x80\x93 \xD0\xBB\xD0\xB2.", true, {0}},
    {"20.- \xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE", "20.- \xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE", true, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 20,-", "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 20,-", true, {0}},
    {"20 \xD0\xB5\xD0\xB2\xD1\x80\xD0\xB0", "20 \xD0\xB5\xD0\xB2\xD1\x80\xD0\xB0", true, {0}},
    {"20\xD0\xB5\xD0\xB2\xD1\x80\xD0\xB0", "20\xD0\xB5\xD0\xB2\xD1\x80\xD0\xB0", true, {0}},
    {"\xD0\xB5\xD0\xB2\xD1\x80\xD0\xB0 20", "\xD0\xB5\xD0\xB2\xD1\x80\xD0\xB0 20", true, {0}},
    {"20 \xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80", "20 \xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80", true, {0}},
    {"20\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80", "20\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80", true, {0}},
    {"\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80 20", "\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80 20", true, {0}},
    {"20 \xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80\xD0\xB0",
     "20 \xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80\xD0\xB0", true, {0}},
    {"\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80\xD0\xB0 20",
     "\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80\xD0\xB0 20", true, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 25 \xD1\x87", "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 25", true, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 25 \xD1\x87.", "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 25", true, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22 \xD1\x87.15",
     "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22 \xD1\x87.15", true, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 32 \xD0\xB4\xD0\xB5\xD0\xBA\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8",
     "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 32", true, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 1 \xD1\x8F\xD0\xBD\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8 2027 / 15",
     "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 1 \xD1\x8F\xD0\xBD\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8 2027 / 15", true, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22 \xD1\x87. / 15",
     "\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22 \xD1\x87. / 15", true, {0}}};

static const text_rules_case TEXT_RULES_PRICE_ALLOWED[] = {
    {"Europe tour on 2026-05-01 at 19:30", NULL, false, {0}},
    {"euro10 fooEUR10 20lvx 50% 10 people", NULL, false, {0}},
    {"I have 10. EUR is nice", NULL, false, {0}},
    {"$", NULL, false, {0}},
    {"$$$ sale tonight", NULL, false, {0}},
    {"22:00 doors open", NULL, false, {0}},
    {"3.12 party night", NULL, false, {0}},
    {"18+ club night", NULL, false, {0}},
    {"house 12, street 34", NULL, false, {0}},
    {"Entry: free", NULL, false, {0}},
    {"Entry: free\nDoors 22:00\nRoom 5", NULL, false, {0}},
    {"Entry: 22:00", NULL, false, {0}},
    {"Entry: 22.00 h", NULL, false, {0}},
    {"Entry: 3.12", NULL, false, {0}},
    {"Entry: 3.12.2027", NULL, false, {0}},
    {"Entry: 18+", NULL, false, {0}},
    {"Entry: 1234567890", NULL, false, {0}},
    {"carefree entry", NULL, false, {0}},
    {"free entryway", NULL, false, {0}},
    {"eur 7x", NULL, false, {0}},
    {"20lvab", NULL, false, {0}},
    {"1234567890 \xE2\x82\xAC", NULL, false, {0}},
    {"20\n\nEUR", NULL, false, {0}},
    {"free\n\nentry", NULL, false, {0}},
    {"\xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0\xD0\xBA\xD0\xB0", NULL, false, {0}},
    {"\xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE" "10", NULL, false, {0}},
    {"\xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0" "10", NULL, false, {0}},
    {"\xD0\xBB\xD0\xB5\xD0\xB2" "10", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22:00", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22.00 \xD1\x87", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 3.12", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 3.12.2027", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 18+", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: \xD0\xBD\xD1\x8F\xD0\xBC\xD0\xB0\n\xD0\x97\xD0\xB0\xD0\xBB\xD0\xB0 2",
     NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 0888123456", NULL, false, {0}},
    {"\xD0\x9D\xD0\xBE\xD1\x89 \xD0\xB2 \xD0\xA1\xD0\xBE\xD1\x84\xD0\xB8\xD1\x8F", NULL, false, {0}},
    {"\xD0\x9E\xD1\x82\xD0\xB2\xD0\xB0\xD1\x80\xD1\x8F\xD0\xBC\xD0\xB5 \xD0\xB2 22:00 \xD1\x87", NULL, false, {0}},
    {"\xD0\xA3\xD0\xBB\xD0\xB8\xD1\x86\xD0\xB0 15", NULL, false, {0}},
    {"\xD0\x9A\xD0\xBE\xD0\xBD\xD1\x86\xD0\xB5\xD1\x80\xD1\x82 \xD0\xBD\xD0\xB0 3.12", NULL, false, {0}},
    {"\xD0\xA1\xD0\xB0\xD0\xBC\xD0\xBE 18+", NULL, false, {0}},
    {"\xD0\xA2\xD0\xB5\xD0\xBB 0888 123 456", NULL, false, {0}},
    {"\xD0\x93\xD1\x80\xD1\x83\xD0\xBF\xD0\xB0 20-30 \xD1\x87\xD0\xBE\xD0\xB2\xD0\xB5\xD0\xBA\xD0\xB0",
     NULL, false, {0}},
    {"\xD0\xA1\xD0\xB2\xD0\xBE\xD0\xB1\xD0\xBE\xD0\xB4\xD0\xB5\xD0\xBD\n\n\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4",
     NULL, false, {0}},
    {"\xD0\x9C\xD1\x83\xD0\xB7\xD0\xB8\xD0\xBA\xD0\xB0 100%", NULL, false, {0}},
    {"\xD0\x9F\xD0\xB0\xD1\x80\xD1\x82\xD0\xB8 2026", NULL, false, {0}},
    {"\xD0\x92\xD0\xB5\xD1\x87\xD0\xB5\xD1\x80 \xD0\xBD\xD0\xB0 10 \xD1\x85\xD0\xBE\xD1\x80\xD0\xB0", NULL, false, {0}},
    {"lv.abc", NULL, false, {0}},
    {"\xD0\xBB\xD0\xB2.\xD0\xB2\xD1\x85\xD0\xBE\xD0\xB4", NULL, false, {0}},
    {"usd 7x", NULL, false, {0}},
    {"gbp 7x", NULL, false, {0}},
    {"dollar 7x", NULL, false, {0}},
    {"\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80 7x", NULL, false, {0}},
    {"20.-", NULL, false, {0}},
    {"20,-", NULL, false, {0}},
    {"20.\xE2\x80\x93", NULL, false, {0}},
    {"dollar20", NULL, false, {0}},
    {"dollars20", NULL, false, {0}},
    {"\xD0\xB5\xD0\xB2\xD1\x80\xD0\xB0" "20", NULL, false, {0}},
    {"\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80" "20", NULL, false, {0}},
    {"\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80\xD0\xB0" "20", NULL, false, {0}},
    {"Entry: 20 h", NULL, false, {0}},
    {"Entry: 22h", NULL, false, {0}},
    {"Entry: 0 h", NULL, false, {0}},
    {"Entry: 24 h", NULL, false, {0}},
    {"Entry: 24:00", NULL, false, {0}},
    {"Entry: 22:00 h", NULL, false, {0}},
    {"Entry: 31 December", NULL, false, {0}},
    {"Entry: 31 Dec", NULL, false, {0}},
    {"Entry: December 31", NULL, false, {0}},
    {"Entry: 1 January 2027", NULL, false, {0}},
    {"Entry: Dec 31, 2027", NULL, false, {0}},
    {"Entry: 31 May", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 20 \xD1\x87", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22\xD1\x87", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22 \xD1\x87.", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 22:00 \xD1\x87.", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 0 \xD1\x87.", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 24 \xD1\x87.", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 31 \xD0\xB4\xD0\xB5\xD0\xBA\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8",
     NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 1 \xD1\x8F\xD0\xBD\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8 2027",
     NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: \xD0\xB4\xD0\xB5\xD0\xBA\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8 31",
     NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 15 \xD0\xBC\xD0\xB0\xD1\x80\xD1\x82", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 30 \xD1\x8E\xD0\xBD\xD0\xB8", NULL, false, {0}},
    {"\xD0\x92\xD1\x85\xD0\xBE\xD0\xB4: 1 \xD0\xBC\xD0\xB0\xD0\xB9", NULL, false, {0}}};

static void text_rules_test_prices_en(ctest_t *test) {
    text_rules_check_price_cases(test, TEXT_RULES_PRICE_FOUND_EN,
                                 sizeof TEXT_RULES_PRICE_FOUND_EN / sizeof TEXT_RULES_PRICE_FOUND_EN[0]);
}

static void text_rules_test_prices_bg(ctest_t *test) {
    text_rules_check_price_cases(test, TEXT_RULES_PRICE_FOUND_BG,
                                 sizeof TEXT_RULES_PRICE_FOUND_BG / sizeof TEXT_RULES_PRICE_FOUND_BG[0]);
}

static void text_rules_test_prices_allowed(ctest_t *test) {
    text_rules_check_price_cases(test, TEXT_RULES_PRICE_ALLOWED,
                                 sizeof TEXT_RULES_PRICE_ALLOWED / sizeof TEXT_RULES_PRICE_ALLOWED[0]);
}

static const text_rules_case TEXT_RULES_TERM_CASES[] = {
    {"v\xE2\x80\x8Bip", "v\xE2\x80\x8Bip", true, {0}},
    {"v\xE2\x80\x8Cip", "v\xE2\x80\x8Cip", true, {0}},
    {"v\xE2\x80\x8Dip", "v\xE2\x80\x8Dip", true, {0}},
    {"v\xE2\x81\xA0ip", "v\xE2\x81\xA0ip", true, {0}},
    {"v\xEF\xBB\xBFip", "v\xEF\xBB\xBFip", true, {0}},
    {"v\xC2\xADip", "v\xC2\xADip", true, {0}},
    {"v\xC2\xA0ip", "v\xC2\xA0ip", true, {0}},
    {"v\xE1\x9A\x80ip", "v\xE1\x9A\x80ip", true, {0}},
    {"v\xE2\x80\x80ip", "v\xE2\x80\x80ip", true, {0}},
    {"v\xE2\x80\x85ip", "v\xE2\x80\x85ip", true, {0}},
    {"v\xE2\x80\x89ip", "v\xE2\x80\x89ip", true, {0}},
    {"v\xE2\x80\x8Aip", "v\xE2\x80\x8Aip", true, {0}},
    {"v\xE2\x80\xAFip", "v\xE2\x80\xAFip", true, {0}},
    {"v\xE2\x81\x9Fip", "v\xE2\x81\x9Fip", true, {0}},
    {"v\xE2\xA0\x80ip", "v\xE2\xA0\x80ip", true, {0}},
    {"v\xE3\x80\x80ip", "v\xE3\x80\x80ip", true, {0}},
    {"\xE2\x80\x8Bvip\xE2\x80\x8B", "vip", true, {0}},
    {"vip\xE2\x80\x8Bper", "vip", true, {0}},
    {"free\xE2\x80\x8B" "drinks", "free\xE2\x80\x8B" "drinks", true, {0}},
    {"free\xE2\x80\x89" "drinks", "free\xE2\x80\x89" "drinks", true, {0}},
    {"free\xE2\x80\xAF" "drinks", "free\xE2\x80\xAF" "drinks", true, {0}},
    {"free\xC2\xA0" "drinks", "free\xC2\xA0" "drinks", true, {0}},
    {"fr\xE2\x80\x8B" "ee\xE2\x80\x8B" "drinks", "fr\xE2\x80\x8B" "ee\xE2\x80\x8B" "drinks", true, {0}},
    {"free   drinks", "free   drinks", true, {0}},
    {"free\tdrinks", "free\tdrinks", true, {0}},
    {"free\ndrinks", "free\ndrinks", true, {0}},
    {"free\r\ndrinks", "free\r\ndrinks", true, {0}},
    {"free\n\ndrinks", NULL, false, {0}},
    {"freedrinks", NULL, false, {0}},
    {"v ip", NULL, false, {0}},
    {"\xD0\xB2\xE2\x80\x8B\xD0\xB8\xD0\xBF", "\xD0\xB2\xE2\x80\x8B\xD0\xB8\xD0\xBF", true, {0}},
    {"\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7vip", "vip", true, {0}},
    {"vi\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7p", NULL, false, {0}},
    {"\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7", NULL, false, {0}}};

static void text_rules_test_terms_spaces_and_unseen(ctest_t *test) {
    static const char *const list[] = {"vip", "free drinks", "\xD0\xB2\xD0\xB8\xD0\xBF"};
    text_rules_term_box box = {list, sizeof list / sizeof list[0]};
    text_rules_terms terms = {.context = &box, .get = text_rules_test_get_term, .count = box.count};
    text_rules_check_term_cases(test, &terms, TEXT_RULES_TERM_CASES,
                                sizeof TEXT_RULES_TERM_CASES / sizeof TEXT_RULES_TERM_CASES[0]);
}

static void text_rules_test_entry_no_next_line(ctest_t *test) {
    text_rules_answer answer;
    text_rules_scan_prices(text_rules_test_span("Entry: free\n15\n"), &answer);
    CHECK_EQ_U64(test, answer.allowed, 1u);
    text_rules_scan_prices(text_rules_test_span("Entry: 22:00\nEntry: 15\n"), &answer);
    CHECK_EQ_U64(test, answer.allowed, 0u);
    CHECK_EQ_U64(test, answer.match_offset, 13u);
    CHECK_EQ_U64(test, answer.match_len, 9u);
}

static void text_rules_test_invalid_utf8(ctest_t *test) {
    static const uint8_t bad[] = {'2', '0', ' ', 0x80};
    text_rules_answer answer;
    text_rules_scan_prices((text_rules_span){bad, sizeof bad}, &answer);
    CHECK_EQ_U64(test, answer.allowed, 0u);
    CHECK_EQ_U64(test, answer.reason, TEXT_RULES_REFUSE_INVALID_UTF8);
    CHECK_EQ_U64(test, answer.match_offset, 3u);
}

CTEST_SUITE("text_rules",
            {"prices_en", text_rules_test_prices_en},
            {"prices_bg", text_rules_test_prices_bg},
            {"prices_allowed", text_rules_test_prices_allowed},
            {"terms_spaces_and_unseen", text_rules_test_terms_spaces_and_unseen},
            {"entry_no_next_line", text_rules_test_entry_no_next_line},
            {"invalid_utf8", text_rules_test_invalid_utf8})
