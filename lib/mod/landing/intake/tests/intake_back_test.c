#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/intake/tests/intake_kit.h"

enum { WORD = 5, OTHER_MARK = 6, PROOF_BYTES = 90 };

static uint32_t offered(ctest_t *test) {
    CHECK(test, intake_kit_open());
    return intake_kit_push(WORD, WORD).change;
}

static bool fails(uint32_t change, uint8_t result) {
    intake_kit_fit trial = intake_kit_trial(change);
    trial.result = result;
    return intake_kit_fitted(&trial);
}

static void t_does_not_fit(ctest_t *test) {
    static const uint8_t results[] = {LANDING_FITTED_NOT_LATEST, LANDING_FITTED_MAKE_AGAIN};
    for (uint32_t index = 0; index < 2; index++) {
        uint32_t change = offered(test);
        landing_left left;
        CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
        CHECK(test, fails(change, results[index]));
        CHECK_EQ_U64(test, intake_kit_left(change, 1), LANDING_LEFT_NO_FIT);
        CHECK(test, intake_kit_out(INTAKE_BIND_LEFT, 0, &left, sizeof left));
        ev_bytes paths = intake_kit_tail(INTAKE_BIND_LEFT, 0, sizeof left);
        CHECK(test, left.landing == 1 && left.item.seq == WORD && left.more_paths == 3 && left.paths_bytes == paths.len);
        CHECK_EQ_MEM(test, paths.bytes, paths.len, "lib/rain/rain.c", 16);
        CHECK_EQ_MEM(test, left.tree, 32, intake_kit_latest()->tree, 32);
        CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_JOINED), 0);
        CHECK(test, intake_kit_folds_again());
    }
}

static void t_commit_not_here(ctest_t *test) {
    uint32_t change = offered(test);
    CHECK(test, fails(change, LANDING_FITTED_NOT_HERE));
    CHECK_EQ_U64(test, intake_kit_left(change, 0), LANDING_LEFT_NOT_HERE);
    CHECK_EQ_U64(test, intake_kit_push(WORD, WORD).version, 2);
}

static void t_a_no(ctest_t *test) {
    uint32_t change = offered(test);
    CHECK_EQ_U64(test, intake_kit_no(change, LANDING_SAYS_NO_READER).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_left(change, 0), LANDING_LEFT_READER_NO);
    CHECK_EQ_U64(test, intake_kit_no(change, LANDING_SAYS_NO_READER).why, LANDING_REFUSED_NO_CHANGE);
    CHECK_EQ_U64(test, intake_kit_yes(change).why, LANDING_REFUSED_NO_CHANGE);
    change = offered(test);
    CHECK_EQ_U64(test, intake_kit_no(change, LANDING_SAYS_NO_STOPPED).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_left(change, 0), LANDING_LEFT_STOPPED);
    change = offered(test);
    CHECK_EQ_U64(test, intake_kit_no(change, LANDING_SAYS_NO_OWNER).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_left(change, 0), LANDING_LEFT_READER_NO);
}

static void t_a_no_for_another_commit(ctest_t *test) {
    uint32_t change = offered(test);
    landing_not_agreed event = {.run = {.seq = INTAKE_KIT_READER, .cluster = 1, .epoch = 1}, .change = change, .version = 1,
                                .why = LANDING_SAYS_NO_READER, .id_bytes = 20};
    intake_kit_id(event.commit, OTHER_MARK);
    CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_NOT_AGREED, &event, sizeof event), EVTEST_OK);
    CHECK_EQ_U64(test, intake_on_the_way(intake_kit_book()), 1);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_LEFT), 0);
    intake_kit_id(event.commit, WORD);
    event.run = (landing_key){0};
    CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_NOT_AGREED, &event, sizeof event), EVTEST_OK);
    CHECK_EQ_U64(test, intake_on_the_way(intake_kit_book()), 1);
}

static void t_withdrawn(ctest_t *test) {
    uint32_t change = 0;
    landing_left left;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &change));
    CHECK_EQ_U64(test, intake_kit_wish(change, LANDING_WISH_FIRST).why, LANDING_REFUSED_NOT_YET);
    CHECK_EQ_U64(test, intake_kit_wish(change, LANDING_WISH_OUT).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_left(change, 0), LANDING_LEFT_WITHDRAWN);
    CHECK(test, intake_kit_out(INTAKE_BIND_LEFT, 0, &left, sizeof left) && left.person == INTAKE_KIT_OWNER && left.seat == 1);
    landing_wished stop = {.person = INTAKE_KIT_OWNER, .what = LANDING_WISH_STOP};
    CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_WISHED, &stop, sizeof stop), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_records(), 0);
}

static void t_a_new_version(ctest_t *test) {
    uint32_t change = 0;
    landing_left left;
    CHECK_EQ_U64(test, intake_kit_open(), true);
    CHECK_EQ_U64(test, intake_kit_seat(WORD, &change), true);
    CHECK_EQ_U64(test, intake_kit_push(WORD, WORD).why, LANDING_REFUSED_SAME_COMMIT);
    CHECK_EQ_U64(test, intake_kit_push(WORD, OTHER_MARK).version, 2);
    CHECK(test, intake_kit_out(INTAKE_BIND_LEFT, 0, &left, sizeof left));
    CHECK_EQ_U64(test, left.why, LANDING_LEFT_NEW_VERSION);
    CHECK_EQ_U64(test, left.costs, 0);
    CHECK_EQ_U64(test, left.version, 1);
    CHECK_EQ_U64(test, left.seat, 1);
    const intake_change *row = intake_find(intake_kit_book(), change);
    CHECK_EQ_U64(test, row->seat, 0);
    CHECK_EQ_U64(test, row->yes.reader_count, 0);
    CHECK_EQ_U64(test, row->trial.result, 0);
    CHECK_EQ_U64(test, row->trial.wanted != 0, true);
}

static void t_refused_by_the_program(ctest_t *test) {
    uint32_t change = 0;
    landing_left left;
    CHECK_EQ_U64(test, intake_kit_open(), true);
    CHECK_EQ_U64(test, intake_kit_seat(WORD, &change), true);
    CHECK(test, intake_kit_opens(&change, 1));
    CHECK(test, intake_kit_said(LANDING_SAID_REFUSED, LANDING_WONT_SECRET, change));
    CHECK_EQ_U64(test, intake_kit_left(change, 0), LANDING_LEFT_REFUSED);
    CHECK(test, intake_kit_out(INTAKE_BIND_LEFT, 0, &left, sizeof left));
    CHECK_EQ_U64(test, left.refusal, LANDING_WONT_SECRET);
    CHECK_EQ_U64(test, left.proof_bytes, PROOF_BYTES);
    CHECK_EQ_U64(test, intake_kit_open(), true);
    CHECK_EQ_U64(test, intake_kit_seat(WORD, &change), true);
    CHECK_EQ_U64(test, intake_kit_opens(&change, 1), true);
    CHECK(test, intake_kit_said(LANDING_SAID_REFUSED, LANDING_WONT_NOT_HERE, change));
    CHECK_EQ_U64(test, intake_kit_left(change, 0), LANDING_LEFT_NOT_HERE);
    CHECK(test, intake_kit_folds_again());
}

static void t_sent_back_by_the_order(ctest_t *test) {
    uint32_t change = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &change));
    CHECK(test, intake_kit_goes_back(change, LANDING_LEFT_RED));
    CHECK_EQ_U64(test, intake_on_the_way(intake_kit_book()), 0);
    CHECK_EQ_U64(test, intake_kit_yes(change).why, LANDING_REFUSED_NO_CHANGE);
    landing_answered again = intake_kit_push(WORD, OTHER_MARK);
    CHECK(test, again.change == change && again.version == 2);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_LEFT), 0);
}

CTEST_SUITE("intake_back", {"a_change_that_does_not_fit_goes_back_and_it_costs_a_try", t_does_not_fit},
            {"a_commit_that_is_not_here_costs_nothing", t_commit_not_here}, {"a_no_costs_nothing", t_a_no},
            {"a_no_for_another_commit_takes_nothing_away", t_a_no_for_another_commit}, {"withdrawn_costs_nothing", t_withdrawn},
            {"a_new_version_ends_the_old_one_with_all_it_had", t_a_new_version},
            {"refused_by_the_program_costs_nothing_and_names_the_output", t_refused_by_the_program},
            {"a_red_change_comes_again_with_its_number", t_sent_back_by_the_order})
