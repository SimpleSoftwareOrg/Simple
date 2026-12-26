#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/billsum/billsum.h"
#include "lib/view/billsum/billsum_cases.h"

enum { NUMBERS = 16, WORD_BYTES = 16, RUNNERS = 6, LINE_NUMBERS = 4, CASES = 65 };

typedef struct case_numbers {
    uint32_t count;
    int64_t values[NUMBERS];
} case_numbers;

static case_numbers g_input;
static case_numbers g_wanted;
static case_numbers g_got;

typedef void (*case_runner)(const case_numbers *input, case_numbers *output);

typedef struct case_row {
    const char *word;
    case_runner run;
} case_row;

static void put(case_numbers *output, int64_t value) {
    if (output->count < NUMBERS) output->values[output->count] = value;
    output->count++;
}

static billsum_line line_at(const case_numbers *input, uint32_t first) {
    return (billsum_line){.price_cents = (int32_t)input->values[first], .pieces = (uint16_t)input->values[first + 1],
                          .percent_off = (uint8_t)input->values[first + 2], .reason = (uint8_t)input->values[first + 3]};
}

static void run_line(const case_numbers *input, case_numbers *output) {
    billsum_line line = line_at(input, 0);
    int64_t cents = 0;
    billsum_answer answer = billsum_line_cents(&line, &cents);
    put(output, answer);
    if (answer == BILLSUM_FINE) put(output, cents);
}

static void run_bill(const case_numbers *input, case_numbers *output) {
    billsum_total total = {0};
    billsum_answer answer = billsum_set_tip(&total, input->values[0]);
    for (uint32_t first = 1; first + LINE_NUMBERS <= input->count && answer == BILLSUM_FINE; first += LINE_NUMBERS) {
        billsum_line line = line_at(input, first);
        answer = billsum_add_line(&total, &line);
    }
    put(output, answer);
    if (answer != BILLSUM_FINE) return;
    put(output, total.listed_cents);
    put(output, total.discount_cents);
    put(output, total.turnover_cents);
    put(output, total.tip_cents);
    put(output, total.due_cents);
}

static void run_tips(const case_numbers *input, case_numbers *output) {
    uint8_t rates[BILLSUM_TIP_RATES] = {(uint8_t)input->values[1], (uint8_t)input->values[2], (uint8_t)input->values[3]};
    billsum_tips tips = {0};
    billsum_answer answer = billsum_suggest_tips(input->values[0], rates, &tips);
    put(output, answer);
    if (answer != BILLSUM_FINE) return;
    put(output, tips.count);
    for (uint32_t index = 0; index < tips.count; index++) put(output, tips.cents[index]);
}

static void run_change(const case_numbers *input, case_numbers *output) {
    int64_t change = 0;
    billsum_answer answer = billsum_change(input->values[0], input->values[1], &change);
    put(output, answer);
    if (answer == BILLSUM_FINE) put(output, change);
}

static void run_notes(const case_numbers *input, case_numbers *output) {
    billsum_notes notes = billsum_notes_above(input->values[0]);
    put(output, notes.count);
    for (uint32_t index = 0; index < notes.count; index++) put(output, notes.cents[index]);
}

static void run_share(const case_numbers *input, case_numbers *output) {
    int64_t cents = 0;
    billsum_answer answer = billsum_share(input->values[0], (uint32_t)input->values[1], (uint32_t)input->values[2], &cents);
    put(output, answer);
    if (answer == BILLSUM_FINE) put(output, cents);
}

static const case_row runners[RUNNERS] = {{"line", run_line},     {"bill", run_bill},   {"tips", run_tips},
                                          {"change", run_change}, {"notes", run_notes}, {"share", run_share}};

static const char *read_numbers(const char *text, case_numbers *numbers) {
    char *after = NULL;
    numbers->count = 0;
    while (*text != '\t' && *text != '\n' && *text != '\0') {
        put(numbers, strtoll(text, &after, 10));
        if (after == text) return NULL;
        text = after;
    }
    return *text == '\0' ? NULL : text + 1;
}

static bool same_numbers(const case_numbers *left, const case_numbers *right) {
    return left->count == right->count && left->count <= NUMBERS &&
           memcmp(left->values, right->values, left->count * sizeof left->values[0]) == 0;
}

static bool runs_right(const char *word) {
    for (uint32_t index = 0; index < RUNNERS; index++) {
        if (strcmp(word, runners[index].word) != 0) continue;
        g_got = (case_numbers){0};
        runners[index].run(&g_input, &g_got);
        return same_numbers(&g_got, &g_wanted);
    }
    return false;
}

static const char *run_case(const char *text, bool *right) {
    char word[WORD_BYTES] = {0};
    size_t length = strcspn(text, "\t");
    *right = false;
    if (length >= WORD_BYTES || text[length] == '\0') return NULL;
    memcpy(word, text, length);
    text = read_numbers(text + length + 1, &g_input);
    if (text == NULL) return NULL;
    text = read_numbers(text, &g_wanted);
    if (text != NULL) *right = runs_right(word);
    return text;
}

static void t_every_case_of_the_shared_table_holds(ctest_t *test) {
    const char *text = (const char *)billsum_cases;
    uint32_t cases = 0;
    while (text != NULL && *text != '\0') {
        const char *here = text;
        bool right = false;
        text = run_case(text, &right);
        if (!right) fprintf(stderr, "case %" PRIu32 " is wrong: %.40s\n", cases + 1, here);
        CHECK(test, right);
        cases++;
    }
    CHECK_EQ_U64(test, cases, CASES);
}

CTEST_SUITE("billsum_cases", {"every_case_of_the_shared_table_holds", t_every_case_of_the_shared_table_holds})
