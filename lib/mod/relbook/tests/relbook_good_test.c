#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/relbook/tests/relbook_story.h"

enum { DAY = RELBOOK_STORY_DAY, OTHERS = 2000 };

static const char counted[] =
    "relplan 1\nstep shadow answers 200\nstep person\nstep share 10% wait 1d answers 40 good errors=order.refused\nstep all\nend\n";
static const char two_shares[] =
    "relplan 1\nstep shadow answers 200\nstep person\nstep share 10% wait 1h good\nstep share 50%\nend\n";

static bool told(uint32_t why) {
    release_yes_wanted wanted;
    return relbook_bench_count(RELBOOK_BENCH_YES_WANTED) == 1u &&
           relbook_bench_last(RELBOOK_BENCH_YES_WANTED, &wanted, sizeof wanted) && wanted.why == why;
}

static bool after_the_day(const char *plan) {
    return relbook_bench_open() && relbook_story_at_a_tenth(1, plan) && relbook_story_tick(DAY);
}

static void t_a_good_day_at_ten_percent_goes_to_everybody_by_itself(ctest_t *test) {
    release_figures_wanted asked;
    release_moved moved;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    CHECK(test, relbook_story_tick(DAY - 1));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_FIGURES_WANTED), 0);
    CHECK(test, relbook_story_answer(1, 5000, RELEASE_JUDGED_NOT_WORSE));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK(test, relbook_story_tick(1));
    CHECK(test, relbook_bench_last(RELBOOK_BENCH_FIGURES_WANTED, &asked, sizeof asked));
    CHECK_EQ_U64(test, asked.judge, 1);
    CHECK_EQ_U64(test, asked.step, 3);
    CHECK(test, relbook_story_tick(1));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_FIGURES_WANTED), 0);
    CHECK(test, relbook_story_answer(1, 1, RELEASE_JUDGED_NOT_WORSE));
    CHECK(test, relbook_bench_last(RELBOOK_BENCH_MOVED, &moved, sizeof moved));
    CHECK_EQ_U64(test, moved.stage, RELEASE_TO_ALL);
    CHECK_EQ_U64(test, moved.by_whom, RELEASE_BY_PLAN);
    CHECK_EQ_U64(test, moved.share, RELEASE_WHOLE);
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_YES_WANTED), 0);
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK_EQ_U64(test, relbook_story_others("till"), OTHERS);
}

static void t_a_worse_figure_stays_and_asks(ctest_t *test) {
    release_figures event;
    CHECK(test, after_the_day(relbook_story_usual));
    event = relbook_story_figures(1, 5000, RELEASE_JUDGED_WORSE);
    memcpy(event.figure, "order.refused", 13);
    event.now_cases = 60;
    CHECK(test, relbook_story_send(&event));
    CHECK(test, told(RELEASE_GOT_WORSE));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK_EQ_U64(test, relbook_story_row(1)->judged.now_cases, 60);
    CHECK(test, relbook_story_row(1)->judged.figure[0] == 'o');
    CHECK(test, relbook_story_yes(1, 4, 60, RELEASE_QUESTION));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_NOT_ASKED);
    CHECK(test, relbook_story_yes(1, 4, 61, RELEASE_ACT));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
}

static void t_too_little_use_stays_and_asks(ctest_t *test) {
    CHECK(test, after_the_day(relbook_story_usual));
    CHECK(test, relbook_story_answer(1, 5, RELEASE_JUDGED_TOO_FEW));
    CHECK(test, told(RELEASE_TOO_FEW));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK(test, after_the_day(relbook_story_usual));
    CHECK(test, relbook_story_answer(1, 5000, RELEASE_NOT_JUDGED));
    CHECK(test, told(RELEASE_TOO_FEW));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
}

static void t_fewer_answers_than_the_plan_says_is_too_little_use(ctest_t *test) {
    CHECK(test, after_the_day(counted));
    CHECK(test, relbook_story_answer(1, 39, RELEASE_JUDGED_NOT_WORSE));
    CHECK(test, told(RELEASE_TOO_FEW));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK(test, after_the_day(counted));
    CHECK(test, relbook_story_answer(1, 40, RELEASE_JUDGED_NOT_WORSE));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK(test, after_the_day(counted));
    CHECK(test, relbook_story_answer(1, 39, RELEASE_JUDGED_WORSE));
    CHECK(test, told(RELEASE_GOT_WORSE));
}

static void t_better_figures_after_the_question_move_nothing(ctest_t *test) {
    CHECK(test, after_the_day(relbook_story_usual));
    CHECK(test, relbook_story_answer(1, 5, RELEASE_JUDGED_TOO_FEW));
    CHECK(test, relbook_story_answer(1, 90000, RELEASE_JUDGED_NOT_WORSE));
    CHECK(test, relbook_story_tick(DAY));
    CHECK(test, relbook_story_answer(1, 90000, RELEASE_JUDGED_NOT_WORSE));
    CHECK(test, relbook_bench_restart());
    CHECK(test, relbook_story_answer(1, 90000, RELEASE_JUDGED_NOT_WORSE));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_NOT_ASKED);
    CHECK_EQ_U64(test, relbook_story_row(1)->told_why, RELEASE_TOO_FEW);
}

static void t_a_larger_share_asks_too_when_a_figure_got_worse(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, two_shares));
    CHECK(test, relbook_story_tick(RELBOOK_STORY_HOUR));
    CHECK(test, relbook_story_answer(1, 5000, RELEASE_JUDGED_WORSE));
    CHECK(test, told(RELEASE_GOT_WORSE));
    CHECK_EQ_U64(test, relbook_story_row(1)->parts, 1000);
    CHECK(test, relbook_story_yes(1, 4, 60, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_row(1)->parts, 5000);
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
}

static void t_a_freeze_makes_an_open_judgement_void(ctest_t *test) {
    CHECK(test, after_the_day(relbook_story_usual));
    CHECK(test, relbook_story_freeze(1, RELEASE_FROZEN_BY_FACTORY, 0));
    CHECK(test, relbook_story_answer(1, 5000, RELEASE_JUDGED_NOT_WORSE));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK(test, relbook_story_tick(DAY));
    CHECK(test, relbook_story_freeze(0, RELEASE_FROZEN_BY_FACTORY, 0));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_ASKED_WORDS);
    CHECK(test, relbook_story_answer(1, 1, RELEASE_JUDGED_WORSE));
    CHECK(test, told(RELEASE_GOT_WORSE));
}

static void t_stop_works_after_it_went_by_itself(ctest_t *test) {
    CHECK(test, after_the_day(relbook_story_usual));
    CHECK(test, relbook_story_answer(1, 5000, RELEASE_JUDGED_NOT_WORSE));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK_EQ_U64(test, relbook_story_others("till"), OTHERS);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_ENDED), 1);
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
    CHECK_EQ_U64(test, relbook_end_of(relbook_bench_book(), RELBOOK_STORY_PROJECT, 1)->end.compared, 5200);
    CHECK_EQ_U64(test, relbook_end_of(relbook_bench_book(), RELBOOK_STORY_PROJECT, 1)->stop.person, RELBOOK_STORY_BEN);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, relbook_story_said(1, RELEASE_NOT_STOPPED, RELEASE_A_WORD));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
}

CTEST_SUITE("relbook_good",
            {"a_good_day_at_ten_percent_goes_to_everybody_by_itself", t_a_good_day_at_ten_percent_goes_to_everybody_by_itself},
            {"a_worse_figure_stays_and_asks", t_a_worse_figure_stays_and_asks},
            {"too_little_use_stays_and_asks", t_too_little_use_stays_and_asks},
            {"fewer_answers_than_the_plan_says_is_too_little_use", t_fewer_answers_than_the_plan_says_is_too_little_use},
            {"better_figures_after_the_question_move_nothing", t_better_figures_after_the_question_move_nothing},
            {"a_larger_share_asks_too_when_a_figure_got_worse", t_a_larger_share_asks_too_when_a_figure_got_worse},
            {"a_freeze_makes_an_open_judgement_void", t_a_freeze_makes_an_open_judgement_void},
            {"stop_works_after_it_went_by_itself", t_stop_works_after_it_went_by_itself})
