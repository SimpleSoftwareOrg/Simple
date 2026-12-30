#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_book/run_book.h"

static run_ledger_book rules_book;

static void t_can_matches_the_table(ctest_t *test) {
    static const unsigned char expected[10][8] = {
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 1, 0, 0, 0, 0, 0},
        {0, 0, 1, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 1, 1, 1, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 1, 1, 0, 0},
        {0, 0, 0, 0, 1, 1, 0, 0},
        {0, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 1, 0, 0},
    };
    for (uint32_t phase = 0; phase < 10u; phase++) {
        for (uint32_t verb = 0; verb < 8u; verb++) {
            static run_ledger_row row;
            (void)memset(&row, 0, sizeof row);
            row.phase = phase & UINT8_MAX;
            row.base[0] = 'a';
            CHECK_EQ_U64(test, run_ledger_can(&row, verb & UINT8_MAX), expected[phase][verb]);
        }
    }
}

static void t_can_edges(ctest_t *test) {
    static run_ledger_row row;
    (void)memset(&row, 0, sizeof row);
    CHECK(test, !run_ledger_can(NULL, RUN_VERB_STOP));
    row.phase = RUN_PHASE_PREPARING;
    CHECK(test, run_ledger_can(&row, RUN_VERB_STOP));
    row.base[0] = 'a';
    CHECK(test, run_ledger_can(&row, RUN_VERB_STOP));
    row.phase = RUN_PHASE_READY;
    row.verdict = RUN_PATCH_EMPTY;
    CHECK(test, !run_ledger_can(&row, RUN_VERB_PUBLISH));
    row.verdict = RUN_PATCH_GOOD;
    CHECK(test, run_ledger_can(&row, RUN_VERB_PUBLISH));
    CHECK(test, !run_ledger_can(&row, RUN_VERB_STOP));
    CHECK(test, run_ledger_can(&row, RUN_VERB_DISCARD));
    CHECK(test, run_ledger_can(&row, RUN_VERB_RETRY));
}

static uint8_t claims_of(uint8_t phase, uint8_t verdict, uint32_t pull) {
    static run_ledger_row row;
    row = (run_ledger_row){.run_id = 1, .phase = phase, .verdict = verdict, .pull = pull};
    return run_ledger_claims(&row);
}

static void t_the_claims_are_where_the_run_brought_them(ctest_t *test) {
    CHECK_EQ_U64(test, claims_of(RUN_PHASE_READY, RUN_PATCH_GOOD, 0), RUN_SAID_CLAIMS_NEXT);
    CHECK_EQ_U64(test, claims_of(RUN_PHASE_PUBLISHING, RUN_PATCH_GOOD, 0), RUN_SAID_CLAIMS_NEXT);
    CHECK_EQ_U64(test, claims_of(RUN_PHASE_PUBLISHED, RUN_PATCH_GOOD, 912), RUN_SAID_CLAIMS_PULL);
    CHECK_EQ_U64(test, claims_of(RUN_PHASE_DISCARDING, RUN_PATCH_GOOD, 912), RUN_SAID_CLAIMS_PULL);
    CHECK_EQ_U64(test, claims_of(RUN_PHASE_DISCARDED, RUN_PATCH_GOOD, 912), RUN_SAID_CLAIMS_PULL);
    CHECK_EQ_U64(test, claims_of(RUN_PHASE_DISCARDED, RUN_PATCH_GOOD, 0), RUN_SAID_CLAIMS_ALONE);
    CHECK_EQ_U64(test, claims_of(RUN_PHASE_READY, RUN_PATCH_EMPTY, 0), RUN_SAID_CLAIMS_ALONE);
    CHECK_EQ_U64(test, claims_of(RUN_PHASE_READY, RUN_PATCH_TOO_LARGE, 0), RUN_SAID_CLAIMS_ALONE);
    CHECK_EQ_U64(test, claims_of(RUN_PHASE_FAILED, RUN_PATCH_GOOD, 0), RUN_SAID_CLAIMS_ALONE);
    CHECK_EQ_U64(test, run_ledger_claims(NULL), RUN_SAID_CLAIMS_ALONE);
}

static void t_a_publish_refused_for_good_is_not_offered_again(ctest_t *test) {
    static const uint8_t stages[] = {RUN_STAGE_NONE, RUN_STAGE_PUBLISH, RUN_STAGE_DISCARD};
    static run_ledger_row row;
    (void)memset(&row, 0, sizeof row);
    row.phase = RUN_PHASE_READY;
    for (size_t index = 0; index < sizeof stages; index++) {
        row.stage = stages[index];
        row.refused = 0;
        CHECK(test, run_ledger_can(&row, RUN_VERB_PUBLISH));
        row.refused = RUN_WHY_SECRET;
        CHECK(test, !run_ledger_can(&row, RUN_VERB_PUBLISH));
        CHECK(test, run_ledger_can(&row, RUN_VERB_DISCARD) && run_ledger_can(&row, RUN_VERB_RETRY));
        CHECK_EQ_U64(test, run_ledger_claims(&row), RUN_SAID_CLAIMS_ALONE);
    }
}

static run_ledger_row ended_row(uint8_t cause, int32_t exit_code, uint8_t verdict) {
    return (run_ledger_row){.run_id = 9, .phase = RUN_PHASE_READY, .verdict = verdict, .outcome = RUN_AGENT_CRASHED,
                            .cause = cause, .exit_code = exit_code, .patch = {1}, .patch_bytes = 1};
}

static bool only_thrown_away_or_tried_again(const run_ledger_row *row) {
    if (run_ledger_can(row, RUN_VERB_PUBLISH)) return false;
    return run_ledger_can(row, RUN_VERB_DISCARD) && run_ledger_can(row, RUN_VERB_RETRY);
}

static void t_a_run_whose_agent_never_started_cannot_be_published(ctest_t *test) {
    static const int32_t codes[] = {69, 75, 125};
    static run_ledger_row row;
    row = ended_row(RUN_AGENT_CAUSE_REFUSED, 0, RUN_PATCH_GOOD);
    CHECK(test, only_thrown_away_or_tried_again(&row));
    CHECK(test, run_ledger_may_follow(&row));
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        row = ended_row(RUN_AGENT_CAUSE_EXIT, codes[index], RUN_PATCH_GOOD);
        CHECK(test, only_thrown_away_or_tried_again(&row));
    }
    row = ended_row(RUN_AGENT_CAUSE_EXIT, 1, RUN_PATCH_GOOD);
    CHECK(test, run_ledger_can(&row, RUN_VERB_PUBLISH));
    row = ended_row(RUN_AGENT_CAUSE_NO_ANSWER, 76, RUN_PATCH_GOOD);
    CHECK(test, run_ledger_can(&row, RUN_VERB_PUBLISH));
}

static void t_docker_s_exit_after_work_is_not_a_run_that_never_started(ctest_t *test) {
    static run_ledger_row row;
    row = ended_row(RUN_AGENT_CAUSE_EXIT, 125, RUN_PATCH_GOOD);
    CHECK(test, !run_ledger_never_started(&row) && only_thrown_away_or_tried_again(&row));
    row.said = (run_ledger_said){.bytes = 90, .status = RUN_SAID_WHOLE};
    CHECK(test, run_ledger_never_started(&row));
    row.said.commands = 37;
    CHECK(test, !run_ledger_never_started(&row) && only_thrown_away_or_tried_again(&row));
    row.said.commands = 0;
    row.said.message = 1;
    CHECK(test, !run_ledger_never_started(&row));
}

static void t_readers_accept_null_and_empty(ctest_t *test) {
    (void)memset(&rules_book, 0, sizeof rules_book);
    CHECK(test, run_ledger_find(NULL, 1u) == NULL);
    CHECK(test, run_ledger_newest(NULL) == NULL);
    CHECK(test, run_ledger_live(NULL) == NULL);
    CHECK_EQ_U64(test, run_ledger_seconds(NULL, 1000000), 0u);
    CHECK(test, run_ledger_find(&rules_book, 1u) == NULL);
    CHECK(test, run_ledger_newest(&rules_book) == NULL);
    CHECK(test, run_ledger_live(&rules_book) == NULL);
}

static void t_readers_find_newest_and_live(ctest_t *test) {
    (void)memset(&rules_book, 0, sizeof rules_book);
    rules_book.used = 3u;
    rules_book.rows[0].run_id = 10u;
    rules_book.rows[0].phase = RUN_PHASE_READY;
    rules_book.rows[1].run_id = 11u;
    rules_book.rows[1].phase = RUN_PHASE_RUNNING;
    rules_book.rows[2].run_id = 12u;
    rules_book.rows[2].phase = RUN_PHASE_PREPARING;
    CHECK(test, run_ledger_find(&rules_book, 10u) == &rules_book.rows[0]);
    CHECK(test, run_ledger_find(&rules_book, 12u) == &rules_book.rows[2]);
    CHECK(test, run_ledger_find(&rules_book, 99u) == NULL);
    CHECK(test, run_ledger_newest(&rules_book) == &rules_book.rows[2]);
    CHECK(test, run_ledger_live(&rules_book) == &rules_book.rows[1]);
    rules_book.rows[1].phase = RUN_PHASE_DISCARDING;
    CHECK(test, run_ledger_live(&rules_book) == &rules_book.rows[2]);
    rules_book.rows[2].phase = RUN_PHASE_DISCARDED;
    CHECK(test, run_ledger_live(&rules_book) == NULL);
}

static void t_the_number_of_runs_is_one_unless_two_to_four_are_recorded(ctest_t *test) {
    static run_ledger_book book;
    CHECK_EQ_U64(test, run_ledger_limit(NULL), 1u);
    for (uint32_t held = 0; held < 7u; held++) {
        book.limit = held;
        CHECK_EQ_U64(test, run_ledger_limit(&book), held >= 2u && held <= 4u ? held : 1u);
    }
}

static void t_seconds_rounds_and_clamps(ctest_t *test) {
    static run_ledger_row row;
    (void)memset(&row, 0, sizeof row);
    CHECK_EQ_U64(test, run_ledger_seconds(&row, 5000000), 0u);
    row.asked_us = 1000000;
    CHECK_EQ_U64(test, run_ledger_seconds(&row, 0), 0u);
    CHECK_EQ_U64(test, run_ledger_seconds(&row, 999999), 0u);
    CHECK_EQ_U64(test, run_ledger_seconds(&row, 1000000), 0u);
    CHECK_EQ_U64(test, run_ledger_seconds(&row, 1999999), 0u);
    CHECK_EQ_U64(test, run_ledger_seconds(&row, 3500000), 2u);
    CHECK_EQ_U64(test, run_ledger_seconds(&row, 6999999), 5u);
    row.ended_us = 2500000;
    CHECK_EQ_U64(test, run_ledger_seconds(&row, 9999999), 1u);
    row.asked_us = 1;
    row.ended_us = INT64_MAX;
    CHECK_EQ_U64(test, run_ledger_seconds(&row, 0), UINT32_MAX);
    row.asked_us = 5000000;
    row.ended_us = 1000000;
    CHECK_EQ_U64(test, run_ledger_seconds(&row, 99999999), 0u);
}

static uint8_t ending(uint8_t outcome, uint8_t cause, uint8_t verdict) {
    static run_ledger_row row;
    row = (run_ledger_row){.phase = RUN_PHASE_READY, .outcome = outcome, .cause = cause, .verdict = verdict};
    return run_ledger_ending(&row);
}

static void t_an_ending_without_a_good_patch_has_its_kind(ctest_t *test) {
    CHECK_EQ_U64(test, ending(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST, RUN_PATCH_EMPTY), RUN_ENDING_LOST);
    CHECK_EQ_U64(test, ending(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_STOPPED, RUN_PATCH_EMPTY), RUN_ENDING_STOPPED);
    CHECK_EQ_U64(test, ending(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_SIGNAL, RUN_PATCH_LINK), RUN_ENDING_CRASHED);
    CHECK_EQ_U64(test, ending(RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL, RUN_PATCH_EMPTY), RUN_ENDING_TIMEOUT);
    CHECK_EQ_U64(test, ending(RUN_AGENT_QUOTA, RUN_AGENT_CAUSE_QUOTA, RUN_PATCH_EMPTY), RUN_ENDING_QUOTA);
    CHECK_EQ_U64(test, ending(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY), RUN_ENDING_FAILED);
    CHECK_EQ_U64(test, ending(RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE, RUN_PATCH_EMPTY), RUN_ENDING_EMPTY);
    CHECK_EQ_U64(test, ending(RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE, RUN_PATCH_LINK), RUN_ENDING_REFUSED);
}

static uint8_t ending_in(uint8_t phase) {
    static run_ledger_row row;
    row = (run_ledger_row){.phase = phase, .outcome = RUN_AGENT_CRASHED, .verdict = RUN_PATCH_EMPTY};
    return run_ledger_ending(&row);
}

static void t_a_good_patch_or_another_phase_is_no_ending(ctest_t *test) {
    CHECK_EQ_U64(test, run_ledger_ending(NULL), RUN_ENDING_NONE);
    CHECK_EQ_U64(test, ending_in(RUN_PHASE_FAILED), RUN_ENDING_NONE);
    CHECK_EQ_U64(test, ending_in(RUN_PHASE_DISCARDED), RUN_ENDING_NONE);
    CHECK_EQ_U64(test, ending_in(RUN_PHASE_READY), RUN_ENDING_CRASHED);
    CHECK_EQ_U64(test, ending(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST, RUN_PATCH_GOOD), RUN_ENDING_NONE);
}

static uint8_t unfinished(uint8_t phase, uint8_t outcome, uint8_t cause, uint8_t verdict) {
    static run_ledger_row row;
    row = (run_ledger_row){.phase = phase, .outcome = outcome, .cause = cause, .verdict = verdict};
    return run_ledger_unfinished(&row);
}

static void t_a_good_patch_of_an_agent_that_did_not_finish(ctest_t *test) {
    CHECK_EQ_U64(test, unfinished(RUN_PHASE_READY, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_GOOD), RUN_ENDING_CRASHED);
    CHECK_EQ_U64(test, unfinished(RUN_PHASE_READY, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST, RUN_PATCH_GOOD), RUN_ENDING_LOST);
    CHECK_EQ_U64(test, unfinished(RUN_PHASE_READY, RUN_AGENT_FAILED, RUN_AGENT_CAUSE_STOPPED, RUN_PATCH_GOOD), RUN_ENDING_STOPPED);
    CHECK_EQ_U64(test, unfinished(RUN_PHASE_READY, RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL, RUN_PATCH_GOOD), RUN_ENDING_TIMEOUT);
    CHECK_EQ_U64(test, unfinished(RUN_PHASE_READY, RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE, RUN_PATCH_GOOD), RUN_ENDING_NONE);
    CHECK_EQ_U64(test, unfinished(RUN_PHASE_READY, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY), RUN_ENDING_NONE);
    CHECK_EQ_U64(test, unfinished(RUN_PHASE_PUBLISHED, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_GOOD), RUN_ENDING_NONE);
    CHECK_EQ_U64(test, run_ledger_unfinished(NULL), RUN_ENDING_NONE);
}

static bool freed(uint8_t phase, uint8_t pull_state, uint8_t by_hand) {
    static run_ledger_row row;
    row = (run_ledger_row){.phase = phase, .pull_state = pull_state, .by_hand = by_hand};
    return run_ledger_freed(&row);
}

static void t_freed_means_by_the_factory_after_a_merge(ctest_t *test) {
    CHECK(test, freed(RUN_PHASE_DISCARDING, RUN_PULL_MERGED, 0) && freed(RUN_PHASE_DISCARDED, RUN_PULL_MERGED, 0));
    CHECK(test, !freed(RUN_PHASE_DISCARDED, RUN_PULL_MERGED, 1) && !freed(RUN_PHASE_DISCARDED, RUN_PULL_OPEN, 0));
    CHECK(test, !freed(RUN_PHASE_PUBLISHED, RUN_PULL_MERGED, 0) && !freed(RUN_PHASE_FAILED, RUN_PULL_MERGED, 0));
    CHECK(test, !run_ledger_freed(NULL));
}

static bool ran_out(uint8_t halt, uint8_t cause) {
    static run_ledger_row row;
    row = (run_ledger_row){.phase = RUN_PHASE_READY, .halt = halt, .cause = cause};
    return run_ledger_ran_out(&row);
}

static void t_only_a_run_stopped_by_its_limit_ran_out(ctest_t *test) {
    CHECK(test, ran_out(RUN_HALT_STEPS, RUN_AGENT_CAUSE_STOPPED));
    CHECK(test, !ran_out(RUN_HALT_STEPS, RUN_AGENT_CAUSE_WALL));
    CHECK(test, !ran_out(RUN_HALT_STEPS, RUN_AGENT_CAUSE_LOST));
    CHECK(test, !ran_out(RUN_HALT_PERSON, RUN_AGENT_CAUSE_STOPPED));
    CHECK(test, !run_ledger_ran_out(NULL));
}

static run_ledger_book places_book;

static uint64_t places_of_one(run_ledger_row row) {
    places_book = (run_ledger_book){.used = 1};
    row.run_id = 7;
    places_book.rows[0] = row;
    return run_ledger_places(&places_book);
}

static void t_each_button_is_a_place(ctest_t *test) {
    static const run_ledger_row running = {.phase = RUN_PHASE_RUNNING};
    static const run_ledger_row harvesting = {.phase = RUN_PHASE_HARVESTING};
    static const run_ledger_row good = {.phase = RUN_PHASE_READY, .verdict = RUN_PATCH_GOOD};
    static const run_ledger_row refused = {.phase = RUN_PHASE_READY, .verdict = RUN_PATCH_GOOD, .refused = RUN_WHY_SECRET};
    static const run_ledger_row published = {.phase = RUN_PHASE_PUBLISHED};
    static const run_ledger_row discarded = {.phase = RUN_PHASE_DISCARDED};
    static const run_ledger_row publishing = {.phase = RUN_PHASE_PUBLISHING};
    CHECK(test, places_of_one(running) != places_of_one(harvesting));
    CHECK(test, places_of_one(good) != places_of_one(refused));
    CHECK(test, places_of_one(published) != places_of_one(discarded));
    CHECK(test, places_of_one(discarded) != places_of_one(publishing));
}

static void t_the_patch_and_words_buttons_are_places(ctest_t *test) {
    static const run_ledger_row failed = {.phase = RUN_PHASE_FAILED};
    static const run_ledger_row patched = {.phase = RUN_PHASE_FAILED, .patch_bytes = 9, .patch = {1}};
    static const run_ledger_row worded = {.phase = RUN_PHASE_FAILED, .has_report = 1, .said = {.status = RUN_SAID_READING}};
    CHECK(test, places_of_one(failed) != places_of_one(patched));
    CHECK(test, places_of_one(failed) != places_of_one(worded));
    CHECK_EQ_U64(test, places_of_one(failed), places_of_one(failed));
}

static void t_the_rows_and_their_runs_are_places(ctest_t *test) {
    uint64_t one = places_of_one((run_ledger_row){.phase = RUN_PHASE_FAILED});
    places_book.rows[0].run_id = 8;
    CHECK(test, run_ledger_places(&places_book) != one);
    places_book.rows[0].run_id = 7;
    places_book.used = 2;
    CHECK(test, run_ledger_places(&places_book) != one);
    places_book.used = 1;
    places_book.limit = 2u;
    CHECK(test, run_ledger_places(&places_book) != one);
}

static void t_may_follow_requires_publishable_patch(ctest_t *test) {
    static run_ledger_row row;
    (void)memset(&row, 0, sizeof row);
    CHECK(test, !run_ledger_may_follow(NULL));
    row.phase = RUN_PHASE_READY;
    row.verdict = RUN_PATCH_GOOD;
    CHECK(test, !run_ledger_may_follow(&row));
    row.patch_bytes = 9u;
    CHECK(test, !run_ledger_may_follow(&row));
    row.patch[0] = 1u;
    CHECK(test, run_ledger_may_follow(&row));
    row.outcome = RUN_AGENT_TIMEOUT;
    row.cause = RUN_AGENT_CAUSE_WALL;
    CHECK(test, run_ledger_may_follow(&row));
    row.refused = RUN_WHY_SECRET;
    CHECK(test, !run_ledger_may_follow(&row));
    row.refused = 0u;
    row.verdict = RUN_PATCH_EMPTY;
    CHECK(test, !run_ledger_may_follow(&row));
    row.verdict = RUN_PATCH_GOOD;
    row.phase = RUN_PHASE_PUBLISHED;
    CHECK(test, !run_ledger_may_follow(&row));
}

static void t_a_published_run_may_follow_while_its_pull_request_is_open(ctest_t *test) {
    static run_ledger_row row;
    row = (run_ledger_row){.phase = RUN_PHASE_PUBLISHED, .verdict = RUN_PATCH_GOOD, .patch_bytes = 9u, .patch = {1u}, .pull_state = RUN_PULL_OPEN};
    CHECK(test, run_ledger_may_follow(&row));
    CHECK(test, !run_ledger_can(&row, RUN_VERB_PUBLISH));
    row.pull_state = RUN_PULL_MERGED;
    CHECK(test, !run_ledger_may_follow(&row));
    row.pull_state = RUN_PULL_CLOSED;
    CHECK(test, !run_ledger_may_follow(&row));
    row.pull_state = RUN_PULL_OPEN;
    row.patch_bytes = 0u;
    CHECK(test, !run_ledger_may_follow(&row));
    row.patch_bytes = 9u;
    row.refused = RUN_WHY_SECRET;
    CHECK(test, !run_ledger_may_follow(&row));
    row.refused = 0u;
    row.phase = RUN_PHASE_DISCARDED;
    CHECK(test, !run_ledger_may_follow(&row));
}

static void t_goes_on_until_the_third_try_and_while_nothing_works_on_it(ctest_t *test) {
    memset(&rules_book, 0, sizeof rules_book);
    rules_book.used = 2u;
    rules_book.rows[0] = (run_ledger_row){.run_id = 10u, .phase = RUN_PHASE_READY, .verdict = RUN_PATCH_GOOD, .patch_bytes = 1u, .patch = {1u}};
    rules_book.rows[1] = (run_ledger_row){.run_id = 20u, .parent = 10u, .phase = RUN_PHASE_FAILED};
    CHECK(test, run_ledger_goes_on(&rules_book, &rules_book.rows[0]) && !run_ledger_goes_on(&rules_book, &rules_book.rows[1]));
    CHECK(test, !run_ledger_goes_on(&rules_book, NULL));
    rules_book.rows[1].phase = RUN_PHASE_RUNNING;
    CHECK(test, !run_ledger_goes_on(&rules_book, &rules_book.rows[0]));
    rules_book.rows[1].phase = RUN_PHASE_DISCARDED;
    rules_book.rows[0].tries = RUN_TRIES_MAX - 1u;
    CHECK(test, run_ledger_goes_on(&rules_book, &rules_book.rows[0]));
    rules_book.rows[0].tries = RUN_TRIES_MAX;
    CHECK(test, !run_ledger_goes_on(&rules_book, &rules_book.rows[0]));
}

static void t_follower_and_continued_by_null_and_zero(ctest_t *test) {
    (void)memset(&rules_book, 0, sizeof rules_book);
    CHECK(test, run_ledger_follower(NULL, 10u) == NULL);
    CHECK(test, run_ledger_continued_by(NULL, 10u) == NULL);
    CHECK(test, run_ledger_follower(&rules_book, 0u) == NULL);
    CHECK(test, run_ledger_continued_by(&rules_book, 0u) == NULL);
    rules_book.used = 2u;
    rules_book.rows[0] = (run_ledger_row){.run_id = 10u, .phase = RUN_PHASE_READY};
    rules_book.rows[1] = (run_ledger_row){.run_id = 11u, .parent = 0u, .phase = RUN_PHASE_RUNNING};
    CHECK(test, run_ledger_follower(&rules_book, 0u) == NULL);
    CHECK(test, run_ledger_continued_by(&rules_book, 0u) == NULL);
    CHECK(test, run_ledger_follower(&rules_book, 11u) == NULL);
}

static void t_follower_and_continued_by(ctest_t *test) {
    (void)memset(&rules_book, 0, sizeof rules_book);
    rules_book.used = 3u;
    rules_book.rows[0] = (run_ledger_row){.run_id = 10u, .phase = RUN_PHASE_READY};
    rules_book.rows[1] = (run_ledger_row){.run_id = 11u, .parent = 10u, .phase = RUN_PHASE_FAILED};
    rules_book.rows[2] = (run_ledger_row){.run_id = 12u, .parent = 10u, .phase = RUN_PHASE_RUNNING};
    CHECK(test, run_ledger_follower(&rules_book, 10u) == &rules_book.rows[2]);
    CHECK(test, run_ledger_continued_by(&rules_book, 10u) == &rules_book.rows[2]);
    rules_book.rows[2].phase = RUN_PHASE_HARVESTING;
    CHECK(test, run_ledger_continued_by(&rules_book, 10u) == &rules_book.rows[2]);
    rules_book.rows[2].phase = RUN_PHASE_PREPARING;
    CHECK(test, run_ledger_continued_by(&rules_book, 10u) == &rules_book.rows[2]);
    rules_book.rows[2].phase = RUN_PHASE_READY;
    CHECK(test, run_ledger_follower(&rules_book, 10u) == &rules_book.rows[2]);
    CHECK(test, run_ledger_continued_by(&rules_book, 10u) == NULL);
    CHECK(test, run_ledger_follower(&rules_book, 12u) == NULL);
}

static void t_only_a_press_in_a_window_counts_as_pressed_after(ctest_t *test) {
    (void)memset(&rules_book, 0, sizeof rules_book);
    rules_book.used = 4u;
    rules_book.rows[0] = (run_ledger_row){.run_id = 10u, .source = RUN_SOURCE_SCREEN};
    rules_book.rows[1] = (run_ledger_row){.run_id = 11u, .parent = 10u, .source = RUN_SOURCE_SCREEN};
    rules_book.rows[2] = (run_ledger_row){.run_id = 12u, .parent = 10u, .source = RUN_SOURCE_SCREEN};
    rules_book.rows[3] = (run_ledger_row){.run_id = 13u, .parent = 10u, .source = RUN_SOURCE_TOOL};
    CHECK_EQ_U64(test, run_ledger_pressed_after(&rules_book, 10u), 12u);
    CHECK_EQ_U64(test, run_ledger_pressed_after(&rules_book, 11u), 0u);
    CHECK_EQ_U64(test, run_ledger_pressed_after(&rules_book, 0u), 0u);
    CHECK_EQ_U64(test, run_ledger_pressed_after(NULL, 10u), 0u);
    rules_book.rows[1].source = RUN_SOURCE_TOOL;
    rules_book.rows[2].source = RUN_SOURCE_TOOL;
    CHECK_EQ_U64(test, run_ledger_pressed_after(&rules_book, 10u), 0u);
}

static void look_is_the_old_publish_rule(ctest_t *test, const run_ledger_row *row) {
    bool want = row->phase == RUN_PHASE_READY && row->verdict == RUN_PATCH_GOOD && row->refused == 0u;
    CHECK(test, run_ledger_worth_a_look(row) == want);
    CHECK(test, run_ledger_can(row, RUN_VERB_PUBLISH) == (want && !run_ledger_cut_off(row)));
}

static void t_worth_a_look_is_every_good_patch_that_is_ready(ctest_t *test) {
    for (uint8_t phase = RUN_PHASE_FREE; phase <= RUN_PHASE_DISCARDED; phase++) {
        for (uint8_t verdict = RUN_PATCH_GOOD; verdict <= RUN_PATCH_BAD_MODE; verdict++) {
            for (uint8_t cause = RUN_AGENT_CAUSE_NONE; cause <= RUN_AGENT_CAUSE_SILENT; cause++) {
                static run_ledger_row row;
                row = (run_ledger_row){.phase = phase, .verdict = verdict, .cause = cause};
                look_is_the_old_publish_rule(test, &row);
                row.refused = RUN_WHY_SECRET;
                look_is_the_old_publish_rule(test, &row);
            }
        }
    }
    CHECK(test, !run_ledger_worth_a_look(NULL));
}

CTEST_SUITE("run_ledger_rules",
            {"worth_a_look_is_every_good_patch_that_is_ready", t_worth_a_look_is_every_good_patch_that_is_ready},
            {"each_button_is_a_place", t_each_button_is_a_place},
            {"the_patch_and_words_buttons_are_places", t_the_patch_and_words_buttons_are_places},
            {"the_rows_and_their_runs_are_places", t_the_rows_and_their_runs_are_places},
            {"only_a_run_stopped_by_its_limit_ran_out", t_only_a_run_stopped_by_its_limit_ran_out},
            {"may_follow_requires_publishable_patch", t_may_follow_requires_publishable_patch},
            {"a_published_run_may_follow_while_its_pull_request_is_open", t_a_published_run_may_follow_while_its_pull_request_is_open},
            {"goes_on_until_the_third_try_and_alone", t_goes_on_until_the_third_try_and_while_nothing_works_on_it},
            {"follower_and_continued_by_null_and_zero", t_follower_and_continued_by_null_and_zero},
            {"only_a_press_in_a_window_counts_as_pressed_after", t_only_a_press_in_a_window_counts_as_pressed_after},
            {"follower_and_continued_by", t_follower_and_continued_by},
            {"can_matches_the_table", t_can_matches_the_table},
            {"can_edges", t_can_edges},
            {"the_claims_are_where_the_run_brought_them", t_the_claims_are_where_the_run_brought_them},
            {"a_run_whose_agent_never_started_cannot_be_published", t_a_run_whose_agent_never_started_cannot_be_published},
            {"docker_s_exit_after_work_is_not_a_run_that_never_started", t_docker_s_exit_after_work_is_not_a_run_that_never_started},
            {"a_publish_refused_for_good_is_not_offered_again", t_a_publish_refused_for_good_is_not_offered_again},
            {"a_good_patch_of_an_agent_that_did_not_finish", t_a_good_patch_of_an_agent_that_did_not_finish},
            {"readers_accept_null_and_empty", t_readers_accept_null_and_empty},
            {"readers_find_newest_and_live", t_readers_find_newest_and_live},
            {"the_number_of_runs_is_one_unless_two_to_four", t_the_number_of_runs_is_one_unless_two_to_four_are_recorded},
            {"seconds_rounds_and_clamps", t_seconds_rounds_and_clamps},
            {"an_ending_without_a_good_patch_has_its_kind", t_an_ending_without_a_good_patch_has_its_kind},
            {"a_good_patch_or_another_phase_is_no_ending", t_a_good_patch_or_another_phase_is_no_ending},
            {"freed_means_by_the_factory_after_a_merge", t_freed_means_by_the_factory_after_a_merge})
