#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/order/tests/order_kit.h"

enum { ONE = 1, OTHER = 2, CHANGE = 7, LATER = 8 };

static const order_try *now_of(uint32_t project) {
    return &order_kit_line(project)->now;
}

static void t_lists_are_asked_first(ctest_t *test) {
    landing_asked asked;
    CHECK_EQ_U64(test, order_kit_begins(CHANGE) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_ASKED), 1);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_ASKED, 0, &asked, sizeof asked), true);
    CHECK_EQ_U64(test, asked.form, LANDING_FORM_LIST);
    CHECK_EQ_U64(test, asked.use, LANDING_USE_LATEST);
    CHECK_EQ_U64(test, asked.build, 1);
    CHECK_EQ_U64(test, asked.project, ONE);
    CHECK_EQ_U64(test, asked.change, CHANGE);
    CHECK_EQ_U64(test, now_of(ONE)->stage, ORDER_LISTS);
}

static void t_every_stage_in_turn(ctest_t *test) {
    landing_opened opened;
    landing_landed landed;
    CHECK_EQ_U64(test, order_kit_begins(CHANGE) && order_kit_until(ONE, ORDER_BUILDS), true);
    CHECK_EQ_U64(test, now_of(ONE)->text_bytes != 0, true);
    CHECK_EQ_U64(test, order_kit_until(ONE, ORDER_COMMITS), true);
    CHECK_EQ_U64(test, now_of(ONE)->proven, 2);
    CHECK_EQ_U64(test, order_kit_until(ONE, ORDER_HOSTED), true);
    CHECK_EQ_U64(test, now_of(ONE)->proven, 2);
    CHECK_EQ_U64(test, order_kit_until(ONE, ORDER_MOVES), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_OPENED, 0, &opened, sizeof opened), true);
    CHECK_EQ_U64(test, opened.landing == 5 && opened.before == 4 && opened.build == 2 && opened.attempt == 1, true);
    CHECK_EQ_U64(test, order_kit_says_moved(ONE, LANDING_SAID_DONE), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_LANDED, 0, &landed, sizeof landed), true);
    CHECK_EQ_U64(test, landed.landing == 5 && landed.project == ONE, true);
    CHECK_EQ_U64(test, now_of(ONE)->stage, ORDER_RESTS);
    CHECK_EQ_U64(test, order_change_of(order_kit_book(), CHANGE) == NULL, true);
    CHECK_EQ_U64(test, order_kit_folds_again(), true);
}

static bool goes_without_a_move(void) {
    return order_kit_count(ORDER_WORLD_LEFT) == 1 && order_kit_last_left()->why == LANDING_LEFT_NO_MOVE && order_kit_last_left()->costs == 0;
}

typedef struct move_case {
    uint8_t result;
    uint8_t reason;
    uint8_t moves;
} move_case;

static void t_a_proof_stays_with_its_change(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && now_of(ONE)->answer_bytes != 0, true);
    CHECK_EQ_U64(test, order_kit_offer(LATER, 1, ONE) && order_kit_fits(LATER, LANDING_GUARD_JUDGE), true);
    CHECK_EQ_U64(test, order_kit_yes(LATER, 3) && order_kit_joins(LATER, LATER, 0), true);
    CHECK_EQ_U64(test, order_kit_holds(CHANGE, LANDING_HELD_NO_FIT) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_LEFT) == 1 && order_kit_last_left()->change == LATER, true);
    CHECK_EQ_U64(test, order_kit_last_left()->proof_bytes, 0);
}

typedef struct doubt_case {
    uint32_t doors;
    bool other_commit;
    bool other_tree;
    bool silent;
} doubt_case;

static landing_said word_with(const doubt_case *one) {
    landing_said said = order_kit_word(ONE, LANDING_SAID_DONE);
    if (one->other_commit) said.commit[0] ^= 1u;
    if (one->other_tree) said.tree[0] ^= 1u;
    if (one->silent) memset(said.commit, 0, sizeof said.commit);
    if (one->silent) memset(said.tree, 0, sizeof said.tree);
    return said;
}

static bool lands_what_was_opened(const landing_said *said) {
    landing_moved_outside opened = order_kit_opened_place(ONE);
    landing_landed landed;
    if (!order_kit_says(said) || !order_kit_out(ORDER_WORLD_LANDED, 0, &landed, sizeof landed)) return false;
    if (landed.landing != opened.landing || memcmp(landed.tree, opened.tree, sizeof landed.tree) != 0) return false;
    return memcmp(landed.commit, opened.commit, sizeof landed.commit) == 0;
}

static void t_what_was_opened_lands(ctest_t *test) {
    static const doubt_case cases[] = {
        {0, false, false, false}, {0, false, false, true}, {1u << LANDING_REASON_OTHER_WRITER, true, false, false},
        {1u << LANDING_REASON_WRONG_TREE, false, true, false}, {1u << LANDING_REASON_OTHER_WRITER, true, true, false},
    };
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES), true);
        landing_said said = word_with(&cases[index]);
        CHECK_EQ_U64(test, index * 10 + lands_what_was_opened(&said), index * 10 + 1);
        CHECK_EQ_U64(test, order_kit_line(ONE)->doors, cases[index].doors);
        CHECK_EQ_U64(test, order_kit_line(ONE)->landing, 5);
        CHECK_EQ_U64(test, order_kit_folds_again(), true);
    }
}

typedef struct outside_case {
    uint32_t seen;
    uint32_t latest;
    bool other_commit;
    bool stays;
} outside_case;

static void t_a_move_from_outside_changes_no_number(ctest_t *test) {
    static const outside_case cases[] = {{5, 5, false, true}, {5, 5, true, true}, {7, 7, true, true}, {4, 5, true, false}};
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES), true);
        landing_moved_outside seen = order_kit_opened_place(ONE);
        landing_said said = order_kit_word(ONE, LANDING_SAID_DONE);
        seen.landing = cases[index].seen;
        if (cases[index].other_commit) seen.commit[0] ^= 1u;
        CHECK_EQ_U64(test, order_kit_seen_outside(&seen) && now_of(ONE)->out == 1, true);
        CHECK_EQ_U64(test, index * 10 + lands_what_was_opened(&said), index * 10 + 1);
        const order_line *line = order_kit_line(ONE);
        const intake_latest *latest = intake_latest_of(order_kit_intake(), ONE);
        CHECK_EQ_U64(test, line->landing, cases[index].latest);
        CHECK_EQ_U64(test, memcmp(line->commit, seen.commit, sizeof seen.commit) == 0, cases[index].stays);
        CHECK_EQ_U64(test, latest->landing == line->landing && memcmp(latest->commit, line->commit, sizeof line->commit) == 0, true);
        CHECK_EQ_U64(test, line->doors, 0);
        CHECK_EQ_U64(test, order_kit_folds_again(), true);
    }
}

static void t_a_trial_on_a_place_seen_early_counts(ctest_t *test) {
    landing_asked asked;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES), true);
    landing_moved_outside seen = order_kit_opened_place(ONE);
    CHECK_EQ_U64(test, order_kit_seen_outside(&seen) && order_kit_ready(LATER, ONE), true);
    CHECK_EQ_U64(test, order_kit_says_moved(ONE, LANDING_SAID_DONE) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_ASKED, 0, &asked, sizeof asked) && asked.change == LATER && asked.landing == 5, true);
}

static void t_only_the_word_about_a_move_moves(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES), true);
    landing_said said = order_kit_word(ONE, LANDING_SAID_DONE);
    said.program = LANDING_PROGRAM_COPY;
    CHECK_EQ_U64(test, order_kit_says(&said) && order_kit_count(ORDER_WORLD_LANDED) == 0, true);
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS), true);
    said = order_kit_word(ONE, LANDING_SAID_DONE);
    CHECK_EQ_U64(test, order_kit_says(&said) && order_kit_count(ORDER_WORLD_LANDED) == 0, true);
}

static void t_every_landing_has_its_number(ctest_t *test) {
    landing_opened opened;
    landing_fit_wanted wanted;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_FIT_WANTED, 0, &wanted, sizeof wanted), true);
    CHECK_EQ_U64(test, wanted.landing == 5 && wanted.on_landing == 4, true);
    CHECK_EQ_U64(test, order_kit_until(ONE, ORDER_MOVES) && order_kit_says_moved(ONE, LANDING_SAID_DONE), true);
    CHECK_EQ_U64(test, order_kit_ready(LATER, ONE) && order_kit_until(ONE, ORDER_MOVES), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_OPENED, 0, &opened, sizeof opened), true);
    CHECK_EQ_U64(test, opened.landing == 6 && opened.before == 5 && opened.attempt == 2, true);
}

static void t_two_projects_act_at_one_tick(ctest_t *test) {
    static const uint32_t projects[] = {1, 2, 4};
    CHECK_EQ_U64(test, order_kit_open(), true);
    for (uint32_t index = 0; index < 3; index++) {
        CHECK_EQ_U64(test, order_kit_latest(projects[index], 4, 10 * (index + 1)), true);
        CHECK_EQ_U64(test, order_kit_ready(CHANGE + index, projects[index]), true);
    }
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 2, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 1, true);
    CHECK_EQ_U64(test, order_kit_tick(1) && order_kit_count(ORDER_WORLD_ASKED) == 0, true);
}

static void t_a_move_that_did_not_happen(ctest_t *test) {
    static const move_case cases[] = {
        {LANDING_SAID_REFUSED, 0, ORDER_MOVES_MOST + 1}, {LANDING_SAID_NOT_DONE, 0, 1},
        {LANDING_SAID_MOVED_BY_OTHER, LANDING_REASON_OTHER_WRITER, 1}, {LANDING_SAID_STOP_THE_LINE, LANDING_REASON_OLD_NUMBER, 1},
    };
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        landing_door door;
        CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES) && order_kit_says_moved(ONE, cases[index].result), true);
        CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_DOOR, 0, &door, sizeof door), cases[index].reason != 0);
        CHECK_EQ_U64(test, door.reason, cases[index].reason);
        CHECK_EQ_U64(test, now_of(ONE)->moves, cases[index].moves);
        CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_LANDED), 0);
    }
}

static void t_the_fifth_move_is_the_last(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES), true);
    for (uint32_t count = 1; count < ORDER_MOVES_MOST; count++) {
        CHECK_EQ_U64(test, order_kit_says_moved(ONE, LANDING_SAID_NOT_DONE) && order_kit_tick(ORDER_WAIT_MOST_S), true);
        CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_OPENED), 1);
    }
    CHECK_EQ_U64(test, order_kit_says_moved(ONE, LANDING_SAID_NOT_DONE) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, goes_without_a_move(), true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->lost, 1);
}

static void t_a_move_nobody_knows_about_waits(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES) && order_kit_says_moved(ONE, LANDING_SAID_NOT_KNOWN), true);
    CHECK_EQ_U64(test, now_of(ONE)->out, 1);
    CHECK_EQ_U64(test, order_kit_tick(ORDER_KIT_LONG_S), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_OPENED), 0);
    CHECK_EQ_U64(test, order_kit_says_moved(ONE, LANDING_SAID_WAS_DONE), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_LANDED), 1);
}

static void t_what_drops_a_build(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_fits(CHANGE, LANDING_GUARD_OWNER), true);
    CHECK_EQ_U64(test, order_kit_holds(CHANGE, LANDING_HELD_OWNER) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_DROPPED), 1);
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_leaves(CHANGE) && order_kit_offer(CHANGE, 2, ONE) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_DROPPED), 1);
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_leaves(CHANGE) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_DROPPED), 1);
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_HOSTED) && order_kit_latest(ONE, 5, 2) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_DROPPED), 1);
    CHECK_EQ_U64(test, now_of(ONE)->stage, ORDER_RESTS);
}

static void t_nothing_drops_a_move(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES) && order_kit_holds(CHANGE, LANDING_HELD_OWNER) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_DROPPED), 0);
    CHECK_EQ_U64(test, now_of(ONE)->stage == ORDER_MOVES && now_of(ONE)->out == 1, true);
}

CTEST_SUITE("order_step", {"lists_are_asked_first", t_lists_are_asked_first}, {"every_stage_in_turn", t_every_stage_in_turn},
            {"a_proof_stays_with_its_change", t_a_proof_stays_with_its_change},
            {"what_was_opened_lands", t_what_was_opened_lands},
            {"a_move_from_outside_changes_no_number", t_a_move_from_outside_changes_no_number},
            {"a_trial_on_a_place_seen_early_counts", t_a_trial_on_a_place_seen_early_counts},
            {"only_the_word_about_a_move_moves", t_only_the_word_about_a_move_moves},
            {"every_landing_has_its_number", t_every_landing_has_its_number},
            {"two_projects_act_at_one_tick", t_two_projects_act_at_one_tick}, {"a_move_that_did_not_happen", t_a_move_that_did_not_happen},
            {"the_fifth_move_is_the_last", t_the_fifth_move_is_the_last},
            {"a_move_nobody_knows_about_waits", t_a_move_nobody_knows_about_waits}, {"what_drops_a_build", t_what_drops_a_build},
            {"nothing_drops_a_move", t_nothing_drops_a_move})
