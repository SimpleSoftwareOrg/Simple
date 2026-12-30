#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/relbook/tests/relbook_story.h"

enum { ASKER = RELBOOK_STORY_ASKER, HOUR = RELBOOK_STORY_HOUR, DAY = RELBOOK_STORY_DAY, OTHERS = 2000, COUNTRY = 826 };

static const char all_words[] =
    "relplan 1\nstep shadow wait 2h answers 500\nstep person\nstep share country=826 answers 300 good errors=order.refused "
    "cases=200\nstep share 10% yes\nstep share 50% wait 1d good\nstep all wait 1d answers 40\nstep attach\nend\n";
static const char shadow_only[] = "relplan 1\nstep shadow wait 2h answers 10\nend\n";
static const char switch_plan[] = "relplan 1\nstep person\nstep share 10%\nstep share 20% wait 1h\nstep all\nend\n";

static bool moved_to(uint32_t step, uint32_t stage, uint32_t by_whom) {
    release_moved moved;
    return relbook_bench_last(RELBOOK_BENCH_MOVED, &moved, sizeof moved) && moved.step == step && moved.stage == stage &&
           moved.by_whom == by_whom;
}

static bool asked_for(uint32_t answers, uint32_t judge, uint32_t named) {
    release_figures_wanted event;
    return relbook_bench_last(RELBOOK_BENCH_FIGURES_WANTED, &event, sizeof event) && event.answers == answers &&
           event.judge == judge && event.named == named;
}

static void to_the_country_from_shadow(ctest_t *test) {
    CHECK(test, relbook_story_answer(1, 499, 0));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    CHECK(test, asked_for(1, 0, 0));
    CHECK(test, relbook_story_answer(1, 1, 0));
    CHECK(test, moved_to(2, RELEASE_ONE_PERSON, RELEASE_BY_PLAN));
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, moved_to(3, RELEASE_A_SHARE, RELEASE_BY_PERSON));
    CHECK(test, relbook_story_has("till", 5, COUNTRY));
    CHECK(test, !relbook_story_has("till", 5, COUNTRY + 1));
}

static void to_the_country(ctest_t *test) {
    CHECK(test, relbook_story_begin(1, all_words));
    CHECK(test, moved_to(1, RELEASE_SHADOW, RELEASE_BY_PLAN));
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK(test, relbook_story_tick(2 * HOUR - 1));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_FIGURES_WANTED), 0);
    CHECK(test, relbook_story_tick(1));
    CHECK(test, asked_for(500, 0, 0));
    to_the_country_from_shadow(test);
}

static void attached_and_live(ctest_t *test) {
    CHECK(test, relbook_story_yes(1, 7, 52, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, moved_to(7, RELEASE_ATTACHED, RELEASE_BY_PERSON));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK_EQ_U64(test, relbook_end_of(relbook_bench_book(), RELBOOK_STORY_PROJECT, 1)->end.compared, 849);
    CHECK_EQ_U64(test, relbook_story_others("till"), OTHERS);
}

static void to_everybody_and_attached(ctest_t *test) {
    CHECK(test, relbook_story_tick(DAY));
    CHECK(test, relbook_story_answer(1, 9, RELEASE_JUDGED_NOT_WORSE));
    CHECK(test, moved_to(6, RELEASE_TO_ALL, RELEASE_BY_PLAN));
    CHECK_EQ_U64(test, relbook_story_others("till"), OTHERS);
    CHECK(test, relbook_story_tick(DAY));
    CHECK(test, asked_for(40, 0, 0));
    CHECK(test, relbook_story_answer(1, 40, 0));
    attached_and_live(test);
}

static void t_a_plan_with_all_words_runs_through(ctest_t *test) {
    release_figures event;
    CHECK(test, relbook_bench_open());
    to_the_country(test);
    CHECK(test, relbook_story_tick(1));
    event = relbook_story_figures(1, 300, RELEASE_JUDGED_NOT_WORSE);
    event.named = 0;
    CHECK(test, relbook_story_send(&event));
    CHECK(test, asked_for(0, 1, 1));
    CHECK(test, relbook_story_answer(1, 0, RELEASE_JUDGED_NOT_WORSE));
    CHECK(test, moved_to(4, RELEASE_A_SHARE, RELEASE_BY_PLAN));
    CHECK_EQ_U64(test, relbook_story_row(1)->told_why, RELEASE_PLAN_SAYS_YES);
    CHECK(test, relbook_story_yes(1, 5, 51, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_row(1)->parts, 5000);
    CHECK_EQ_U64(test, relbook_story_row(1)->value, COUNTRY);
    to_everybody_and_attached(test);
}

static void t_silence_is_enough_for_shadow(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK_EQ_U64(test, relbook_story_row(1)->agreed_step, 0);
}

static void no_person_before_ready(ctest_t *test) {
    release_figures event;
    CHECK(test, relbook_story_found(1, ASKER));
    event = relbook_story_figures(1, 200, 0);
    event.ready = 0;
    CHECK(test, relbook_story_send(&event));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
    CHECK(test, relbook_story_answer(1, 0, 0));
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_QUESTION));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
}

static void t_no_step_begins_while_the_checker_is_not_ready(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_usual);
    release_figures event;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_MOVED), 0);
    CHECK(test, asked_for(0, 0, 0));
    event = relbook_story_figures(1, 0, 0);
    event.ready = 0;
    CHECK(test, relbook_story_send(&event));
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_NOT_BEGUN);
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    no_person_before_ready(test);
}

static void t_the_answer_of_an_earlier_step_begins_none(ctest_t *test) {
    release_figures late;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_QUESTION));
    late = relbook_story_figures(1, 5, 0);
    late.step = 1;
    CHECK(test, relbook_story_send(&late));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
    CHECK_EQ_U64(test, relbook_story_row(1)->compared, 205);
    CHECK_EQ_U64(test, relbook_story_row(1)->step_compared, 0);
}

static void known_at_last(ctest_t *test) {
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
    CHECK(test, relbook_story_has("till", ASKER, 0));
    CHECK(test, relbook_story_found(1, 5));
    CHECK(test, !relbook_story_has("till", 5, 0));
    CHECK(test, relbook_story_has("till", ASKER, 0));
}

static void t_a_person_nobody_knows_here_gets_nothing(ctest_t *test) {
    release_yes_wanted wanted;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_begin(1, relbook_story_usual));
    CHECK(test, relbook_story_answer(1, 200, 0));
    CHECK(test, relbook_bench_last(RELBOOK_BENCH_YES_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.why, RELEASE_PERSON_UNKNOWN);
    CHECK_EQ_U64(test, wanted.reach, RELEASE_REACH_ONE);
    CHECK(test, relbook_story_found(1, 0));
    CHECK(test, relbook_story_yes(1, 2, 50, RELEASE_ACT));
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
    known_at_last(test);
}

static void t_an_order_for_nobody_finds_nobody(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_usual);
    story.nobody = true;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_answer(1, 200, 0));
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK_EQ_U64(test, relbook_story_row(1)->customer, 0);
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
}

static void a_yes_begins_the_person(ctest_t *test) {
    CHECK(test, relbook_story_yes(1, 2, 50, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, moved_to(2, RELEASE_ONE_PERSON, RELEASE_BY_PERSON));
}

static void t_a_replay_that_proves_nothing_waits_for_a_yes_even_for_one_person(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_usual);
    release_yes_wanted wanted;
    story.replay = RELEASE_NOT_PROVEN;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_answer(1, 200, 0));
    CHECK(test, relbook_bench_last(RELBOOK_BENCH_YES_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.why, RELEASE_REPLAY_PROVES_NOTHING);
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    a_yes_begins_the_person(test);
}

static void t_the_person_keeps_it_in_the_next_share(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    CHECK(test, relbook_story_has("till", ASKER, 0));
    CHECK(test, relbook_story_others("till") > OTHERS / 20u);
    CHECK(test, relbook_story_others("till") < OTHERS / 5u);
}

static void a_yes_begins_the_share(ctest_t *test) {
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_QUESTION));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK(test, relbook_story_others("till") > 0u);
}

static void the_copy_serves_nobody(ctest_t *test) {
    release_yes_wanted wanted;
    CHECK(test, relbook_story_copy_until(1, relbook_bench_now()));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_FIGURES_WANTED), 0);
    CHECK(test, relbook_story_copy_until(1, relbook_bench_now() + 1));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ON_A_COPY);
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
    CHECK(test, !relbook_story_has("till", ASKER, 0));
    CHECK(test, relbook_bench_last(RELBOOK_BENCH_YES_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.now_at, RELEASE_ON_A_COPY);
    CHECK_EQ_U64(test, wanted.reach, RELEASE_REACH_SHARE);
    CHECK_EQ_U64(test, wanted.why, RELEASE_ALWAYS_WAITS);
    a_yes_begins_the_share(test);
}

static void t_on_a_copy_nobody_real_is_served(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_copy);
    story.declaration = "reldecl 1\nperson no all share it\nend\n";
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK(test, relbook_story_answer(1, 200, 0));
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    the_copy_serves_nobody(test);
}

static bool order_with_a_copy(const char *plan) {
    relbook_story story = relbook_story_of(1, plan);
    story.declaration = "reldecl 1\nperson no all share it\nend\n";
    return relbook_bench_open() && relbook_story_order(&story);
}

static void the_copy_waits_for_a_yes(ctest_t *test, uint32_t round, uint8_t why) {
    release_yes_wanted wanted = {0};
    CHECK(test, relbook_bench_last(RELBOOK_BENCH_YES_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.step, 2);
    CHECK_EQ_U64(test, wanted.round, round);
    CHECK_EQ_U64(test, wanted.reach, RELEASE_REACH_NOBODY);
    CHECK_EQ_U64(test, wanted.why, why);
    CHECK(test, relbook_story_tick(HOUR));
    CHECK(test, relbook_bench_restart());
}

static void t_a_copy_that_waits_for_a_yes_reaches_nobody(ctest_t *test) {
    CHECK(test, order_with_a_copy("relplan 1\nstep shadow yes\nstep copy\nstep share 10% wait 1d good\nstep all\nend\n"));
    CHECK(test, relbook_story_ready(1));
    the_copy_waits_for_a_yes(test, 0, RELEASE_PLAN_SAYS_YES);
}

static void t_a_copy_above_another_version_waits_for_a_yes(ctest_t *test) {
    CHECK(test, order_with_a_copy(relbook_story_copy));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_runs(RELBOOK_STORY_PROJECT, "till", 90, 1));
    CHECK(test, relbook_story_answer(1, 200, 0));
    the_copy_waits_for_a_yes(test, 1, RELEASE_BASE_CHANGED);
}

static void t_a_plan_without_real_users_ends_and_bars_nothing(ctest_t *test) {
    relbook_story again = relbook_story_of(2, relbook_story_usual);
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_begin(1, shadow_only));
    CHECK(test, relbook_story_tick(2 * HOUR));
    CHECK(test, relbook_story_answer(1, 10, 0));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_story_reason(1), RELEASE_PLAN_IS_OVER);
    again.after = 3;
    again.approval = 0;
    CHECK(test, relbook_story_order(&again));
    CHECK(test, relbook_story_row(2) != NULL);
}

static void t_a_switch_asks_no_checker(ctest_t *test) {
    relbook_story story = relbook_story_of(1, switch_plan);
    story.way = RELEASE_AS_SWITCH;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK(test, moved_to(1, RELEASE_ONE_PERSON, RELEASE_BY_PLAN));
    CHECK(test, relbook_story_yes(1, 2, 50, RELEASE_QUESTION));
    CHECK_EQ_U64(test, relbook_story_row(1)->parts, 2000);
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_MOVED), 2);
    CHECK(test, relbook_story_tick(HOUR));
    CHECK_EQ_U64(test, relbook_story_row(1)->told_step, 4);
    CHECK(test, relbook_story_yes(1, 4, 51, RELEASE_ACT));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
}

CTEST_SUITE("relbook_plan", {"a_plan_with_all_words_runs_through", t_a_plan_with_all_words_runs_through},
            {"silence_is_enough_for_shadow", t_silence_is_enough_for_shadow},
            {"no_step_begins_while_the_checker_is_not_ready", t_no_step_begins_while_the_checker_is_not_ready},
            {"the_answer_of_an_earlier_step_begins_none", t_the_answer_of_an_earlier_step_begins_none},
            {"a_person_nobody_knows_here_gets_nothing", t_a_person_nobody_knows_here_gets_nothing},
            {"an_order_for_nobody_finds_nobody", t_an_order_for_nobody_finds_nobody},
            {"a_replay_that_proves_nothing_waits_for_a_yes_even_for_one_person",
             t_a_replay_that_proves_nothing_waits_for_a_yes_even_for_one_person},
            {"the_person_keeps_it_in_the_next_share", t_the_person_keeps_it_in_the_next_share},
            {"on_a_copy_nobody_real_is_served", t_on_a_copy_nobody_real_is_served},
            {"a_copy_that_waits_for_a_yes_reaches_nobody", t_a_copy_that_waits_for_a_yes_reaches_nobody},
            {"a_copy_above_another_version_waits_for_a_yes", t_a_copy_above_another_version_waits_for_a_yes},
            {"a_plan_without_real_users_ends_and_bars_nothing", t_a_plan_without_real_users_ends_and_bars_nothing},
            {"a_switch_asks_no_checker", t_a_switch_asks_no_checker})
