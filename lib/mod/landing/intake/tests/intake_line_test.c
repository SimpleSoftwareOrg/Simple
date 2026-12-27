#include "ctest/ctest.h"
#include "lib/mod/landing/intake/tests/intake_kit.h"

enum { WORD = 5, OTHER_WORD = 6, THIRD_WORD = 7, FAR_LANDING = 40, NOES = 6, CROWD = 20 };

static const intake_change *row_of(uint32_t change) {
    return intake_find(intake_kit_book(), change);
}

typedef struct line {
    uint32_t first;
    uint32_t second;
    uint32_t third;
} line;

static line first_of_three_lands(ctest_t *test) {
    line now = {0};
    CHECK_EQ_U64(test, intake_kit_open(), true);
    CHECK_EQ_U64(test, intake_kit_seat(WORD, &now.first), true);
    CHECK_EQ_U64(test, intake_kit_seat(OTHER_WORD, &now.second), true);
    now.third = intake_kit_push(THIRD_WORD, THIRD_WORD).change;
    CHECK_EQ_U64(test, intake_kit_opens(&now.first, 1), true);
    CHECK_EQ_U64(test, intake_kit_fits(now.third), true);
    CHECK_EQ_U64(test, intake_kit_yes(now.third).result, LANDING_RESULT_TAKEN);
    return now;
}

static void t_while_open(ctest_t *test) {
    line now = first_of_three_lands(test);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_JOINED), 0);
    CHECK_EQ_U64(test, row_of(now.third)->seat, 0);
    CHECK_EQ_U64(test, intake_kit_yes(now.first).why, LANDING_REFUSED_LANDS_ALREADY);
    CHECK_EQ_U64(test, intake_kit_push(OTHER_WORD, THIRD_WORD).why, LANDING_REFUSED_LANDING_OPEN);
    CHECK_EQ_U64(test, row_of(now.second)->offer.version, 1);
}

static void t_a_landing(ctest_t *test) {
    line now = first_of_three_lands(test);
    CHECK_EQ_U64(test, intake_kit_lands(), true);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 2);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_LEFT), 0);
    CHECK_EQ_U64(test, intake_kit_latest()->landing, 2);
    CHECK_EQ_U64(test, row_of(now.first) == NULL, true);
    CHECK_EQ_U64(test, row_of(now.second)->seat, 2);
    CHECK_EQ_U64(test, row_of(now.third)->seat, 0);
    CHECK_EQ_U64(test, intake_kit_yes(now.first).why, LANDING_REFUSED_LANDS_ALREADY);
    CHECK_EQ_U64(test, intake_kit_fits(now.third), true);
    CHECK_EQ_U64(test, row_of(now.third)->seat, 3);
    CHECK_EQ_U64(test, intake_kit_folds_again(), true);
}

static void t_landed_word_is_new(ctest_t *test) {
    uint32_t first = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first) && intake_kit_opens(&first, 1) && intake_kit_lands());
    landing_answered again = intake_kit_push(WORD, OTHER_WORD);
    CHECK(test, again.change == first + 1 && again.version == 1);
}

static void t_out_while_it_lands(ctest_t *test) {
    uint32_t first = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first) && intake_kit_opens(&first, 1));
    CHECK_EQ_U64(test, intake_kit_wish(first, LANDING_WISH_OUT).result, LANDING_RESULT_TAKEN_FOR_LATER);
    CHECK_EQ_U64(test, intake_kit_wish(first, LANDING_WISH_OUT).result, LANDING_RESULT_TAKEN_ALREADY);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_LEFT), 0);
    CHECK(test, intake_kit_said(LANDING_SAID_NOT_KNOWN, 0, 0));
    CHECK(test, row_of(first) != NULL && intake_kit_count(INTAKE_BIND_LEFT) == 0);
    CHECK(test, intake_kit_said(LANDING_SAID_MOVED_BY_OTHER, 0, 0));
    CHECK_EQ_U64(test, intake_kit_left(first, 0), LANDING_LEFT_WITHDRAWN);
}

static uint32_t opened_alone(ctest_t *test) {
    uint32_t first = 0;
    CHECK_EQ_U64(test, intake_kit_open(), true);
    CHECK_EQ_U64(test, intake_kit_seat(WORD, &first), true);
    CHECK_EQ_U64(test, intake_kit_opens(&first, 1), true);
    return first;
}

static void t_not_done(ctest_t *test) {
    uint32_t first = opened_alone(test);
    uint32_t second = intake_kit_push(OTHER_WORD, OTHER_WORD).change;
    CHECK_EQ_U64(test, intake_kit_no(second, LANDING_SAYS_NO_READER).result, LANDING_RESULT_TAKEN_FOR_LATER);
    CHECK_EQ_U64(test, intake_kit_said(LANDING_SAID_NOT_DONE, 0, 0), true);
    CHECK_EQ_U64(test, intake_kit_left(second, 0), LANDING_LEFT_READER_NO);
    CHECK_EQ_U64(test, row_of(first)->seat, 1);
    CHECK_EQ_U64(test, row_of(first)->lands, 0);
    CHECK_EQ_U64(test, intake_kit_latest()->open, 0);
}

static void t_a_no_while_it_lands(ctest_t *test) {
    uint32_t first = opened_alone(test);
    CHECK_EQ_U64(test, intake_kit_no(first, LANDING_SAYS_NO_READER).result, LANDING_RESULT_TAKEN_FOR_LATER);
    CHECK_EQ_U64(test, intake_kit_no(first, LANDING_SAYS_NO_READER).result, LANDING_RESULT_TAKEN_ALREADY);
    CHECK_EQ_U64(test, row_of(first)->lands, 1);
    CHECK_EQ_U64(test, intake_kit_said(LANDING_SAID_NOT_DONE, 0, 0), true);
    CHECK_EQ_U64(test, intake_kit_left(first, 0), LANDING_LEFT_READER_NO);
}

static bool seats(uint32_t *first, uint32_t noes[NOES]) {
    if (!intake_kit_open() || !intake_kit_seat(WORD, first)) return false;
    for (uint32_t index = 0; index < NOES; index++) {
        if (!intake_kit_seat(THIRD_WORD + index, &noes[index])) return false;
    }
    return intake_may_land(intake_kit_book(), noes[NOES - 1]);
}

static void t_many_noes(ctest_t *test) {
    uint32_t noes[NOES];
    uint32_t first = 0;
    CHECK(test, seats(&first, noes) && intake_kit_opens(&first, 1));
    for (uint32_t index = 0; index < NOES; index++) {
        CHECK_EQ_U64(test, intake_kit_no(noes[index], LANDING_SAYS_NO_READER).result, LANDING_RESULT_TAKEN_FOR_LATER);
    }
    CHECK_EQ_U64(test, intake_kit_lands(), true);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_LEFT), 4);
    CHECK(test, !intake_may_land(intake_kit_book(), noes[NOES - 1]) && !intake_kit_quiet());
    CHECK_EQ_U64(test, intake_kit_yes(noes[NOES - 1]).why, LANDING_REFUSED_NO_CHANGE);
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_LEFT), 2);
    CHECK(test, intake_on_the_way(intake_kit_book()) == 0 && intake_kit_folds_again());
}

static line one_in_each(ctest_t *test) {
    line now = {0};
    CHECK_EQ_U64(test, intake_kit_open(), true);
    CHECK_EQ_U64(test, intake_kit_seat(WORD, &now.first), true);
    intake_kit_use(2);
    CHECK_EQ_U64(test, intake_kit_moves(FAR_LANDING), true);
    now.second = intake_kit_push(WORD, WORD).change;
    CHECK_EQ_U64(test, intake_kit_fits(now.second), true);
    intake_kit_use(1);
    return now;
}

static bool a_crowd_lands(uint32_t noes[CROWD]) {
    bool fine = intake_kit_open();
    for (uint32_t index = 0; index < CROWD; index++) fine = fine && intake_kit_seat(1u + index, &noes[index]);
    fine = fine && intake_kit_opens(noes, 1);
    for (uint32_t index = 1; index < CROWD; index++) (void)intake_kit_no(noes[index], LANDING_SAYS_NO_READER);
    return fine;
}

static void t_more_noes_than_go_at_once(ctest_t *test) {
    uint32_t noes[CROWD];
    uint32_t left = 0;
    CHECK(test, a_crowd_lands(noes));
    CHECK(test, intake_kit_said(LANDING_SAID_NOT_DONE, 0, 0) && intake_may_land(intake_kit_book(), noes[0]));
    for (uint32_t index = 1; index < CROWD; index++) {
        if (row_of(noes[index]) == NULL) continue;
        CHECK(test, !intake_may_land(intake_kit_book(), noes[index]));
        left++;
    }
    CHECK_EQ_U64(test, left, CROWD - 1 - 16);
}

static void t_two_landings_at_once(ctest_t *test) {
    line now = one_in_each(test);
    CHECK_EQ_U64(test, intake_kit_yes(now.second).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_opens(&now.first, 1), true);
    intake_kit_use(2);
    CHECK_EQ_U64(test, intake_kit_opens(&now.second, 1), true);
    intake_kit_use(1);
    CHECK_EQ_U64(test, intake_kit_said(LANDING_SAID_STOP_THE_LINE, 0, 0), true);
    CHECK(test, row_of(now.first) == NULL && row_of(now.second)->goes.why == 0 && row_of(now.second)->lands != 0);
    intake_kit_use(2);
    CHECK_EQ_U64(test, intake_kit_lands(), true);
    CHECK(test, row_of(now.second) == NULL && intake_kit_latest()->landing == FAR_LANDING + 1);
}

static void t_no_fit_while_open(ctest_t *test) {
    uint32_t first = opened_alone(test);
    uint32_t second = intake_kit_push(OTHER_WORD, OTHER_WORD).change;
    intake_kit_fit trial = intake_kit_trial(second);
    trial.result = LANDING_FITTED_NOT_LATEST;
    CHECK(test, intake_kit_fitted(&trial) && intake_kit_count(INTAKE_BIND_LEFT) == 0);
    CHECK(test, intake_kit_said(LANDING_SAID_NOT_DONE, 0, 0) && row_of(first)->seat == 1);
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 1);
    trial = intake_kit_trial(second);
    trial.result = LANDING_FITTED_NOT_LATEST;
    CHECK(test, intake_kit_fitted(&trial));
    CHECK_EQ_U64(test, intake_kit_left(second, 1), LANDING_LEFT_NO_FIT);
}

static void t_a_judge_alone(ctest_t *test) {
    uint32_t first = opened_alone(test);
    CHECK_EQ_U64(test, intake_kit_said(LANDING_SAID_REFUSED, LANDING_WONT_JUDGE_ALONE, first), true);
    CHECK_EQ_U64(test, row_of(first)->seat, 1);
    CHECK_EQ_U64(test, row_of(first)->lands, 0);
    CHECK_EQ_U64(test, intake_kit_latest()->open, 0);
}

static void t_stop_the_line(ctest_t *test) {
    uint32_t first = opened_alone(test);
    CHECK_EQ_U64(test, intake_kit_said(LANDING_SAID_STOP_THE_LINE, 0, 0), true);
    CHECK_EQ_U64(test, intake_kit_left(first, 0), LANDING_LEFT_REFUSED);
    CHECK_EQ_U64(test, intake_kit_latest()->open, 0);
}

static void t_the_same_word(ctest_t *test) {
    landing_offered offered;
    CHECK_EQ_U64(test, intake_kit_open(), true);
    uint32_t mine = intake_kit_push(WORD, WORD).change;
    intake_kit_use(2);
    CHECK_EQ_U64(test, intake_kit_moves(FAR_LANDING), true);
    CHECK_EQ_U64(test, intake_kit_push(WORD, WORD).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_out(INTAKE_BIND_OFFERED, 0, &offered, sizeof offered), true);
    CHECK_EQ_U64(test, offered.project, 2);
    CHECK_EQ_U64(test, offered.change, mine + 1);
    CHECK_EQ_U64(test, offered.version, 1);
    CHECK_EQ_U64(test, row_of(offered.change)->trial.wanted_on, FAR_LANDING);
}

static void t_two_projects(ctest_t *test) {
    line now = one_in_each(test);
    CHECK_EQ_U64(test, intake_kit_opens(&now.first, 1), true);
    CHECK_EQ_U64(test, intake_kit_yes(now.second).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, row_of(now.second)->seat, 2);
    CHECK_EQ_U64(test, intake_kit_lands(), true);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 0);
    CHECK_EQ_U64(test, row_of(now.second)->trial.tried_on, FAR_LANDING);
    intake_kit_use(2);
    CHECK_EQ_U64(test, intake_kit_opens(&now.second, 1), true);
    CHECK_EQ_U64(test, intake_kit_lands(), true);
    CHECK_EQ_U64(test, intake_kit_latest()->landing, FAR_LANDING + 1);
    CHECK_EQ_U64(test, intake_latest_of(intake_kit_book(), 1)->landing, 2);
    CHECK_EQ_U64(test, intake_kit_folds_again(), true);
}

static void t_other_orders(ctest_t *test) {
    uint32_t first = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first) && intake_kit_opens(&first, 1));
    landing_said said = {.order = 1, .try = 1, .attempt = 1, .program = LANDING_PROGRAM_MOVE, .result = LANDING_SAID_STOP_THE_LINE,
                         .id_bytes = 20, .project = 1};
    CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_SAID, &said, sizeof said), EVTEST_OK);
    said.order = intake_kit_latest()->open;
    said.program = LANDING_PROGRAM_COPY;
    CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_SAID, &said, sizeof said), EVTEST_OK);
    landing_landed landed = {.opened = intake_kit_latest()->open, .landing = 9, .attempt = 1, .project = 2, .changes = 1,
                             .id_bytes = 20, .tree_kind = LANDING_TREE_GIT};
    intake_kit_id(landed.commit, 1);
    intake_kit_id(landed.tree, 1);
    CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_LANDED, &landed, sizeof landed), EVTEST_OK);
    CHECK(test, row_of(first)->lands == 1 && intake_kit_latest()->open != 0 && intake_kit_latest()->landing == 1);
}

CTEST_SUITE("intake_line", {"while_a_landing_is_open_nobody_joins_and_no_version_comes", t_while_open},
            {"after_a_landing_every_place_is_tried_again", t_a_landing},
            {"the_word_of_a_landed_change_starts_a_new_one", t_landed_word_is_new},
            {"out_while_it_lands_waits_for_the_end", t_out_while_it_lands},
            {"a_landing_that_was_not_done_leaves_the_places", t_not_done},
            {"a_no_while_it_lands_waits_for_the_end", t_a_no_while_it_lands},
            {"no_no_is_lost_when_many_come_while_it_lands", t_many_noes},
            {"what_does_not_fit_while_open_goes_back_afterwards", t_no_fit_while_open},
            {"a_judge_that_has_to_land_alone_keeps_its_place", t_a_judge_alone},
            {"stop_the_line_sends_all_back_that_were_landing", t_stop_the_line},
            {"the_same_word_in_two_projects_is_two_changes", t_the_same_word},
            {"two_projects_do_not_touch_each_other", t_two_projects},
            {"more_noes_than_go_at_once_may_not_land", t_more_noes_than_go_at_once},
            {"two_projects_land_at_the_same_time", t_two_landings_at_once},
            {"the_end_of_another_order_changes_nothing", t_other_orders})
