#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/project/catalog/project_book.h"
#include "lib/mod/relbook/tests/relbook_story.h"

enum { ASKER = RELBOOK_STORY_ASKER, DAY = RELBOOK_STORY_DAY, HERE = RELBOOK_STORY_PROJECT, THERE = 2, FIRST_HELD = 101 };

static relbook_book later_book;

static relbook_story order_there(uint64_t release, uint8_t before) {
    relbook_story story = relbook_story_of(release, relbook_story_usual);
    story.project = THERE;
    story.before = before;
    story.after = (10u + release) & UINT8_MAX;
    return story;
}

static const relbook_row *row_there(uint64_t release) {
    const relbook_book *book = relbook_bench_book();
    uint32_t place = relbook_place(book, THERE, release);
    return place < book->count ? &book->rows[place] : NULL;
}

static bool answer_there(uint64_t compared) {
    bool taken;
    relbook_story_in(THERE);
    taken = relbook_story_answer(1, compared, 0);
    relbook_story_in(HERE);
    return taken;
}

static bool begin_there(void) {
    relbook_story there = order_there(1, 50);
    bool taken;
    there.after = 4;
    relbook_story_in(THERE);
    taken = relbook_story_order(&there) && relbook_story_ready(1) && relbook_story_found(1, ASKER);
    relbook_story_in(HERE);
    return taken;
}

static bool both_in_shadow(void) {
    return relbook_bench_open() && relbook_story_begin(1, relbook_story_usual) && begin_there() && relbook_story_found(1, ASKER) &&
           relbook_story_stage(1) == RELEASE_SHADOW && row_there(1)->stage == RELEASE_SHADOW;
}

static bool serves(uint32_t project, uint8_t before, uint8_t after) {
    relbook_service service;
    return relbook_share(relbook_bench_book(), project, core_str_from_cstr("till"), &service) && service.share.release == 1u &&
           service.old_digest[0] == before && service.new_digest[0] == after;
}

static bool goes_live_here(void) {
    return relbook_story_answer(1, 200, 0) && relbook_story_yes(1, 3, 50, RELEASE_QUESTION) && relbook_story_ready(1) &&
           relbook_story_yes(1, 4, 51, RELEASE_ACT) && relbook_story_ready(1) && relbook_story_result(1) == RELEASE_LIVE;
}

static void a_live_version_there_is_none_here(ctest_t *test) {
    relbook_story next = order_there(2, 3);
    CHECK(test, relbook_story_order(&next));
    relbook_story_in(THERE);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_FROM_ANOTHER_VERSION);
    next = order_there(3, 50);
    CHECK(test, relbook_story_order(&next));
    CHECK(test, relbook_story_ready(3));
    relbook_story_in(HERE);
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), 3);
}

static void t_the_same_name_and_number_in_two_projects_are_two(ctest_t *test) {
    CHECK(test, both_in_shadow());
    CHECK(test, serves(HERE, 1, 3));
    CHECK(test, serves(THERE, 50, 4));
    CHECK(test, goes_live_here());
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), 3);
    CHECK(test, serves(THERE, 50, 4));
    CHECK_EQ_U64(test, row_there(1)->stage, RELEASE_SHADOW);
    CHECK_EQ_U64(test, row_there(1)->agreed_step, 0);
    a_live_version_there_is_none_here(test);
    CHECK(test, relbook_bench_refolds());
}

static void t_a_release_shows_its_project_and_its_commit(ctest_t *test) {
    const relbook_ended *entry;
    CHECK(test, both_in_shadow());
    CHECK_EQ_U64(test, row_there(1)->commit[19], RELBOOK_STORY_COMMIT);
    CHECK_EQ_U64(test, row_there(1)->commit[20], 0);
    CHECK_EQ_U64(test, row_there(1)->person, RELBOOK_STORY_BEN);
    CHECK_EQ_U64(test, row_there(1)->approved_by, RELBOOK_STORY_ANN);
    relbook_story_in(THERE);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    entry = relbook_end_of(relbook_bench_book(), THERE, 1);
    CHECK(test, entry != NULL);
    CHECK_EQ_U64(test, entry->end.project, THERE);
    CHECK_EQ_U64(test, entry->commit[19], RELBOOK_STORY_COMMIT);
    CHECK(test, relbook_end_of(relbook_bench_book(), HERE, 1) == NULL);
}

static void t_only_the_next_number_of_the_project_is_taken(ctest_t *test) {
    relbook_story story = relbook_story_of(UINT64_MAX, relbook_story_usual);
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_said(UINT64_MAX, RELEASE_REFUSED, RELEASE_NUMBER_JUMPS));
    story.release = 0;
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_said(0, RELEASE_REFUSED, RELEASE_NUMBER_JUMPS));
    story.release = 2;
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_said(2, RELEASE_REFUSED, RELEASE_NUMBER_JUMPS));
    CHECK_EQ_U64(test, relbook_bench_book()->ended_count, 0);
    CHECK_EQ_U64(test, relbook_last(relbook_bench_book(), HERE), 0);
}

static void t_a_project_counts_its_own_releases(ctest_t *test) {
    relbook_story story = relbook_story_of(2, relbook_story_usual);
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_begin(1, relbook_story_usual));
    CHECK_EQ_U64(test, relbook_last(relbook_bench_book(), HERE), 1);
    CHECK_EQ_U64(test, relbook_last(relbook_bench_book(), THERE), 0);
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_row(2) != NULL);
}

static bool forget_the_list(uint64_t release) {
    for (uint32_t index = 0; index < RELBOOK_ENDED; index++) {
        relbook_story story = relbook_story_of(release + index, relbook_story_usual);
        story.after = story.before;
        if (!relbook_story_order(&story)) return false;
    }
    return relbook_story_result(1) == 0u;
}

static void t_an_old_order_sent_again_is_known_and_was_live(ctest_t *test) {
    relbook_story again = relbook_story_of(1, relbook_story_usual);
    CHECK(test, both_in_shadow());
    CHECK(test, goes_live_here());
    CHECK(test, forget_the_list(2));
    CHECK(test, relbook_story_order(&again));
    CHECK(test, relbook_story_said(1, RELEASE_KNOWN, RELEASE_WAS_LIVE));
    CHECK_EQ_U64(test, relbook_story_result(1), 0);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, forget_the_list(2 + RELBOOK_ENDED));
    CHECK(test, relbook_story_order(&again));
    CHECK(test, relbook_story_said(1, RELEASE_KNOWN, RELEASE_OLD_NUMBER));
}

static void t_a_live_release_that_the_list_forgot_keeps_its_project(ctest_t *test) {
    CHECK(test, both_in_shadow());
    CHECK(test, goes_live_here());
    CHECK(test, forget_the_list(2));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_end_of(relbook_bench_book(), RELBOOK_STORY_PROJECT, 1)->end.project, HERE);
}

static void t_a_freeze_of_one_project_holds_only_its_releases(ctest_t *test) {
    CHECK(test, both_in_shadow());
    CHECK(test, relbook_story_hold(HERE, 1, RELEASE_FROZEN_BY_PERSON));
    CHECK(test, relbook_story_answer(1, 200, 0));
    CHECK(test, answer_there(200));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    CHECK_EQ_U64(test, row_there(1)->stage, RELEASE_ONE_PERSON);
    CHECK(test, relbook_story_hold(THERE, 0, RELEASE_FROZEN_BY_PERSON));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_NOT_ASKED);
    CHECK(test, relbook_story_hold(HERE, 0, RELEASE_FROZEN_BY_PERSON));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
    CHECK_EQ_U64(test, relbook_last(relbook_bench_book(), HERE), 1);
}

static void t_a_freeze_of_all_holds_both(ctest_t *test) {
    CHECK(test, both_in_shadow());
    CHECK(test, relbook_story_hold(0, 1, RELEASE_FROZEN_BY_PERSON));
    CHECK(test, relbook_story_hold(HERE, 0, RELEASE_FROZEN_BY_PERSON));
    CHECK(test, relbook_story_answer(1, 200, 0));
    CHECK(test, answer_there(200));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    CHECK_EQ_U64(test, row_there(1)->stage, RELEASE_SHADOW);
    CHECK(test, relbook_story_hold(0, 0, RELEASE_FROZEN_BY_PERSON));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, answer_there(0));
    CHECK_EQ_U64(test, row_there(1)->stage, RELEASE_ONE_PERSON);
}

static void t_a_freeze_leaves_the_questions_of_others_open(ctest_t *test) {
    relbook_story there = order_there(1, 50);
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&there));
    CHECK_EQ_U64(test, row_there(1)->asked, RELBOOK_ASKED_READY);
    CHECK(test, relbook_story_hold(HERE, 1, RELEASE_FROZEN_BY_TEST));
    CHECK_EQ_U64(test, row_there(1)->asked, RELBOOK_ASKED_READY);
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_FIGURES_WANTED), 0);
    CHECK(test, relbook_story_hold(THERE, 1, RELEASE_FROZEN_BY_TEST));
    CHECK_EQ_U64(test, row_there(1)->asked, RELBOOK_NOT_ASKED);
}

static bool hold_as_many_as_fit(void) {
    for (uint32_t index = 0; index < RELBOOK_PROJECTS; index++) {
        if (!relbook_story_hold(FIRST_HELD + index, 1, RELEASE_FROZEN_BY_FACTORY)) return false;
    }
    return !relbook_held(relbook_bench_book(), HERE);
}

static bool all_are_held(void) {
    for (uint32_t index = 0; index < RELBOOK_PROJECTS; index++) {
        if (!relbook_held(relbook_bench_book(), FIRST_HELD + index)) return false;
    }
    return true;
}

static const release_frozen one_more = {
    .person = RELBOOK_STORY_BEN, .is_on = 1, .reason = RELEASE_FROZEN_BY_PERSON, .project = HERE};

static void only_the_word_for_all_ends_it(ctest_t *test) {
    CHECK(test, relbook_story_hold(HERE, 0, RELEASE_FROZEN_BY_PERSON));
    CHECK(test, relbook_held(relbook_bench_book(), HERE));
    CHECK(test, relbook_story_hold(0, 0, RELEASE_FROZEN_BY_PERSON));
    CHECK(test, !relbook_held(relbook_bench_book(), HERE));
    CHECK(test, all_are_held());
    CHECK(test, relbook_bench_refolds());
}

static void t_a_freeze_without_a_place_holds_all(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, hold_as_many_as_fit());
    CHECK(test, !relbook_may_freeze(relbook_bench_book(), &one_more));
    CHECK(test, relbook_bench_step(RELBOOK_BENCH_FROZEN, &one_more, sizeof one_more));
    CHECK(test, relbook_held(relbook_bench_book(), HERE));
    CHECK(test, relbook_held(relbook_bench_book(), THERE));
    only_the_word_for_all_ends_it(test);
}

static void t_a_place_that_is_free_again_is_taken(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, hold_as_many_as_fit());
    CHECK(test, relbook_story_hold(FIRST_HELD + 4, 0, RELEASE_FROZEN_BY_FACTORY));
    CHECK(test, relbook_may_freeze(relbook_bench_book(), &one_more));
    CHECK(test, relbook_bench_step(RELBOOK_BENCH_FROZEN, &one_more, sizeof one_more));
    CHECK(test, relbook_held(relbook_bench_book(), HERE));
    CHECK(test, !relbook_held(relbook_bench_book(), FIRST_HELD + 4));
    CHECK_EQ_U64(test, relbook_bench_book()->frozen, 0);
}

static void t_a_project_without_a_place_gets_no_release(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_usual);
    CHECK(test, relbook_bench_open());
    CHECK(test, hold_as_many_as_fit());
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_said(1, RELEASE_REFUSED, RELEASE_PROJECTS_FULL));
    CHECK_EQ_U64(test, relbook_bench_book()->ended_count, 0);
    CHECK(test, relbook_story_hold(FIRST_HELD, 0, RELEASE_FROZEN_BY_FACTORY));
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_ready(1));
}

static void t_every_project_of_the_project_book_fits(ctest_t *test) {
    CHECK(test, (uint32_t)RELBOOK_PROJECTS >= (uint32_t)PROJECT_MOST);
}

static void t_a_person_without_a_name_freezes_no_project(ctest_t *test) {
    release_frozen nobody = {.is_on = 1, .reason = RELEASE_FROZEN_BY_PERSON, .project = HERE};
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_bench_step(RELBOOK_BENCH_FROZEN, &nobody, sizeof nobody));
    CHECK(test, !relbook_held(relbook_bench_book(), HERE));
}

static void t_three_reasons_are_three_switches_of_a_project(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_hold(HERE, 1, RELEASE_FROZEN_BY_FACTORY));
    CHECK(test, relbook_story_hold(HERE, 1, RELEASE_FROZEN_BY_TEST));
    CHECK(test, relbook_story_hold(HERE, 0, RELEASE_FROZEN_BY_FACTORY));
    CHECK(test, relbook_story_hold(HERE, 0, RELEASE_FROZEN_BY_PERSON));
    CHECK(test, relbook_held(relbook_bench_book(), HERE));
    CHECK(test, relbook_story_hold(HERE, 0, RELEASE_FROZEN_BY_TEST));
    CHECK(test, !relbook_held(relbook_bench_book(), HERE));
}

static void t_a_whole_program_is_refused_and_its_plan_is_not_read(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_usual);
    release_ended ended;
    story.way = RELEASE_AS_WHOLE;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_bench_last(RELBOOK_BENCH_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, RELEASE_REFUSED);
    CHECK_EQ_U64(test, ended.reason, RELEASE_WAY_NOT_SERVED);
    CHECK_EQ_U64(test, ended.reasons_of, RELEASE_REASON_OWN);
    CHECK_EQ_U64(test, relbook_bench_book()->count, 0);
    story.release = 2;
    story.plan = "no plan";
    CHECK(test, relbook_story_order(&story));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_WAY_NOT_SERVED);
    story = relbook_story_of(3, relbook_story_usual);
    story.way = RELEASE_AS_WHOLE;
    CHECK(test, relbook_story_fold_order(&story));
    CHECK_EQ_U64(test, relbook_story_row(3)->step_count, 0);
}

static void t_a_stored_way_that_nobody_knows_rests(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_usual);
    story.way = RELEASE_AS_WHOLE + 1;
    memset(&later_book, 0, sizeof later_book);
    relbook_story_fold_into(&later_book, &story);
    CHECK_EQ_U64(test, later_book.count, 1);
    CHECK_EQ_U64(test, later_book.rows[0].step_count, 0);
    CHECK_EQ_U64(test, relbook_next_of(&later_book, 0, relbook_bench_t0, false).what, RELBOOK_REST);
}

static bool switched_by_a_later_reason(uint8_t is_on, uint8_t reason) {
    ev_head head = {.time_us = relbook_bench_t0};
    release_frozen event = {.is_on = is_on, .reason = reason, .project = HERE};
    relbook_book_on_frozen(&later_book, &head, &event);
    return relbook_held(&later_book, HERE) == (is_on != 0u);
}

static void t_a_stored_reason_that_nobody_knows_holds_back(ctest_t *test) {
    memset(&later_book, 0, sizeof later_book);
    CHECK(test, switched_by_a_later_reason(1, 7));
    CHECK(test, switched_by_a_later_reason(0, 7));
    CHECK(test, switched_by_a_later_reason(1, 8));
    CHECK(test, switched_by_a_later_reason(0, 8));
    CHECK(test, switched_by_a_later_reason(1, 40));
    CHECK(test, switched_by_a_later_reason(0, 40));
}

CTEST_SUITE("relbook_project", {"a_project_counts_its_own_releases", t_a_project_counts_its_own_releases},
            {"the_same_name_and_number_in_two_projects_are_two", t_the_same_name_and_number_in_two_projects_are_two},
            {"a_release_shows_its_project_and_its_commit", t_a_release_shows_its_project_and_its_commit},
            {"only_the_next_number_of_the_project_is_taken", t_only_the_next_number_of_the_project_is_taken},
            {"an_old_order_sent_again_is_known_and_was_live", t_an_old_order_sent_again_is_known_and_was_live},
            {"a_live_release_that_the_list_forgot_keeps_its_project", t_a_live_release_that_the_list_forgot_keeps_its_project},
            {"a_freeze_of_one_project_holds_only_its_releases", t_a_freeze_of_one_project_holds_only_its_releases},
            {"a_freeze_of_all_holds_both", t_a_freeze_of_all_holds_both},
            {"a_freeze_leaves_the_questions_of_others_open", t_a_freeze_leaves_the_questions_of_others_open},
            {"a_freeze_without_a_place_holds_all", t_a_freeze_without_a_place_holds_all},
            {"a_place_that_is_free_again_is_taken", t_a_place_that_is_free_again_is_taken},
            {"a_project_without_a_place_gets_no_release", t_a_project_without_a_place_gets_no_release},
            {"every_project_of_the_project_book_fits", t_every_project_of_the_project_book_fits},
            {"a_person_without_a_name_freezes_no_project", t_a_person_without_a_name_freezes_no_project},
            {"three_reasons_are_three_switches_of_a_project", t_three_reasons_are_three_switches_of_a_project},
            {"a_whole_program_is_refused_and_its_plan_is_not_read", t_a_whole_program_is_refused_and_its_plan_is_not_read},
            {"a_stored_way_that_nobody_knows_rests", t_a_stored_way_that_nobody_knows_rests},
            {"a_stored_reason_that_nobody_knows_holds_back", t_a_stored_reason_that_nobody_knows_holds_back})
