#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/relclass/relclass.h"
#include "lib/ds/relclass/tests/relclass_kit.h"

enum { LETTERS = 5, BITS = 16384, MIXES = 3888, WAYS = 9, CHOICES = 3, RESULTS = 4, STATES = 3, MARKS = 6, LOW_FOUR = 15 };

typedef struct tally {
    uint32_t letters[LETTERS];
} tally;

typedef struct place {
    void *start;
    size_t bytes;
} place;

static relclass_kit g_kit;

static const place g_places[WAYS] = {
    {&g_kit.facts.before, sizeof g_kit.facts.before},     {&g_kit.facts.after, sizeof g_kit.facts.after},
    {&g_kit.facts.folders, sizeof g_kit.facts.folders},   {&g_kit.folders[1], sizeof g_kit.folders[1]},
    {&g_kit.facts.handlers, sizeof g_kit.facts.handlers}, {&g_kit.handlers[1], sizeof g_kit.handlers[1]},
    {&g_kit.facts.kinds, sizeof g_kit.facts.kinds},       {&g_kit.facts.result, sizeof g_kit.facts.result},
    {&g_kit.facts.state, sizeof g_kit.facts.state},
};

static bool bit(uint32_t bits, uint32_t number) {
    return (bits >> number & 1) != 0;
}

static relclass_letter letter_now(void) {
    return relclass_judge(&g_kit.facts).letter;
}

static relclass_handler handler_of(uint32_t bits) {
    if (bit(bits, 7)) return (relclass_handler){0, 0, true};
    return (relclass_handler){9, bit(bits, 8) ? 8 : 9, true};
}

static void fill_bits(uint32_t mark, uint32_t bits) {
    uint32_t others = bits >> 1 & LOW_FOUR;
    uint32_t below = others & (mark - 1);
    relclass_kit_fill(&g_kit);
    if (bit(bits, 0)) g_kit.facts.after = g_kit.facts.before;
    g_kit.folders[0].marks = below | (others - below) << 1;
    g_kit.folders[1].marks = mark;
    g_kit.facts.folders.known = !bit(bits, 5);
    g_kit.facts.handlers.known = !bit(bits, 6);
    g_kit.handlers[1] = handler_of(bits);
    g_kit.facts.kinds = (relclass_kinds){bits >> 10 & 1, bits >> 11 & 1, !bit(bits, 9)};
    if (bit(bits, 12)) g_kit.facts.result = RELCLASS_RESULT_MAY_NOT_GO;
    if (bit(bits, 13)) g_kit.facts.state = RELCLASS_STATE_PROVEN;
}

static uint32_t digit(uint32_t *rest, uint32_t choices) {
    uint32_t chosen = *rest % choices;
    *rest /= choices;
    return chosen;
}

static uint32_t fill_mix(uint32_t number) {
    static const uint32_t marks[MARKS] = {0, RELCLASS_SIGN_IN, RELCLASS_RIGHTS, RELCLASS_PAYMENT, RELCLASS_OUTSIDE, RELCLASS_FOREIGN};
    static const relclass_handler handlers[CHOICES] = {{0, 0, true}, {9, 9, true}, {9, 8, true}};
    static const relclass_kinds kinds[CHOICES] = {{0, 0, true}, {1, 0, true}, {1, 1, true}};
    uint32_t rest = number;
    relclass_kit_fill(&g_kit);
    if (digit(&rest, 2) == 1) g_kit.facts.after = g_kit.facts.before;
    g_kit.folders[1].marks = marks[digit(&rest, MARKS)];
    g_kit.handlers[0] = handlers[digit(&rest, CHOICES)];
    g_kit.handlers[1] = handlers[digit(&rest, CHOICES)];
    g_kit.facts.kinds = kinds[digit(&rest, CHOICES)];
    g_kit.facts.result = (relclass_result)(RELCLASS_RESULT_MAY_GO + digit(&rest, RESULTS));
    g_kit.facts.state = (relclass_state)(RELCLASS_STATE_NO_SWITCH + digit(&rest, STATES));
    return g_kit.folders[1].marks;
}

static tally tally_of_bits(uint32_t mark) {
    tally counted = {.letters = {0}};
    for (uint32_t bits = 0; bits < BITS; bits++) {
        fill_bits(mark, bits);
        counted.letters[letter_now()]++;
    }
    return counted;
}

static tally tally_of_mixes(uint32_t marks) {
    tally counted = {.letters = {0}};
    for (uint32_t number = 0; number < MIXES; number++) {
        if ((fill_mix(number) & marks) != 0) counted.letters[letter_now()]++;
    }
    return counted;
}

static void t_a_payment_folder_is_never_a(ctest_t *test) {
    for (uint32_t mark = RELCLASS_SIGN_IN; mark <= RELCLASS_FOREIGN; mark *= 2) {
        tally counted = tally_of_bits(mark);
        uint32_t milder = mark < RELCLASS_OUTSIDE ? 0 : 640;
        CHECK_EQ_U64(test, counted.letters[RELCLASS_A], 0);
        CHECK_EQ_U64(test, counted.letters[RELCLASS_B], 0);
        CHECK_EQ_U64(test, counted.letters[RELCLASS_C], milder);
        CHECK_EQ_U64(test, counted.letters[RELCLASS_D], BITS - milder);
    }
}

static void t_a_mark_is_never_outweighed(ctest_t *test) {
    tally hard = tally_of_mixes(RELCLASS_SIGN_IN | RELCLASS_RIGHTS | RELCLASS_PAYMENT);
    tally mild = tally_of_mixes(RELCLASS_OUTSIDE | RELCLASS_FOREIGN);
    CHECK_EQ_U64(test, hard.letters[RELCLASS_D], MIXES / 2);
    CHECK_EQ_U64(test, mild.letters[RELCLASS_A] + mild.letters[RELCLASS_B], 0);
    CHECK_EQ_U64(test, mild.letters[RELCLASS_C] + mild.letters[RELCLASS_D], MIXES / 3);
}

static uint32_t better_without_a_place(uint32_t number, relclass_letter letter) {
    uint32_t better = 0;
    for (uint32_t way = 0; way < WAYS; way++) {
        fill_mix(number);
        memset(g_places[way].start, 0, g_places[way].bytes);
        better += letter_now() < letter ? 1u : 0u;
    }
    return better;
}

static uint32_t better_without_a_row(uint32_t number, relclass_letter letter) {
    uint32_t better = 0;
    fill_mix(number);
    g_kit.facts.folders.count = 1;
    better += letter_now() < letter ? 1u : 0u;
    fill_mix(number);
    g_kit.facts.handlers.count = 1;
    better += letter_now() < letter ? 1u : 0u;
    return better;
}

static void t_a_missing_fact_never_helps(ctest_t *test) {
    tally counted = {.letters = {0}};
    uint32_t better = 0;
    for (uint32_t number = 0; number < MIXES; number++) {
        fill_mix(number);
        relclass_letter letter = letter_now();
        counted.letters[letter]++;
        better += better_without_a_place(number, letter);
        better += better_without_a_row(number, letter);
    }
    CHECK_EQ_U64(test, better, 0);
    for (uint32_t letter = RELCLASS_A; letter <= RELCLASS_D; letter++) CHECK(test, counted.letters[letter] > 0);
}

CTEST_SUITE("relclass_all",
            {"a_payment_folder_is_never_a", t_a_payment_folder_is_never_a},
            {"a_mark_is_never_outweighed", t_a_mark_is_never_outweighed},
            {"a_missing_fact_never_helps", t_a_missing_fact_never_helps})
