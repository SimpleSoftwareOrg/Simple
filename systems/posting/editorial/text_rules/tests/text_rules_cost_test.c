#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

enum {
    TEXT_RULES_COST_BYTES = 8192,
    TEXT_RULES_COST_HALF = 4096,
    TEXT_RULES_COST_TERMS = 128,
    TEXT_RULES_COST_TERM_LEN = 6
};

typedef struct text_rules_cost_table {
    char words[TEXT_RULES_COST_TERMS][TEXT_RULES_COST_TERM_LEN + 1];
} text_rules_cost_table;

static uint8_t text_rules_cost_buf[TEXT_RULES_COST_BYTES];
static text_rules_cost_table text_rules_cost_terms_data;

static bool text_rules_cost_get_term(const void *context, size_t slot, text_rules_span *out) {
    const text_rules_cost_table *table = context;
    if (table == NULL || slot >= TEXT_RULES_COST_TERMS) {
        return false;
    }
    out->bytes = (const uint8_t *)table->words[slot];
    out->length = TEXT_RULES_COST_TERM_LEN;
    return true;
}

static void text_rules_cost_fill_same_letter(void) {
    for (size_t idx = 0; idx < TEXT_RULES_COST_TERMS; idx++) {
        text_rules_cost_terms_data.words[idx][0] = 'a';
        text_rules_cost_terms_data.words[idx][1] = 'b';
        text_rules_cost_terms_data.words[idx][2] = (char)('0' + (idx / 100u));
        text_rules_cost_terms_data.words[idx][3] = (char)('0' + ((idx / 10u) % 10u));
        text_rules_cost_terms_data.words[idx][4] = (char)('0' + (idx % 10u));
        text_rules_cost_terms_data.words[idx][5] = 'z';
        text_rules_cost_terms_data.words[idx][6] = '\0';
    }
}

static void text_rules_cost_fill_pattern(const char *pattern) {
    size_t pat_len = strlen(pattern);
    for (size_t pos = 0; pos < TEXT_RULES_COST_BYTES; pos++) {
        text_rules_cost_buf[pos] = (uint8_t)pattern[pos % pat_len];
    }
}

static void text_rules_cost_fill_unseen(void) {
    size_t pos = 0;
    while (pos + 3u <= TEXT_RULES_COST_BYTES) {
        text_rules_cost_buf[pos] = 0xE2u;
        text_rules_cost_buf[pos + 1u] = 0x80u;
        text_rules_cost_buf[pos + 2u] = 0x8Bu;
        pos += 3u;
    }
    while (pos < TEXT_RULES_COST_BYTES) {
        text_rules_cost_buf[pos] = ' ';
        pos += 1u;
    }
}

typedef struct text_rules_cost_case {
    const char *pattern;
    uint64_t limit;
} text_rules_cost_case;

static void text_rules_cost_check_one(ctest_t *test, const text_rules_cost_case *item) {
    text_rules_answer answer;
    if (item->pattern == NULL) {
        text_rules_cost_fill_unseen();
    } else {
        text_rules_cost_fill_pattern(item->pattern);
    }
    text_rules_scan_prices((text_rules_span){text_rules_cost_buf, TEXT_RULES_COST_BYTES}, &answer);
    CHECK(test, answer.allowed == 1u && answer.steps < item->limit);
}

static void text_rules_cost_check_entry_hours(ctest_t *test) {
    static const char prefix[] = "Entry: ";
    static const char chunk[] = "22 h ";
    size_t prefix_len = sizeof prefix - 1u;
    size_t chunk_len = sizeof chunk - 1u;
    text_rules_answer answer;
    memcpy(text_rules_cost_buf, prefix, prefix_len);
    for (size_t pos = prefix_len; pos < TEXT_RULES_COST_BYTES; pos++) {
        text_rules_cost_buf[pos] = (uint8_t)chunk[(pos - prefix_len) % chunk_len];
    }
    text_rules_scan_prices((text_rules_span){text_rules_cost_buf, TEXT_RULES_COST_BYTES}, &answer);
    CHECK(test, answer.allowed == 1u && answer.steps < 120000u);
}

static void text_rules_test_cost_prices(ctest_t *test) {
    static const text_rules_cost_case cases[] = {
        {"1", 60000u},
        {" ", 60000u},
        {NULL, 60000u},
        {"Entry:\n", 120000u},
        {"1-", 120000u},
        {"1.-", 120000u},
        {"1 200 300 400 ", 120000u}};
    for (size_t idx = 0; idx < sizeof cases / sizeof cases[0]; idx++) {
        text_rules_cost_check_one(test, &cases[idx]);
    }
    text_rules_cost_check_entry_hours(test);
}

static void text_rules_cost_fill_unseen_half_boundary(void) {
    text_rules_cost_fill_unseen();
    text_rules_cost_buf[0] = 'a';
    text_rules_cost_buf[1] = ' ';
    text_rules_cost_buf[2] = ' ';
    text_rules_cost_buf[TEXT_RULES_COST_HALF - 1u] = ' ';
    text_rules_cost_buf[TEXT_RULES_COST_HALF] = ' ';
    text_rules_cost_buf[TEXT_RULES_COST_HALF + 1u] = ' ';
}

static void text_rules_test_cost_terms_same_letter(ctest_t *test) {
    text_rules_terms terms = {
        .context = &text_rules_cost_terms_data,
        .get = text_rules_cost_get_term,
        .count = TEXT_RULES_COST_TERMS};
    text_rules_answer half_ans;
    text_rules_answer full_ans;
    text_rules_cost_fill_same_letter();
    text_rules_cost_fill_pattern("a");
    text_rules_scan_terms(&terms, (text_rules_span){text_rules_cost_buf, TEXT_RULES_COST_BYTES}, &full_ans);
    CHECK(test, full_ans.allowed == 1u && full_ans.steps < 60000u);
    text_rules_cost_fill_unseen_half_boundary();
    text_rules_scan_terms(&terms, (text_rules_span){text_rules_cost_buf, TEXT_RULES_COST_HALF}, &half_ans);
    text_rules_scan_terms(&terms, (text_rules_span){text_rules_cost_buf, TEXT_RULES_COST_BYTES}, &full_ans);
    CHECK(test, full_ans.allowed == 1u && full_ans.steps < 40000u);
    CHECK(test, full_ans.steps <= half_ans.steps * 3u);
    text_rules_cost_fill_pattern("a x ");
    text_rules_scan_terms(&terms, (text_rules_span){text_rules_cost_buf, TEXT_RULES_COST_HALF}, &half_ans);
    text_rules_scan_terms(&terms, (text_rules_span){text_rules_cost_buf, TEXT_RULES_COST_BYTES}, &full_ans);
    CHECK(test, full_ans.allowed == 1u);
    CHECK(test, full_ans.steps <= half_ans.steps * 3u);
}

CTEST_SUITE("text_rules_cost",
            {"prices_linear", text_rules_test_cost_prices},
            {"terms_same_letter_linear", text_rules_test_cost_terms_same_letter})
