#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/relbook/tests/relbook_story.h"

enum { DAY = RELBOOK_STORY_DAY, HERE = RELBOOK_STORY_PROJECT, FOUND = 90, NAME_BYTES = 8 };

static relbook_book kept;

static bool goes_live(uint64_t release) {
    return relbook_story_at_a_tenth(release, relbook_story_usual) && relbook_story_tick(DAY) &&
           relbook_story_answer(release, 1, RELEASE_JUDGED_NOT_WORSE) && relbook_story_result(release) == RELEASE_LIVE;
}

static bool order_from(uint64_t release, uint8_t before) {
    relbook_story story = relbook_story_of(release, relbook_story_usual);
    story.before = before;
    return relbook_story_order(&story);
}

static bool found(uint8_t digest) {
    return relbook_story_runs(HERE, "till", digest, 3);
}

static bool found_changes_nothing(uint8_t digest) {
    kept = *relbook_bench_book();
    return found(digest) && memcmp(&kept, relbook_bench_book(), sizeof kept) == 0;
}

static void t_an_order_starts_from_what_was_found(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, found(FOUND));
    CHECK_EQ_U64(test, relbook_story_pair(HERE, "till")->old_digest[0], 3);
    CHECK_EQ_U64(test, relbook_story_pair(HERE, "till")->release, 0);
    CHECK(test, order_from(2, 3));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_FROM_ANOTHER_VERSION);
    CHECK(test, order_from(3, 3));
    CHECK_EQ_U64(test, relbook_story_reason(3), RELEASE_FROM_ANOTHER_VERSION);
    CHECK(test, order_from(4, FOUND));
    CHECK(test, relbook_story_ready(4));
    CHECK_EQ_U64(test, relbook_story_stage(4), RELEASE_SHADOW);
    CHECK(test, relbook_story_stop(4, RELEASE_SEND_BACK));
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), FOUND);
    CHECK(test, relbook_bench_refolds());
}

static void t_the_first_word_of_a_system_makes_it(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, found(FOUND));
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), FOUND);
    CHECK(test, relbook_story_pair(HERE + 1, "till") == NULL);
    CHECK(test, order_from(1, 1));
    CHECK_EQ_U64(test, relbook_story_reason(1), RELEASE_FROM_ANOTHER_VERSION);
    CHECK(test, order_from(2, FOUND));
    CHECK(test, relbook_story_ready(2));
}

static void the_release_before_is_served_again(ctest_t *test) {
    relbook_service service;
    CHECK(test, relbook_story_stop(2, RELEASE_SEND_BACK));
    CHECK(test, relbook_share(relbook_bench_book(), HERE, core_str_from_cstr("till"), &service));
    CHECK_EQ_U64(test, service.share.release, 1);
    CHECK(test, service.share.all);
}

static void t_finding_what_is_live_changes_no_byte(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, goes_live(2));
    CHECK(test, found_changes_nothing(4));
    the_release_before_is_served_again(test);
    CHECK(test, found(FOUND));
    CHECK(test, found_changes_nothing(FOUND));
}

static void t_both_versions_of_a_running_release_are_known(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, relbook_story_live_for_one(2, relbook_story_usual));
    CHECK(test, found_changes_nothing(3));
    CHECK(test, found_changes_nothing(4));
    CHECK(test, relbook_story_stop(2, RELEASE_SEND_BACK));
    CHECK_EQ_U64(test, relbook_story_pair(HERE, "till")->release, 1);
}

static void t_a_stopped_version_stays_stopped_when_it_is_found(ctest_t *test) {
    relbook_story again = relbook_story_of(2, relbook_story_usual);
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, found(3));
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), 3);
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 1);
    again.after = 3;
    again.approval = 101;
    CHECK(test, relbook_story_order(&again));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_WAS_STOPPED);
    CHECK(test, order_from(3, 3));
    CHECK(test, relbook_story_ready(3));
}

static void t_a_waiting_order_from_the_old_version_ends_at_once(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    CHECK(test, order_from(2, 1));
    CHECK(test, relbook_story_row(2) != NULL);
    CHECK(test, found(FOUND));
    CHECK(test, relbook_story_row(2) != NULL);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_FROM_ANOTHER_VERSION);
}

static void t_an_order_that_a_freeze_holds_ends_when_its_version_is_gone(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_hold(0, 1, RELEASE_FROZEN_BY_TEST));
    CHECK(test, order_from(1, 1));
    CHECK(test, relbook_story_row(1) != NULL);
    CHECK(test, found(FOUND));
    CHECK_EQ_U64(test, relbook_story_reason(1), RELEASE_FROM_ANOTHER_VERSION);
}

static void t_a_running_release_goes_on_above_what_was_found(ctest_t *test) {
    relbook_service service;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    CHECK(test, found(FOUND));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK(test, relbook_story_has("till", RELBOOK_STORY_ASKER, 0));
    CHECK(test, relbook_share(relbook_bench_book(), HERE, core_str_from_cstr("till"), &service));
    CHECK_EQ_U64(test, service.old_digest[0], FOUND);
    CHECK_EQ_U64(test, service.new_digest[0], 3);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_end_of(relbook_bench_book(), RELBOOK_STORY_PROJECT, 1)->old_digest[0], FOUND);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), FOUND);
    CHECK(test, order_from(2, FOUND));
    CHECK(test, relbook_story_ready(2));
}

static void t_a_way_back_leads_to_what_was_found_and_not_past_it(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, relbook_story_live_for_one(2, relbook_story_usual));
    CHECK(test, found(FOUND));
    CHECK(test, relbook_story_stop(2, RELEASE_SEND_BACK));
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), FOUND);
    CHECK_EQ_U64(test, relbook_story_pair(HERE, "till")->release, 0);
    CHECK_EQ_U64(test, relbook_story_pair(HERE, "till")->old_digest[0], 3);
}

static void t_a_live_release_is_over_when_another_version_is_found(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, found(FOUND));
    CHECK(test, relbook_live(relbook_bench_book(), RELBOOK_STORY_PROJECT, 1) == NULL);
    CHECK(test, relbook_live(relbook_bench_book(), RELBOOK_STORY_PROJECT, 0) == NULL);
    CHECK(test, relbook_story_stop(0, RELEASE_STOP));
    CHECK(test, relbook_story_guard(0));
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 0);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, relbook_story_said(1, RELEASE_NOT_STOPPED, RELEASE_A_WORD));
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 1);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), FOUND);
}

static bool find_as_many_as_fit(void) {
    for (uint32_t index = 0; index < RELBOOK_SYSTEMS; index++) {
        char name[NAME_BYTES];
        (void)snprintf(name, sizeof name, "part%u", (unsigned)(index % 100u));
        if (!relbook_story_runs(HERE, name, FOUND, 0)) return false;
    }
    return true;
}

static void t_one_system_too_many_is_not_taken_and_nothing_is_forgotten(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, find_as_many_as_fit());
    CHECK(test, found_changes_nothing(FOUND));
    CHECK(test, relbook_story_pair(HERE, "till") == NULL);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "part0"), FOUND);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "part63"), FOUND);
}

static void t_a_digest_of_zeros_says_nothing(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, found_changes_nothing(0));
    CHECK(test, goes_live(1));
    CHECK(test, found_changes_nothing(0));
}

static void t_after_the_starter_went_back_the_release_is_stopped(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, relbook_story_went_back(HERE, 1, 3));
    CHECK(test, relbook_story_said(1, RELEASE_TAKEN_BACK, RELEASE_THE_GUARD));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), 1);
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 1);
    CHECK(test, relbook_story_guard(1));
    CHECK(test, relbook_story_went_back(HERE, 1, 3));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_ENDED), 0);
    relbook_story again = relbook_story_of(2, relbook_story_usual);
    again.after = 3;
    again.approval = 0;
    CHECK(test, relbook_story_order(&again));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_WAS_STOPPED);
}

static void t_a_way_back_by_hand_bars_nothing(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, found(1));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), 1);
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 0);
}

static void t_the_starter_went_back_under_a_running_release(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, relbook_story_begin(2, relbook_story_usual));
    CHECK(test, relbook_story_went_back(HERE, 1, 0));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_BELOW_WAS_STOPPED);
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), 1);
}

static void t_another_way_back_is_not_that_of_the_release(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, relbook_story_went_back(HERE, 1, 70));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), 1);
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 0);
}

static void the_old_yes_moves_nothing(ctest_t *test) {
    release_agreed late = {.release = 1, .project = HERE, .number = 60, .person = RELBOOK_STORY_BEN, .step = 4, .what = RELEASE_ACT};
    CHECK_EQ_U64(test, relbook_may_agree(relbook_bench_book(), &late), RELBOOK_ANOTHER_ROUND);
    CHECK(test, relbook_bench_step(RELBOOK_BENCH_AGREED, &late, sizeof late));
    CHECK_EQ_U64(test, relbook_story_row(1)->agreed_step, 0);
    CHECK(test, relbook_story_tick(DAY));
    CHECK(test, relbook_story_answer(1, 1, RELEASE_JUDGED_NOT_WORSE));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK_EQ_U64(test, relbook_story_row(1)->told_why, RELEASE_BASE_CHANGED);
}

static void t_above_another_version_a_yes_is_asked_for_again(ctest_t *test) {
    release_yes_wanted wanted;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    CHECK(test, relbook_story_yes(1, 4, 59, RELEASE_ACT));
    CHECK(test, found(FOUND));
    CHECK_EQ_U64(test, relbook_story_row(1)->agreed_step, 0);
    the_old_yes_moves_nothing(test);
    CHECK(test, relbook_bench_last(RELBOOK_BENCH_YES_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.round, 1);
    CHECK_EQ_U64(test, wanted.why, RELEASE_BASE_CHANGED);
    CHECK(test, relbook_story_yes(1, 4, 61, RELEASE_ACT));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
}

static void t_a_judgement_above_another_version_is_void(ctest_t *test) {
    release_figures late;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    CHECK(test, relbook_story_tick(DAY));
    late = relbook_story_figures(1, 500, RELEASE_JUDGED_NOT_WORSE);
    CHECK(test, found(FOUND));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_NOT_ASKED);
    CHECK(test, relbook_story_tick(DAY));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_ASKED_WORDS);
    CHECK(test, relbook_story_send(&late));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_ASKED_WORDS);
    CHECK_EQ_U64(test, relbook_story_row(1)->step_compared, 0);
}

static void t_the_starter_went_back_to_a_stopped_version(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, goes_live(2));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, relbook_story_went_back(HERE, 3, 4));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_ENDED), 1);
    CHECK_EQ_U64(test, relbook_story_result(2), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), 3);
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 2);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_story_served(HERE, "till"), 1);
    CHECK(test, relbook_bench_refolds());
}

CTEST_SUITE("relbook_found",
            {"the_starter_went_back_to_a_stopped_version",
             t_the_starter_went_back_to_a_stopped_version},
            {"a_way_back_by_hand_bars_nothing", t_a_way_back_by_hand_bars_nothing},
            {"an_order_starts_from_what_was_found", t_an_order_starts_from_what_was_found},
            {"the_first_word_of_a_system_makes_it", t_the_first_word_of_a_system_makes_it},
            {"finding_what_is_live_changes_no_byte", t_finding_what_is_live_changes_no_byte},
            {"both_versions_of_a_running_release_are_known", t_both_versions_of_a_running_release_are_known},
            {"a_stopped_version_stays_stopped_when_it_is_found", t_a_stopped_version_stays_stopped_when_it_is_found},
            {"a_waiting_order_from_the_old_version_ends_at_once", t_a_waiting_order_from_the_old_version_ends_at_once},
            {"an_order_that_a_freeze_holds_ends_when_its_version_is_gone",
             t_an_order_that_a_freeze_holds_ends_when_its_version_is_gone},
            {"a_running_release_goes_on_above_what_was_found", t_a_running_release_goes_on_above_what_was_found},
            {"a_way_back_leads_to_what_was_found_and_not_past_it", t_a_way_back_leads_to_what_was_found_and_not_past_it},
            {"a_live_release_is_over_when_another_version_is_found", t_a_live_release_is_over_when_another_version_is_found},
            {"one_system_too_many_is_not_taken_and_nothing_is_forgotten",
             t_one_system_too_many_is_not_taken_and_nothing_is_forgotten},
            {"a_digest_of_zeros_says_nothing", t_a_digest_of_zeros_says_nothing},
            {"after_the_starter_went_back_the_release_is_stopped", t_after_the_starter_went_back_the_release_is_stopped},
            {"the_starter_went_back_under_a_running_release", t_the_starter_went_back_under_a_running_release},
            {"another_way_back_is_not_that_of_the_release", t_another_way_back_is_not_that_of_the_release},
            {"above_another_version_a_yes_is_asked_for_again", t_above_another_version_a_yes_is_asked_for_again},
            {"a_judgement_above_another_version_is_void", t_a_judgement_above_another_version_is_void})
