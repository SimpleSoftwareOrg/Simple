#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/emptyrule/emptyrule.h"
#include "lib/ds/emptyrule/tests/emptyrule_kit.h"

enum { HOUR = EMPTYRULE_KIT_HOUR_MS };

static const emptyrule_need g_enough[] = {{true, 100000}};
static const emptyrule_need g_more[] = {{true, 100001}};
static const emptyrule_need g_large[] = {{true, 400000}};

static emptyrule_question question_of(char name) {
    emptyrule_question question = emptyrule_kit_question(g_large, 1);
    if (name == 'e') question.needs = g_enough;
    if (name == 'f') question.needs = g_more;
    if (name == 'm') question.limit.late_end.known = false;
    if (name == 'c') question.limit.stale = true;
    return question;
}

static char large_name(emptyrule_verdict verdict) {
    if (verdict == EMPTYRULE_CANNOT_TELL) return 'c';
    if (verdict == EMPTYRULE_MAY_BE_EMPTY) return 'm';
    return verdict == EMPTYRULE_WILL_BE_EMPTY ? 'w' : '?';
}

static char name_of(const emptyrule_answer *answer) {
    if (answer->needed_ppm == 400000) return large_name(answer->verdict);
    if (answer->needed_ppm == 0 && answer->verdict == EMPTYRULE_CANNOT_TELL) return '0';
    if (answer->verdict != EMPTYRULE_ENOUGH) return '?';
    return answer->needed_ppm == 100000 ? 'e' : 'f';
}

static void check_looks(ctest_t *test, const char *looks, const char *shown) {
    emptyrule_state state = {0};
    for (uint32_t index = 0; looks[index] != '\0' && shown[index] != '\0'; index++) {
        emptyrule_question question = question_of(looks[index]);
        emptyrule_answer answer = emptyrule_look(&state, &question);
        CHECK_EQ_I64(test, name_of(&answer), shown[index]);
    }
}

static void t_a_change_counts_after_two_looks_in_a_row(ctest_t *test) {
    check_looks(test, "ee", "0e");
    check_looks(test, "eeww", "0eew");
    check_looks(test, "wwee", "0wwe");
    check_looks(test, "wwmm", "0wwm");
    check_looks(test, "mmww", "0mmw");
}

static void t_two_looks_with_another_one_between_do_not_count(ctest_t *test) {
    check_looks(test, "eeweweww", "0eeeeeew");
    check_looks(test, "eemww", "0eeew");
}

static void t_new_figures_of_the_same_answer_are_shown_at_once(ctest_t *test) {
    check_looks(test, "eef", "0ef");
    check_looks(test, "eewf", "0eef");
}

static void t_doubt_takes_enough_back_at_once(ctest_t *test) {
    check_looks(test, "eec", "0ec");
    check_looks(test, "eecee", "0ecce");
}

static void t_a_warning_survives_one_look_that_cannot_tell(ctest_t *test) {
    check_looks(test, "wwcwcc", "0wwwwc");
    check_looks(test, "mmcmcc", "0mmmmc");
}

static void t_a_first_look_that_cannot_tell_is_shown(ctest_t *test) {
    check_looks(test, "cww", "ccw");
}

static void t_the_answer_before_stays_whole(ctest_t *test) {
    emptyrule_state state = {0};
    emptyrule_question warning = question_of('w');
    emptyrule_question enough = question_of('e');
    emptyrule_answer shown;
    enough.limit.reset = emptyrule_kit_after(11 * HOUR);
    (void)emptyrule_look(&state, &warning);
    (void)emptyrule_look(&state, &warning);
    shown = emptyrule_look(&state, &enough);
    CHECK_EQ_U64(test, shown.verdict, EMPTYRULE_WILL_BE_EMPTY);
    CHECK_EQ_U64(test, shown.fits_ppm, 300000);
    CHECK_EQ_I64(test, shown.early_end.at_ms, warning.limit.early_end.at_ms);
    CHECK_EQ_I64(test, shown.reset.at_ms, warning.limit.reset.at_ms);
    shown = emptyrule_look(&state, &enough);
    CHECK_EQ_U64(test, shown.verdict, EMPTYRULE_ENOUGH);
    CHECK_EQ_U64(test, shown.fits_ppm, 100000);
    CHECK(test, !shown.early_end.known);
    CHECK_EQ_I64(test, shown.reset.at_ms, enough.limit.reset.at_ms);
}

CTEST_SUITE("emptyrule_look",
            {"a_change_counts_after_two_looks_in_a_row", t_a_change_counts_after_two_looks_in_a_row},
            {"two_looks_with_another_one_between_do_not_count", t_two_looks_with_another_one_between_do_not_count},
            {"new_figures_of_the_same_answer_are_shown_at_once", t_new_figures_of_the_same_answer_are_shown_at_once},
            {"doubt_takes_enough_back_at_once", t_doubt_takes_enough_back_at_once},
            {"a_warning_survives_one_look_that_cannot_tell", t_a_warning_survives_one_look_that_cannot_tell},
            {"a_first_look_that_cannot_tell_is_shown", t_a_first_look_that_cannot_tell_is_shown},
            {"the_answer_before_stays_whole", t_the_answer_before_stays_whole})
