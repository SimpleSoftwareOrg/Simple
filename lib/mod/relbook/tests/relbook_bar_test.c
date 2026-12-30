#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/relbook/tests/relbook_story.h"

enum { PRESS = 5000000, SHADOWS = RELBOOK_BARRED + 1 };

static bool order_by(uint64_t release, uint8_t what, uint64_t number) {
    relbook_story story = relbook_story_of(release, relbook_story_usual);
    story.after = 3;
    story.approval_what = what;
    story.approval = number;
    return relbook_story_order(&story);
}

static bool barred_by(uint64_t release, uint8_t what, uint64_t number) {
    return order_by(release, what, number) && relbook_story_row(release) == NULL &&
           relbook_story_reason(release) == RELEASE_WAS_STOPPED;
}

static bool lifted_by(uint64_t release, uint8_t what, uint64_t number) {
    return order_by(release, what, number) && relbook_story_row(release) != NULL;
}

static void t_a_question_after_the_stop_lifts_the_bar_of_a_press(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, order_by(1, RELEASE_PRESS, PRESS));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, barred_by(2, RELEASE_PRESS, PRESS));
    CHECK(test, barred_by(3, RELEASE_NO_YES, 0));
    CHECK(test, lifted_by(4, RELEASE_QUESTION, 813));
}

static void t_an_act_from_before_the_stop_lifts_no_bar_of_a_question(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, order_by(1, RELEASE_QUESTION, 812));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, order_by(2, RELEASE_ACT, 900));
    CHECK(test, relbook_story_row(2) != NULL);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_WAS_STOPPED);
    CHECK(test, barred_by(3, RELEASE_ACT, 900));
    CHECK(test, barred_by(4, RELEASE_QUESTION, 812));
    CHECK(test, lifted_by(5, RELEASE_ACT, 901));
}

static void t_a_yes_for_a_step_is_from_before_the_stop_too(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_ACT));
    CHECK(test, relbook_story_yes(1, 3, 70, RELEASE_ACT));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, barred_by(2, RELEASE_ACT, 50));
    CHECK(test, barred_by(3, RELEASE_ACT, 70));
    CHECK(test, lifted_by(4, RELEASE_ACT, 71));
}

static bool stop_by(uint8_t what, uint64_t number) {
    release_stop_asked stop = {.release = 1, .project = RELBOOK_STORY_PROJECT, .question = number, .person = RELBOOK_STORY_BEN,
                               .from_whom = RELEASE_FROM_PERSON, .why = RELEASE_STOP, .question_what = what};
    return relbook_bench_step(RELBOOK_BENCH_STOP_ASKED, &stop, sizeof stop);
}

static void t_the_question_of_the_stop_brings_nothing_back(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, order_by(1, RELEASE_QUESTION, 812));
    CHECK(test, stop_by(RELEASE_QUESTION, 950));
    CHECK(test, barred_by(2, RELEASE_QUESTION, 950));
    CHECK(test, lifted_by(3, RELEASE_QUESTION, 951));
}

static void t_a_lower_number_seen_later_lowers_no_bar(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, order_by(1, RELEASE_QUESTION, 812));
    CHECK(test, stop_by(RELEASE_QUESTION, 5));
    CHECK(test, barred_by(2, RELEASE_QUESTION, 812));
    CHECK(test, lifted_by(3, RELEASE_QUESTION, 813));
}

static void t_the_press_of_the_stop_counts_as_a_press(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, order_by(1, RELEASE_QUESTION, 812));
    CHECK(test, stop_by(RELEASE_PRESS, PRESS));
    CHECK(test, barred_by(2, RELEASE_PRESS, PRESS));
    CHECK(test, barred_by(3, RELEASE_QUESTION, 812));
    CHECK(test, lifted_by(4, RELEASE_QUESTION, 813));
}

static bool stop_more_than_the_list_holds(void) {
    for (uint64_t release = 1; release <= SHADOWS; release++) {
        relbook_story story = relbook_story_of(release, relbook_story_usual);
        story.approval_what = release == 1u ? RELEASE_ACT : RELEASE_QUESTION;
        if (!relbook_story_order(&story) || !relbook_story_stop(release, RELEASE_STOP)) return false;
    }
    return relbook_bench_book()->forgotten != 0u;
}

static void t_a_forgotten_bar_keeps_its_kind(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, stop_more_than_the_list_holds());
    CHECK(test, barred_by(SHADOWS + 1, RELEASE_ACT, 101));
    CHECK(test, lifted_by(SHADOWS + 2, RELEASE_ACT, 102));
    CHECK(test, relbook_bench_refolds());
}

static void t_a_number_without_a_kind_is_refused(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, order_by(1, RELEASE_NO_YES, 5));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_REFUSED);
    CHECK_EQ_U64(test, relbook_story_reason(1), RELEASE_YES_OF_NO_KIND);
    CHECK(test, lifted_by(2, RELEASE_NO_YES, 0));
}

static void t_a_stored_kind_that_nobody_knows_lifts_nothing(ctest_t *test) {
    const relbook_book *book = relbook_bench_book();
    CHECK(test, relbook_bench_open());
    CHECK(test, order_by(1, RELEASE_QUESTION, 5));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, relbook_barred(book, book->bars[0].digest, RELEASE_PRESS + 1, 900));
    CHECK(test, !relbook_barred(book, book->bars[0].digest, RELEASE_PRESS, 900));
}

static void t_a_yes_in_a_refused_order_is_from_before_the_stop(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, order_by(1, RELEASE_QUESTION, 5));
    CHECK(test, order_by(7, RELEASE_ACT, 70));
    CHECK(test, relbook_story_said(7, RELEASE_REFUSED, RELEASE_NUMBER_JUMPS));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, barred_by(2, RELEASE_ACT, 70));
    CHECK(test, lifted_by(3, RELEASE_ACT, 71));
}

CTEST_SUITE("relbook_bar",
            {"a_question_after_the_stop_lifts_the_bar_of_a_press", t_a_question_after_the_stop_lifts_the_bar_of_a_press},
            {"an_act_from_before_the_stop_lifts_no_bar_of_a_question", t_an_act_from_before_the_stop_lifts_no_bar_of_a_question},
            {"a_yes_for_a_step_is_from_before_the_stop_too", t_a_yes_for_a_step_is_from_before_the_stop_too},
            {"the_question_of_the_stop_brings_nothing_back", t_the_question_of_the_stop_brings_nothing_back},
            {"a_lower_number_seen_later_lowers_no_bar", t_a_lower_number_seen_later_lowers_no_bar},
            {"the_press_of_the_stop_counts_as_a_press", t_the_press_of_the_stop_counts_as_a_press},
            {"a_forgotten_bar_keeps_its_kind", t_a_forgotten_bar_keeps_its_kind},
            {"a_number_without_a_kind_is_refused", t_a_number_without_a_kind_is_refused},
            {"a_stored_kind_that_nobody_knows_lifts_nothing", t_a_stored_kind_that_nobody_knows_lifts_nothing},
            {"a_yes_in_a_refused_order_is_from_before_the_stop", t_a_yes_in_a_refused_order_is_from_before_the_stop})
