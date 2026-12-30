#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/relbook/tests/relbook_story.h"

enum { ASKER = RELBOOK_STORY_ASKER, DAY = RELBOOK_STORY_DAY, DAYS_OF_A_YEAR = 366 };

static const char waits_at_one[] =
    "relplan 1\nstep shadow answers 200\nstep person wait 1h\nstep share 10% wait 1h\nstep share 50% wait 1h\nstep all\nend\n";
static const char two_shares[] =
    "relplan 1\nstep shadow answers 200\nstep person\nstep share 10% wait 1h\nstep share 50% wait 1h\nstep all\nend\n";
static const char yes_to_all[] = "relplan 1\nstep shadow answers 200\nstep person\nstep share 10% wait 1d yes\nstep all\nend\n";

static bool told(release_yes_wanted *wanted) {
    return relbook_bench_count(RELBOOK_BENCH_YES_WANTED) == 1u && relbook_bench_last(RELBOOK_BENCH_YES_WANTED, wanted, sizeof *wanted);
}

static bool a_silent_year(uint32_t stage) {
    for (uint32_t day = 0; day < DAYS_OF_A_YEAR; day++) {
        if (!relbook_story_tick(DAY) || relbook_story_stage(1) != stage) return false;
        if (relbook_bench_count(RELBOOK_BENCH_YES_WANTED) != 0u && day > 0u) return false;
        if (relbook_story_row(1)->asked == RELBOOK_ASKED_READY) return false;
    }
    return true;
}

static void t_the_person_gets_it_without_a_question_and_nobody_else_does(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, waits_at_one));
    CHECK_EQ_U64(test, relbook_story_row(1)->told_step, 0);
    CHECK(test, relbook_story_has("till", ASKER, 0));
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_row(1)->told_why, RELEASE_ALWAYS_WAITS);
    CHECK_EQ_U64(test, relbook_story_row(1)->told_step, 3);
    CHECK(test, relbook_story_answer(1, 9000, RELEASE_JUDGED_NOT_WORSE));
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
}

static void a_question_is_no_yes(ctest_t *test) {
    release_yes_wanted wanted;
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_tick(DAY));
    CHECK(test, relbook_story_answer(1, 10, RELEASE_JUDGED_TOO_FEW));
    CHECK(test, told(&wanted));
    CHECK(test, a_silent_year(RELEASE_A_SHARE));
}

static void t_silence_is_no_before_real_users(ctest_t *test) {
    release_yes_wanted wanted;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, told(&wanted));
    CHECK_EQ_U64(test, wanted.step, 3);
    CHECK_EQ_U64(test, wanted.reach, RELEASE_REACH_SHARE);
    CHECK_EQ_U64(test, wanted.now_at, RELEASE_ONE_PERSON);
    CHECK_EQ_U64(test, wanted.why, RELEASE_ALWAYS_WAITS);
    CHECK(test, a_silent_year(RELEASE_ONE_PERSON));
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
    a_question_is_no_yes(test);
}

static void t_the_word_of_the_plan_is_told_as_such(ctest_t *test) {
    release_yes_wanted wanted;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, yes_to_all));
    CHECK(test, relbook_story_tick(DAY - 1));
    CHECK(test, relbook_story_yes(1, 4, 50, RELEASE_QUESTION));
    CHECK_EQ_U64(test, relbook_story_row(1)->agreed_step, 3);
    CHECK(test, relbook_story_tick(1));
    CHECK(test, told(&wanted));
    CHECK_EQ_U64(test, wanted.why, RELEASE_PLAN_SAYS_YES);
    CHECK_EQ_U64(test, wanted.reach, RELEASE_REACH_ALL);
    CHECK(test, relbook_story_yes(1, 4, 51, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
}

static void t_everybody_before_the_day_needs_an_act(ctest_t *test) {
    release_moved moved;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    CHECK(test, relbook_story_yes(1, 4, 60, RELEASE_QUESTION));
    CHECK_EQ_U64(test, relbook_story_row(1)->agreed_step, 3);
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_FIGURES_WANTED), 0);
    CHECK(test, relbook_story_yes(1, 4, 61, RELEASE_ACT));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_bench_last(RELBOOK_BENCH_MOVED, &moved, sizeof moved));
    CHECK_EQ_U64(test, moved.by_whom, RELEASE_BY_PERSON);
    CHECK_EQ_U64(test, moved.stage, RELEASE_TO_ALL);
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
}

static void t_a_press_counts_once_and_also_for_everybody(ctest_t *test) {
    release_agreed press = {.release = 1, .project = RELBOOK_STORY_PROJECT, .number = 70, .person = RELBOOK_STORY_BEN, .step = 4, .what = RELEASE_PRESS};
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_story_yes(1, 3, 70, RELEASE_PRESS));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &press), RELBOOK_NUMBER_WAS_USED);
    CHECK(test, relbook_story_yes(1, 4, 70, RELEASE_PRESS));
    CHECK_EQ_U64(test, relbook_story_row(1)->agreed_step, 3);
    press.number = 71;
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &press), RELBOOK_COUNTS);
    CHECK(test, relbook_story_yes(1, 4, 71, RELEASE_PRESS));
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &press), RELBOOK_AGREED_ALREADY);
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
}

static void t_only_the_next_step_can_be_everybody(ctest_t *test) {
    release_agreed act = {.release = 1, .project = RELBOOK_STORY_PROJECT, .number = 61, .person = RELBOOK_STORY_BEN, .step = 5, .what = RELEASE_ACT};
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, two_shares));
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &act), RELBOOK_NOT_THIS_STEP);
    act.step = 4;
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &act), RELBOOK_ASKS_NO_YES);
}

static void t_a_yes_for_one_step_moves_no_other(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_story_yes(1, 4, 50, RELEASE_ACT));
    CHECK(test, relbook_story_yes(1, 2, 51, RELEASE_ACT));
    CHECK(test, relbook_story_yes(2, 3, 52, RELEASE_ACT));
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_row(1)->agreed_step, 0);
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_NOT_ASKED);
    CHECK(test, relbook_story_yes(1, 3, 53, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK(test, relbook_story_tick(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
}

static void t_a_yes_for_one_release_moves_no_other(ctest_t *test) {
    relbook_story other = relbook_story_of(2, relbook_story_usual);
    other.system = "door";
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_story_order(&other));
    CHECK(test, relbook_story_ready(2));
    CHECK(test, relbook_story_found(2, ASKER));
    CHECK(test, relbook_story_answer(2, 200, 0));
    CHECK_EQ_U64(test, relbook_story_stage(2), RELEASE_ONE_PERSON);
    CHECK(test, relbook_story_yes(2, 3, 50, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(2));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
    CHECK_EQ_U64(test, relbook_story_stage(2), RELEASE_A_SHARE);
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
    CHECK(test, relbook_story_others("door") > 0u);
}

static void t_a_yes_names_its_question(ctest_t *test) {
    release_agreed yes = {.release = 1, .project = RELBOOK_STORY_PROJECT, .number = 0, .person = RELBOOK_STORY_BEN, .step = 3, .what = RELEASE_QUESTION};
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &yes), RELBOOK_WITHOUT_NUMBER);
    yes.number = 50;
    yes.person = 0;
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &yes), RELBOOK_WITHOUT_PERSON);
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_ACT));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_row(1)->agreed_numbers[2], 50);
    CHECK_EQ_U64(test, relbook_story_row(1)->agreed_by, RELBOOK_STORY_BEN);
    yes = (release_agreed){.release = 1, .project = RELBOOK_STORY_PROJECT, .number = 50, .person = RELBOOK_STORY_BEN, .step = 4, .what = RELEASE_ACT};
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &yes), RELBOOK_NUMBER_WAS_USED);
    yes.number = 51;
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &yes), RELBOOK_COUNTS);
    CHECK(test, relbook_story_yes(1, 4, 51, RELEASE_ACT));
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &yes), RELBOOK_AGREED_ALREADY);
}

static void the_wait_at_the_share_is_told_once(ctest_t *test) {
    release_yes_wanted wanted;
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_tick(DAY));
    CHECK(test, relbook_story_answer(1, 1, RELEASE_JUDGED_WORSE));
    CHECK(test, told(&wanted));
    CHECK_EQ_U64(test, wanted.step, 4);
    CHECK_EQ_U64(test, wanted.reach, RELEASE_REACH_ALL);
    CHECK_EQ_U64(test, wanted.now_at, RELEASE_A_SHARE);
    CHECK_EQ_U64(test, wanted.why, RELEASE_GOT_WORSE);
    CHECK(test, relbook_bench_restart());
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_YES_WANTED), 0);
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_YES_WANTED), 0);
}

static void t_each_wait_is_told_once(ctest_t *test) {
    release_moved moved = {.release = 1, .project = RELBOOK_STORY_PROJECT, .share = 0, .step = 2, .stage = RELEASE_ONE_PERSON, .by_whom = RELEASE_BY_PLAN};
    release_yes_wanted wanted;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_begin(1, relbook_story_usual));
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK(test, relbook_bench_fold(RELBOOK_BENCH_MOVED, &moved, sizeof moved));
    CHECK(test, relbook_bench_restart());
    CHECK(test, told(&wanted));
    CHECK_EQ_U64(test, wanted.step, 3);
    CHECK_EQ_U64(test, wanted.reach, RELEASE_REACH_SHARE);
    CHECK_EQ_U64(test, wanted.now_at, RELEASE_ONE_PERSON);
    CHECK_EQ_U64(test, wanted.why, RELEASE_ALWAYS_WAITS);
    CHECK(test, relbook_bench_restart());
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_YES_WANTED), 0);
    the_wait_at_the_share_is_told_once(test);
}

static void t_a_second_reason_for_the_same_step_is_not_told(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_usual);
    release_yes_wanted wanted;
    story.replay = RELEASE_NOT_PROVEN;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_answer(1, 200, 0));
    CHECK(test, told(&wanted));
    CHECK_EQ_U64(test, wanted.why, RELEASE_REPLAY_PROVES_NOTHING);
    CHECK(test, relbook_story_yes(1, 2, 50, RELEASE_QUESTION));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_YES_WANTED), 0);
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
}

CTEST_SUITE("relbook_yes",
            {"the_person_gets_it_without_a_question_and_nobody_else_does",
             t_the_person_gets_it_without_a_question_and_nobody_else_does},
            {"silence_is_no_before_real_users", t_silence_is_no_before_real_users},
            {"the_word_of_the_plan_is_told_as_such", t_the_word_of_the_plan_is_told_as_such},
            {"everybody_before_the_day_needs_an_act", t_everybody_before_the_day_needs_an_act},
            {"a_press_counts_once_and_also_for_everybody", t_a_press_counts_once_and_also_for_everybody},
            {"only_the_next_step_can_be_everybody", t_only_the_next_step_can_be_everybody},
            {"a_yes_for_one_step_moves_no_other", t_a_yes_for_one_step_moves_no_other},
            {"a_yes_for_one_release_moves_no_other", t_a_yes_for_one_release_moves_no_other},
            {"a_yes_names_its_question", t_a_yes_names_its_question}, {"each_wait_is_told_once", t_each_wait_is_told_once},
            {"a_second_reason_for_the_same_step_is_not_told", t_a_second_reason_for_the_same_step_is_not_told})
