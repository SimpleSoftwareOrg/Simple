#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/relbook/tests/relbook_story.h"

enum { ASKER = RELBOOK_STORY_ASKER, DAY = RELBOOK_STORY_DAY, OTHERS = 2000, SHADOWS = RELBOOK_BARRED + 6 };

static bool ordered_again(uint64_t release, uint64_t like, uint64_t approval) {
    relbook_story again = relbook_story_of(release, relbook_story_usual);
    again.after = (like % 200u + 2u) & UINT8_MAX;
    again.approval = approval;
    return relbook_story_order(&again) && relbook_story_row(release) != NULL;
}

static bool goes_live(uint64_t release) {
    return relbook_story_at_a_tenth(release, relbook_story_usual) && relbook_story_tick(DAY) &&
           relbook_story_answer(release, 1, RELEASE_JUDGED_NOT_WORSE) && relbook_story_result(release) == RELEASE_LIVE;
}

static void t_sent_back_the_person_has_the_old_version(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_story_has("till", ASKER, 0));
    CHECK(test, relbook_story_stop(1, RELEASE_SEND_BACK));
    CHECK(test, !relbook_story_has("till", ASKER, 0));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_SENT_BACK);
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_STOPPED), 0);
    CHECK_EQ_U64(test, relbook_bench_book()->count, 0);
}

static void t_the_guard_ends_it_and_says_why(ctest_t *test) {
    const relbook_ended *entry;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    CHECK(test, relbook_story_guard(1));
    entry = relbook_end_of(relbook_bench_book(), RELBOOK_STORY_PROJECT, 1);
    CHECK(test, entry != NULL);
    CHECK_EQ_U64(test, entry->end.result, RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, entry->end.reason, RELEASE_THE_GUARD);
    CHECK_EQ_U64(test, entry->stopped.reason, RELEASE_BY_DIFFERENCE);
    CHECK_EQ_U64(test, entry->stopped.sequence, 77);
    CHECK_EQ_U64(test, entry->stage, RELEASE_A_SHARE);
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
    CHECK(test, !relbook_story_has("till", ASKER, 0));
}

static void t_a_stop_needs_a_name_or_the_factory(ctest_t *test) {
    release_stop_asked stop = {.release = 1, .project = RELBOOK_STORY_PROJECT, .from_whom = RELEASE_FROM_PERSON, .why = RELEASE_STOP};
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_bench_step(RELBOOK_BENCH_STOP_ASKED, &stop, sizeof stop));
    CHECK(test, relbook_story_row(1) != NULL);
    stop.from_whom = RELEASE_FROM_FACTORY;
    CHECK(test, relbook_bench_step(RELBOOK_BENCH_STOP_ASKED, &stop, sizeof stop));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_story_reason(1), RELEASE_A_WORD);
}

static void only_a_later_word_brings_it_back(ctest_t *test) {
    CHECK(test, !ordered_again(4, 1, 0));
    CHECK(test, !ordered_again(5, 1, 101));
    CHECK(test, !ordered_again(6, 1, 109));
    CHECK_EQ_U64(test, relbook_story_reason(6), RELEASE_WAS_STOPPED);
    CHECK(test, ordered_again(7, 1, 110));
}

static void t_a_stopped_version_does_not_return_with_the_next_order(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, ordered_again(2, 1, 109));
    CHECK(test, relbook_story_begin(3, relbook_story_usual) == false);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_result(2), RELEASE_REFUSED);
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_WAS_STOPPED);
    CHECK(test, relbook_story_row(3) != NULL);
    CHECK_EQ_U64(test, relbook_story_row(3)->asked, RELBOOK_ASKED_READY);
    only_a_later_word_brings_it_back(test);
}

static bool stop_many(void) {
    for (uint64_t release = 1; release <= SHADOWS; release++) {
        relbook_story story = relbook_story_of(release, relbook_story_usual);
        if (!relbook_story_order(&story) || !relbook_story_stop(release, RELEASE_STOP)) return false;
    }
    return true;
}

static void t_a_version_that_was_stopped_long_ago_does_not_return_either(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, stop_many());
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, RELBOOK_BARRED);
    CHECK_EQ_U64(test, relbook_story_result(1), 0);
    CHECK(test, !ordered_again(SHADOWS + 1, 1, 0));
    CHECK(test, !ordered_again(SHADOWS + 2, 1, 101));
    CHECK(test, !ordered_again(SHADOWS + 3, 6, 106));
    CHECK(test, !ordered_again(SHADOWS + 4, 90, 0));
    CHECK_EQ_U64(test, relbook_story_reason(SHADOWS + 4), RELEASE_WAS_STOPPED);
    CHECK(test, ordered_again(SHADOWS + 5, 1, 300));
    CHECK(test, relbook_bench_refolds());
}

static void t_the_version_before_is_live_again_after_a_way_back(ctest_t *test) {
    relbook_service service;
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, goes_live(2));
    CHECK(test, relbook_story_live_for_one(3, relbook_story_usual));
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
    CHECK(test, relbook_story_stop(3, RELEASE_SEND_BACK));
    CHECK(test, relbook_share(relbook_bench_book(), RELBOOK_STORY_PROJECT, core_str_from_cstr("till"), &service));
    CHECK_EQ_U64(test, service.share.release, 2);
    CHECK(test, service.share.all);
    CHECK_EQ_U64(test, service.new_digest[0], 4);
    CHECK(test, relbook_story_stop(2, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_result(2), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
}

static bool two_orders(uint8_t before_of_the_second) {
    relbook_story second = relbook_story_of(2, relbook_story_usual);
    second.before = before_of_the_second;
    return relbook_bench_open() && relbook_story_at_a_tenth(1, relbook_story_usual) && relbook_story_order(&second) &&
           relbook_story_stage(2) == RELEASE_NOT_BEGUN;
}

static void t_a_waiting_order_brings_no_stopped_version_back(ctest_t *test) {
    CHECK(test, two_orders(3));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_result(2), RELEASE_REFUSED);
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_FROM_ANOTHER_VERSION);
    CHECK_EQ_U64(test, relbook_bench_book()->count, 0);
    CHECK(test, relbook_story_begin(3, relbook_story_usual));
}

static void t_a_waiting_order_takes_no_live_version_away(ctest_t *test) {
    CHECK(test, two_orders(1));
    CHECK(test, relbook_story_tick(DAY));
    CHECK(test, relbook_story_answer(1, 1, RELEASE_JUDGED_NOT_WORSE));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_FROM_ANOTHER_VERSION);
    CHECK_EQ_U64(test, relbook_story_others("till"), OTHERS);
    CHECK(test, relbook_story_begin(3, relbook_story_usual));
}

static void t_a_way_back_that_failed_is_kept(ctest_t *test) {
    release_ended failed = {.release = 1, .project = RELBOOK_STORY_PROJECT, .result = RELEASE_WAY_BACK_FAILED};
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_bench_fold(RELBOOK_BENCH_ENDED, &failed, sizeof failed));
    CHECK(test, relbook_story_row(1) != NULL);
    CHECK(test, relbook_story_guard(1));
    CHECK(test, relbook_bench_fold(RELBOOK_BENCH_ENDED, &failed, sizeof failed));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_WAY_BACK_FAILED);
}

static bool only_fold_it(uint16_t kind, const void *event, uint32_t length) {
    return relbook_bench_fold(kind, event, length) && relbook_story_row(1) == NULL && relbook_story_others("till") == 0u;
}

static bool no_stored_event_moves_it(uint16_t step, uint8_t stage) {
    release_moved moved = {.release = 1, .project = RELBOOK_STORY_PROJECT, .share = RELEASE_WHOLE, .step = step, .stage = stage, .by_whom = RELEASE_BY_PERSON};
    release_yes_wanted wanted = {.release = 1, .project = RELBOOK_STORY_PROJECT, .step = step, .reach = RELEASE_REACH_ALL};
    release_ended live = {.release = 1, .project = RELBOOK_STORY_PROJECT, .result = RELEASE_LIVE};
    return only_fold_it(RELBOOK_BENCH_MOVED, &moved, sizeof moved) && only_fold_it(RELBOOK_BENCH_ENDED, &live, sizeof live) &&
           only_fold_it(RELBOOK_BENCH_YES_WANTED, &wanted, sizeof wanted);
}

static bool no_input_moves_it(uint16_t step) {
    release_figures figures = {.release = 1, .project = RELBOOK_STORY_PROJECT, .step = step, .ready = 1, .judged = RELEASE_JUDGED_NOT_WORSE, .named = 1};
    bool taken = relbook_story_send(&figures) && relbook_story_yes(1, step, 900u + step, RELEASE_ACT) &&
                 relbook_story_found(1, ASKER) && relbook_story_copy_until(1, INT64_MAX) && relbook_story_tick(DAY);
    taken = taken && relbook_story_freeze(0, RELEASE_FROZEN_BY_FACTORY, 0) && relbook_bench_restart();
    return taken && relbook_story_row(1) == NULL && relbook_story_others("till") == 0u;
}

static bool bring_to(uint32_t stage) {
    if (!relbook_bench_open()) return false;
    if (stage == RELEASE_NOT_BEGUN) return relbook_story_begin(1, "relplan 1\nend\n") || relbook_story_result(1) == RELEASE_REFUSED;
    if (stage == RELEASE_SHADOW) return relbook_story_begin(1, relbook_story_usual);
    if (stage == RELEASE_ONE_PERSON) return relbook_story_live_for_one(1, relbook_story_usual);
    return stage == RELEASE_A_SHARE ? relbook_story_at_a_tenth(1, relbook_story_usual) : goes_live(1);
}

static void t_no_event_makes_the_rules_weaker(ctest_t *test) {
    static const uint8_t stages[] = {RELEASE_NOT_BEGUN, RELEASE_SHADOW, RELEASE_ONE_PERSON, RELEASE_A_SHARE, RELEASE_TO_ALL};
    for (uint32_t index = 0; index < 2u * sizeof stages; index++) {
        uint8_t why = index % 2u == 0u ? RELEASE_STOP : RELEASE_SEND_BACK;
        CHECK(test, bring_to(stages[index / 2u]));
        CHECK(test, relbook_story_stop(1, why));
        for (uint16_t step = 1; step <= 5u; step++) {
            CHECK(test, no_stored_event_moves_it(step, (step + 1u) & UINT8_MAX));
            CHECK(test, no_input_moves_it(step));
        }
    }
}

static void t_a_live_end_counts_only_for_all_users(ctest_t *test) {
    release_ended live = {.release = 1, .project = RELBOOK_STORY_PROJECT, .result = RELEASE_LIVE};
    release_moved leap = {.release = 1, .project = RELBOOK_STORY_PROJECT, .share = RELEASE_WHOLE,
                           .step = 4, .stage = RELEASE_TO_ALL, .by_whom = RELEASE_BY_PLAN};
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_bench_fold(RELBOOK_BENCH_ENDED, &live, sizeof live));
    CHECK(test, relbook_bench_fold(RELBOOK_BENCH_MOVED, &leap, sizeof leap));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
    CHECK_EQ_U64(test, relbook_story_others("till"), 0);
}

static bool order_of(uint64_t release, uint8_t before, uint8_t after) {
    relbook_story story = relbook_story_of(release, relbook_story_usual);
    story.before = before;
    story.after = after;
    story.approval_what = RELEASE_NO_YES;
    story.approval = 0;
    return relbook_story_order(&story);
}

static void no_order_starts_from_three(ctest_t *test) {
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, order_of(2, 3, 4));
    CHECK_EQ_U64(test, relbook_story_result(2), RELEASE_REFUSED);
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_FROM_ANOTHER_VERSION);
    CHECK_EQ_U64(test, relbook_story_served(RELBOOK_STORY_PROJECT, "till"), 1);
    CHECK(test, order_of(3, 1, 4));
    CHECK(test, relbook_story_ready(3));
}

static void t_no_order_starts_from_a_stopped_version(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    no_order_starts_from_three(test);
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    no_order_starts_from_three(test);
}

static void t_after_a_way_back_an_order_starts_from_what_came_back(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_at_a_tenth(1, relbook_story_usual));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, order_of(2, 77, 5));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_FROM_ANOTHER_VERSION);
    CHECK(test, order_of(3, 1, 5));
    CHECK(test, relbook_story_ready(3));
}

static void t_without_a_known_version_no_order_starts_from_a_stopped_one(ctest_t *test) {
    relbook_story first = relbook_story_of(1, relbook_story_usual);
    first.before = 0;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&first));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, relbook_story_pair(RELBOOK_STORY_PROJECT, "till") == NULL);
    CHECK(test, order_of(2, 3, 4));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_FROM_ANOTHER_VERSION);
    CHECK(test, order_of(3, 1, 4));
    CHECK(test, relbook_story_ready(3));
}

static bool ended_at(uint32_t place, uint64_t release, uint8_t result, uint8_t reason) {
    const release_ended *end = &relbook_bench_book()->ended[place].end;
    return end->release == release && end->result == result && end->reason == reason;
}

static void both_are_gone(ctest_t *test, uint8_t result, uint8_t reason) {
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_ENDED), 2);
    CHECK(test, relbook_story_said(1, result, reason));
    CHECK(test, ended_at(0, 2, RELEASE_TAKEN_BACK, RELEASE_BELOW_WAS_STOPPED));
    CHECK_EQ_U64(test, relbook_story_result(1), result);
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 1);
    CHECK_EQ_U64(test, relbook_bench_book()->bars[0].digest[0], 3);
    CHECK_EQ_U64(test, relbook_story_served(RELBOOK_STORY_PROJECT, "till"), 1);
    CHECK_EQ_U64(test, relbook_bench_book()->count, 0);
}

static bool next_runs_above(void) {
    return relbook_bench_open() && goes_live(1) && relbook_story_begin(2, relbook_story_usual);
}

static void t_the_live_release_is_stopped_while_the_next_one_runs(ctest_t *test) {
    CHECK(test, next_runs_above());
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    both_are_gone(test, RELEASE_TAKEN_BACK, RELEASE_A_WORD);
    CHECK(test, order_of(3, 1, 3));
    CHECK_EQ_U64(test, relbook_story_reason(3), RELEASE_WAS_STOPPED);
    CHECK(test, order_of(4, 1, 4));
    CHECK(test, relbook_story_ready(4));
    CHECK(test, relbook_bench_refolds());
}

static void t_the_guard_or_a_send_back_ends_both_too(ctest_t *test) {
    CHECK(test, next_runs_above());
    CHECK(test, relbook_story_guard(1));
    both_are_gone(test, RELEASE_TAKEN_BACK, RELEASE_THE_GUARD);
    CHECK(test, next_runs_above());
    CHECK(test, relbook_story_stop(1, RELEASE_SEND_BACK));
    both_are_gone(test, RELEASE_SENT_BACK, RELEASE_A_WORD);
    CHECK(test, relbook_bench_refolds());
}

static void t_a_waiting_order_does_not_slip_in_between(ctest_t *test) {
    CHECK(test, next_runs_above());
    CHECK(test, order_of(3, 3, 5));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_reason(3), RELEASE_FROM_ANOTHER_VERSION);
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_MOVED), 0);
    CHECK_EQ_U64(test, relbook_story_served(RELBOOK_STORY_PROJECT, "till"), 1);
}

static void t_a_stop_that_lost_its_answer_is_carried_out_at_the_start(ctest_t *test) {
    release_stop_asked stop = {.release = 1, .project = RELBOOK_STORY_PROJECT, .person = RELBOOK_STORY_BEN,
                               .from_whom = RELEASE_FROM_PERSON, .why = RELEASE_STOP};
    CHECK(test, next_runs_above());
    CHECK(test, relbook_bench_fold(RELBOOK_BENCH_STOP_ASKED, &stop, sizeof stop));
    CHECK(test, relbook_bench_restart());
    both_are_gone(test, RELEASE_TAKEN_BACK, RELEASE_A_WORD);
}

static void t_a_stop_of_what_nobody_runs_any_more_bars_its_version(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, goes_live(2));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, relbook_story_said(1, RELEASE_NOT_STOPPED, RELEASE_A_WORD));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK_EQ_U64(test, relbook_story_result(2), RELEASE_LIVE);
    CHECK_EQ_U64(test, relbook_story_served(RELBOOK_STORY_PROJECT, "till"), 4);
    CHECK(test, order_of(3, 4, 3));
    CHECK_EQ_U64(test, relbook_story_reason(3), RELEASE_WAS_STOPPED);
}

static bool two_are_live(void) {
    return relbook_bench_open() && goes_live(1) && goes_live(2);
}

static void the_first_version_is_served_again(ctest_t *test, uint8_t result, uint8_t reason) {
    CHECK_EQ_U64(test, relbook_story_served(RELBOOK_STORY_PROJECT, "till"), 1);
    CHECK_EQ_U64(test, relbook_story_result(1), result);
    CHECK_EQ_U64(test, relbook_story_reason(1), reason);
    CHECK_EQ_U64(test, relbook_story_result(2), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 2);
    CHECK(test, relbook_bench_refolds());
}

static void t_a_way_back_does_not_end_at_a_stopped_version(ctest_t *test) {
    CHECK(test, two_are_live());
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, relbook_story_guard(2));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_ENDED), 2);
    the_first_version_is_served_again(test, RELEASE_TAKEN_BACK, RELEASE_A_WORD);
    CHECK(test, two_are_live());
    CHECK(test, relbook_story_guard(1));
    CHECK(test, relbook_story_stop(2, RELEASE_STOP));
    the_first_version_is_served_again(test, RELEASE_TAKEN_BACK, RELEASE_THE_GUARD);
    CHECK(test, two_are_live());
    CHECK(test, relbook_story_guard(2));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    the_first_version_is_served_again(test, RELEASE_TAKEN_BACK, RELEASE_A_WORD);
}

static const char waits_with_all[] =
    "relplan 1\nstep shadow answers 200\nstep person\nstep share 10% wait 1d good\nstep all wait 7d\nend\n";

static bool the_next_is_with_all(void) {
    return relbook_bench_open() && goes_live(1) && relbook_story_at_a_tenth(2, waits_with_all) && relbook_story_tick(DAY) &&
           relbook_story_answer(2, 1, RELEASE_JUDGED_NOT_WORSE) && relbook_story_stage(2) == RELEASE_TO_ALL;
}

static void t_a_late_stop_leaves_the_release_that_all_have(ctest_t *test) {
    CHECK(test, the_next_is_with_all());
    CHECK(test, relbook_story_guard(1));
    CHECK(test, relbook_story_said(1, RELEASE_NOT_STOPPED, RELEASE_THE_GUARD));
    CHECK_EQ_U64(test, relbook_story_stage(2), RELEASE_TO_ALL);
    CHECK_EQ_U64(test, relbook_story_others("till"), OTHERS);
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 1);
    CHECK_EQ_U64(test, relbook_bench_book()->bars[0].digest[0], 3);
    CHECK(test, relbook_story_guard(2));
    the_first_version_is_served_again(test, RELEASE_TAKEN_BACK, RELEASE_THE_GUARD);
}

static bool one_more_is_live(uint32_t number) {
    static const char tenth[] = "relplan 1\nstep person\nstep share 10%\nstep all\nend\n";
    char name[] = "s00";
    relbook_story story = relbook_story_of(number, tenth);
    name[1] = (char)('0' + number / 10u);
    name[2] = (char)('0' + number % 10u);
    story.system = name;
    story.way = RELEASE_AS_SWITCH;
    story.before = 1;
    story.after = 2;
    return relbook_story_order(&story) && relbook_story_found(number, ASKER) && relbook_story_yes(number, 2, 100u + number, RELEASE_PRESS) &&
           relbook_story_yes(number, 3, 200u + number, RELEASE_PRESS) && relbook_story_result(number) == RELEASE_LIVE;
}

static bool all_systems_are_stopped_unanswered(void) {
    bool held = relbook_bench_open();
    for (uint32_t number = 1; number <= RELBOOK_SYSTEMS; number++) held = held && one_more_is_live(number);
    for (uint32_t number = 1; number <= RELBOOK_SYSTEMS; number++) {
        release_stopped stopped = {.release = number, .project = RELBOOK_STORY_PROJECT, .reason = RELEASE_BY_REQUEST};
        held = held && relbook_bench_fold(RELBOOK_BENCH_STOPPED, &stopped, sizeof stopped);
    }
    return held;
}

static void t_more_stops_than_one_step_may_answer_take_two(ctest_t *test) {
    CHECK(test, all_systems_are_stopped_unanswered());
    CHECK(test, relbook_bench_restart());
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_ENDED), RELBOOK_SYSTEMS - 1);
    CHECK_EQ_U64(test, relbook_bench_wake_s(), 1);
    CHECK(test, relbook_story_tick(1));
    CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_ENDED), 1);
    CHECK_EQ_U64(test, relbook_bench_wake_s(), 0);
    CHECK_EQ_U64(test, relbook_story_served(RELBOOK_STORY_PROJECT, "s64"), 1);
    CHECK(test, relbook_bench_refolds());
}

static void t_a_stop_of_an_unknown_release_is_answered(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_stop(9, RELEASE_STOP));
    CHECK(test, relbook_story_said(9, RELEASE_NOT_STOPPED, RELEASE_NO_SUCH_VERSION));
    CHECK(test, relbook_story_guard(9));
    CHECK(test, relbook_story_said(9, RELEASE_NOT_STOPPED, RELEASE_NO_SUCH_VERSION));
    CHECK_EQ_U64(test, relbook_bench_book()->ended_count, 0);
}

static void t_a_stop_of_a_live_release_without_a_name_is_answered(ctest_t *test) {
    release_stop_asked nameless = {.release = 1, .project = RELBOOK_STORY_PROJECT, .from_whom = RELEASE_FROM_PERSON, .why = RELEASE_STOP};
    CHECK(test, relbook_bench_open());
    CHECK(test, goes_live(1));
    CHECK(test, relbook_bench_step(RELBOOK_BENCH_STOP_ASKED, &nameless, sizeof nameless));
    CHECK(test, relbook_story_said(1, RELEASE_NOT_STOPPED, RELEASE_WITHOUT_PERSON));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_LIVE);
    CHECK(test, relbook_story_guard(1));
    CHECK(test, relbook_story_guard(1));
    CHECK(test, relbook_story_said(1, RELEASE_NOT_STOPPED, RELEASE_THE_GUARD));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
}

CTEST_SUITE("relbook_end", {"sent_back_the_person_has_the_old_version", t_sent_back_the_person_has_the_old_version},
            {"the_guard_ends_it_and_says_why", t_the_guard_ends_it_and_says_why},
            {"a_stop_needs_a_name_or_the_factory", t_a_stop_needs_a_name_or_the_factory},
            {"a_stopped_version_does_not_return_with_the_next_order", t_a_stopped_version_does_not_return_with_the_next_order},
            {"a_version_that_was_stopped_long_ago_does_not_return_either",
             t_a_version_that_was_stopped_long_ago_does_not_return_either},
            {"the_version_before_is_live_again_after_a_way_back", t_the_version_before_is_live_again_after_a_way_back},
            {"a_waiting_order_brings_no_stopped_version_back", t_a_waiting_order_brings_no_stopped_version_back},
            {"a_waiting_order_takes_no_live_version_away", t_a_waiting_order_takes_no_live_version_away},
            {"a_way_back_that_failed_is_kept", t_a_way_back_that_failed_is_kept},
            {"no_event_makes_the_rules_weaker", t_no_event_makes_the_rules_weaker},
            {"a_live_end_counts_only_for_all_users", t_a_live_end_counts_only_for_all_users},
            {"no_order_starts_from_a_stopped_version", t_no_order_starts_from_a_stopped_version},
            {"after_a_way_back_an_order_starts_from_what_came_back", t_after_a_way_back_an_order_starts_from_what_came_back},
            {"without_a_known_version_no_order_starts_from_a_stopped_one",
             t_without_a_known_version_no_order_starts_from_a_stopped_one},
            {"the_guard_or_a_send_back_ends_both_too", t_the_guard_or_a_send_back_ends_both_too},
            {"the_live_release_is_stopped_while_the_next_one_runs", t_the_live_release_is_stopped_while_the_next_one_runs},
            {"a_waiting_order_does_not_slip_in_between", t_a_waiting_order_does_not_slip_in_between},
            {"a_stop_that_lost_its_answer_is_carried_out_at_the_start",
             t_a_stop_that_lost_its_answer_is_carried_out_at_the_start},
            {"a_stop_of_what_nobody_runs_any_more_bars_its_version", t_a_stop_of_what_nobody_runs_any_more_bars_its_version},
            {"a_way_back_does_not_end_at_a_stopped_version", t_a_way_back_does_not_end_at_a_stopped_version},
            {"a_late_stop_leaves_the_release_that_all_have", t_a_late_stop_leaves_the_release_that_all_have},
            {"more_stops_than_one_step_may_answer_take_two", t_more_stops_than_one_step_may_answer_take_two},
            {"a_stop_of_an_unknown_release_is_answered", t_a_stop_of_an_unknown_release_is_answered},
            {"a_stop_of_a_live_release_without_a_name_is_answered", t_a_stop_of_a_live_release_without_a_name_is_answered})
