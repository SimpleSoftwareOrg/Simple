#include <string.h>

#include "ctest/ctest.h"
#include "tools/landwatch/tests/landwatch_kit.h"

enum { LETTERS = 512, WHOLE = 0 };

typedef struct landwatch_broken {
    uint32_t number;
    const char *rest;
    landwatch_fault fault;
} landwatch_broken;

static char g_letters[LETTERS];
static landwatch g_watch;

static const char *letters(uint32_t count) {
    memset(g_letters, 'x', count);
    g_letters[count] = '\0';
    return g_letters;
}

static void refusal_is(ctest_t *test, landwatch_fault fault, uint32_t line) {
    landwatch_refusal refusal = landwatch_kit_read(&g_watch);
    CHECK_EQ_U64(test, refusal.fault, fault);
    CHECK_EQ_U64(test, refusal.line, line);
}

static void put_broken(landwatch_kit_file file, const landwatch_broken *broken) {
    if (broken->number != WHOLE) landwatch_kit_tree(file, broken->number);
    landwatch_kit_put(file, core_str_from_cstr(broken->rest));
}

static void answers_refused(ctest_t *test, const landwatch_broken *broken, uint32_t count) {
    for (uint32_t index = 0; index < count * 2u; index++) {
        landwatch_kit_file file = index % 2u == 0 ? LANDWATCH_KIT_OURS : LANDWATCH_KIT_THEIRS;
        landwatch_kit_begin();
        landwatch_kit_greens(file, 1, 1);
        put_broken(file, &broken[index / 2u]);
        refusal_is(test, broken[index / 2u].fault, 2);
    }
}

static void t_each_broken_line_is_named(ctest_t *test) {
    static const landwatch_broken broken[] = {
        {WHOLE, "\n", LANDWATCH_BAD_FIELDS},
        {2, "\tgreen\t60\n", LANDWATCH_BAD_FIELDS},
        {2, "\tgreen\t60\t-\t-\n", LANDWATCH_BAD_FIELDS},
        {WHOLE, "0000000000000000000000000000000000000002\tgreen\t60\t-\n", LANDWATCH_BAD_TREE},
        {WHOLE, "git:000000000000000000000000000000000000002\tgreen\t60\t-\n", LANDWATCH_BAD_TREE},
        {WHOLE, "git:00000000000000000000000000000000000000002\tgreen\t60\t-\n", LANDWATCH_BAD_TREE},
        {WHOLE, "git:000000000000000000000000000000000000000A\tgreen\t60\t-\n", LANDWATCH_BAD_TREE},
        {WHOLE, "git:000000000000000000000000000000000000000g\tgreen\t60\t-\n", LANDWATCH_BAD_TREE},
        {2, "\tGreen\t60\t-\n", LANDWATCH_BAD_WORD},
        {2, "\tcancelled\t60\t-\n", LANDWATCH_BAD_WORD},
        {2, "\tgreen\t060\t-\n", LANDWATCH_BAD_SECONDS},
        {2, "\tgreen\t\t-\n", LANDWATCH_BAD_SECONDS},
        {2, "\tgreen\t6.5\t-\n", LANDWATCH_BAD_SECONDS},
        {2, "\tgreen\t+6\t-\n", LANDWATCH_BAD_SECONDS},
        {2, "\tgreen\t4294967296\t-\n", LANDWATCH_BAD_SECONDS},
        {2, "\tgreen\t60\t-", LANDWATCH_CUT},
        {WHOLE, "x", LANDWATCH_CUT},
    };
    answers_refused(test, broken, sizeof broken / sizeof broken[0]);
}

static void t_a_check_that_does_not_fit_is_named(ctest_t *test) {
    static const landwatch_broken broken[] = {
        {2, "\tred\t60\t-\n", LANDWATCH_BAD_CHECK},      {2, "\tred\t60\t\n", LANDWATCH_BAD_CHECK},
        {2, "\tgreen\t60\tone\n", LANDWATCH_BAD_CHECK},  {2, "\tnone\t60\tone\n", LANDWATCH_BAD_CHECK},
        {2, "\tgreen\t60\t-\r\n", LANDWATCH_BAD_CHECK},  {2, "\tred\t60\tone\r\n", LANDWATCH_BAD_CHECK},
        {2, "\tred\t60\tone\x7f\n", LANDWATCH_BAD_CHECK},
    };
    answers_refused(test, broken, sizeof broken / sizeof broken[0]);
    landwatch_kit_begin();
    landwatch_kit_greens(LANDWATCH_KIT_OURS, 1, 1);
    landwatch_kit_line(LANDWATCH_KIT_OURS, &(landwatch_kit_told){2, "red", 60, letters(LANDWATCH_CHECK_MOST + 1)});
    refusal_is(test, LANDWATCH_BAD_CHECK, 2);
}

static void t_a_tree_stands_only_once_in_a_file(ctest_t *test) {
    static const landwatch_broken broken[] = {
        {1, "\tgreen\t60\t-\n", LANDWATCH_TWICE},
        {1, "\tred\t60\tlint\n", LANDWATCH_TWICE},
        {1, "\tnone\t0\t-\n", LANDWATCH_TWICE},
    };
    answers_refused(test, broken, sizeof broken / sizeof broken[0]);
    landwatch_kit_begin();
    landwatch_kit_line(LANDWATCH_KIT_THEIRS, &(landwatch_kit_told){1, "none", 0, "-"});
    landwatch_kit_greens(LANDWATCH_KIT_THEIRS, 1, 1);
    refusal_is(test, LANDWATCH_TWICE, 2);
}

static void t_the_largest_good_values_are_read(ctest_t *test) {
    const landwatch_answer *answer = &g_watch.rows[0].answers[LANDWATCH_HERE];
    landwatch_kit_begin();
    refusal_is(test, LANDWATCH_GOOD, 0);
    CHECK_EQ_U64(test, g_watch.count, 0);
    landwatch_kit_line(LANDWATCH_KIT_OURS, &(landwatch_kit_told){1, "red", UINT32_MAX, letters(LANDWATCH_CHECK_MOST)});
    refusal_is(test, LANDWATCH_GOOD, 0);
    CHECK_EQ_U64(test, answer->said, LANDWATCH_RED);
    CHECK_EQ_U64(test, answer->seconds, UINT32_MAX);
    CHECK_EQ_U64(test, answer->check.len, LANDWATCH_CHECK_MOST);
    landwatch_kit_begin();
    landwatch_kit_line(LANDWATCH_KIT_OURS, &(landwatch_kit_told){1, "red", 60, "\xc3\xa4"});
    refusal_is(test, LANDWATCH_GOOD, 0);
}

static void reason_for_the_second(const char *sentence) {
    landwatch_kit_begin();
    landwatch_kit_greens(LANDWATCH_KIT_OURS, 1, 2);
    landwatch_kit_line(LANDWATCH_KIT_THEIRS, &(landwatch_kit_told){1, "red", 60, "lint"});
    landwatch_kit_line(LANDWATCH_KIT_THEIRS, &(landwatch_kit_told){2, "red", 60, "lint"});
    landwatch_kit_reason(1, "unsteady", "It was looked at.");
    if (sentence != NULL) landwatch_kit_reason(2, "their machine", sentence);
}

static void t_an_unknown_word_of_explanation_is_named(ctest_t *test) {
    static const landwatch_broken broken[] = {
        {2, "\tflaky\tIt was looked at.\n", LANDWATCH_BAD_WORD},   {2, "\tUnsteady\tIt was looked at.\n", LANDWATCH_BAD_WORD},
        {1, "\tour fault\tIt was looked at.\n", LANDWATCH_TWICE},  {1, "\tunsteady\tIt was looked at.\n", LANDWATCH_TWICE},
        {2, "\tunsteady\n", LANDWATCH_BAD_FIELDS},                 {2, "\tunsteady\tone\ttwo\n", LANDWATCH_BAD_FIELDS},
        {2, "\tunsteady\t\n", LANDWATCH_BAD_SENTENCE},             {WHOLE, "x\tunsteady\tone\n", LANDWATCH_BAD_TREE},
        {2, "\tunsteady\tIt was looked at.", LANDWATCH_CUT},
    };
    for (uint32_t index = 0; index < sizeof broken / sizeof broken[0]; index++) {
        reason_for_the_second(NULL);
        put_broken(LANDWATCH_KIT_REASONS, &broken[index]);
        refusal_is(test, broken[index].fault, 2);
    }
    reason_for_the_second(letters(LANDWATCH_SENTENCE_MOST + 1));
    refusal_is(test, LANDWATCH_BAD_SENTENCE, 2);
    reason_for_the_second(letters(LANDWATCH_SENTENCE_MOST));
    refusal_is(test, LANDWATCH_GOOD, 0);
    reason_for_the_second("\xc3\xa4");
    refusal_is(test, LANDWATCH_GOOD, 0);
    CHECK_EQ_U64(test, g_watch.rows[1].reason, LANDWATCH_THEIR_MACHINE);
}

static void t_the_8193rd_tree_is_too_many(ctest_t *test) {
    landwatch_kit_begin();
    landwatch_kit_greens(LANDWATCH_KIT_OURS, 1, LANDWATCH_TREES);
    landwatch_kit_greens(LANDWATCH_KIT_THEIRS, 1, LANDWATCH_TREES);
    refusal_is(test, LANDWATCH_GOOD, 0);
    CHECK_EQ_U64(test, landwatch_add_up(&g_watch).compared, LANDWATCH_TREES);
    landwatch_kit_greens(LANDWATCH_KIT_THEIRS, LANDWATCH_TREES + 1, LANDWATCH_TREES + 1);
    refusal_is(test, LANDWATCH_TOO_MANY, LANDWATCH_TREES + 1);
    landwatch_kit_begin();
    landwatch_kit_greens(LANDWATCH_KIT_OURS, 1, LANDWATCH_TREES + 1);
    refusal_is(test, LANDWATCH_TOO_MANY, LANDWATCH_TREES + 1);
}

static void t_each_fault_has_its_words(ctest_t *test) {
    CHECK_EQ_STR(test, landwatch_fault_text(LANDWATCH_CUT), "the last line is cut off");
    CHECK_EQ_STR(test, landwatch_fault_text(LANDWATCH_TWICE), "this tree has a line already");
    for (uint32_t number = 0; number <= LANDWATCH_TOO_MANY; number++) CHECK(test, strcmp(landwatch_fault_text(number), "unknown fault") != 0);
    CHECK_EQ_STR(test, landwatch_fault_text(LANDWATCH_TOO_MANY + 1), "unknown fault");
}

CTEST_SUITE("landwatch_read",
            {"each_broken_line_is_named", t_each_broken_line_is_named},
            {"a_check_that_does_not_fit_is_named", t_a_check_that_does_not_fit_is_named},
            {"a_tree_stands_only_once_in_a_file", t_a_tree_stands_only_once_in_a_file},
            {"the_largest_good_values_are_read", t_the_largest_good_values_are_read},
            {"an_unknown_word_of_explanation_is_named", t_an_unknown_word_of_explanation_is_named},
            {"the_8193rd_tree_is_too_many", t_the_8193rd_tree_is_too_many},
            {"each_fault_has_its_words", t_each_fault_has_its_words})
