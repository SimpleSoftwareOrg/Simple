#include <string.h>

#include "ctest/ctest.h"
#include "tools/landmove/tests/landmove_kit.h"

static landmove_kit kit;

typedef struct unanswered {
    landmove_kit_call call;
    uint32_t after;
    const char *why;
} unanswered;

static bool stands_at(uint32_t place, uint32_t landing) {
    const landorder_moved *moved = &kit.room.answer.content.moved;
    return core_str_eq(moved->commit, core_str_from_cstr(kit.commits[place].commit.hex)) && moved->landing == landing;
}

static void a_good_landing_moves_the_line(ctest_t *test) {
    landmove_kit_good(&kit);
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_MOVED, ""));
    CHECK(test, kit.moves == 1 && stands_at(LANDMOVE_KIT_TWO, LANDMOVE_KIT_LANDING));
}

static void the_same_order_again_was_done(ctest_t *test) {
    landmove_kit_good(&kit);
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_WAS_DONE, ""));
    CHECK(test, kit.moves == 0 && stands_at(LANDMOVE_KIT_TWO, LANDMOVE_KIT_LANDING));
}

static void it_was_done_also_when_others_landed_on_top(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.place = LANDMOVE_KIT_LATER;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_WAS_DONE, ""));
    CHECK(test, kit.moves == 0 && stands_at(LANDMOVE_KIT_LATER, LANDMOVE_KIT_LANDING));
}

static void a_line_at_another_place_is_not_moved(ctest_t *test) {
    static const uint32_t places[] = {LANDMOVE_KIT_ASIDE, LANDMOVE_KIT_ONE};
    for (size_t row = 0; row < sizeof places / sizeof places[0]; row++) {
        landmove_kit_good(&kit);
        kit.place = places[row];
        CHECK(test, landmove_kit_run(&kit));
        CHECK(test, landmove_kit_says(&kit, LANDORDER_MOVED_MOVED_BY_OTHER, "the line is not at the old commit and does not hold the new one"));
        CHECK(test, kit.moves == 0 && kit.place == places[row] && stands_at(places[row], LANDMOVE_KIT_LANDING));
    }
}

static void somebody_else_was_faster(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.move_says_no = true;
    kit.place_after = LANDMOVE_KIT_ASIDE;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_MOVED_BY_OTHER, "somebody else moved the line first"));
    CHECK(test, stands_at(LANDMOVE_KIT_ASIDE, LANDMOVE_KIT_LANDING));
}

static void somebody_landed_right_after_us(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.place_after = LANDMOVE_KIT_LATER;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_MOVED, ""));
    CHECK(test, stands_at(LANDMOVE_KIT_LATER, LANDMOVE_KIT_LANDING));
}

static void a_move_that_git_did_not_make_is_not_done(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.move_says_no = true;
    kit.place_after = LANDMOVE_KIT_OLD;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_NOT_DONE, "git: it did not move the line"));
    kit.place_after = LANDMOVE_KIT_TWO;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_MOVED, ""));
}

static void a_line_that_is_wrong_afterwards_stops_the_line(ctest_t *test) {
    static const char lost[] = "git moved the line, and the line does not hold the new commit";
    landmove_kit_good(&kit);
    kit.place_after = LANDMOVE_KIT_OLD;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_STOP_THE_LINE, lost));
    kit.place_after = LANDMOVE_KIT_ASIDE;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_STOP_THE_LINE, lost));
}

static void a_tree_that_differs_stops_the_line(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.other_tree_after = true;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_STOP_THE_LINE, "the tree on the line is not the proven one"));
}

static void what_is_not_known_after_the_move_gives_no_answer(ctest_t *test) {
    static const unanswered rows[] = {
        {LANDMOVE_KIT_PLACE, 1, ""}, {LANDMOVE_KIT_BEFORE, 2, ""}, {LANDMOVE_KIT_TREE, 4, ""}, {LANDMOVE_KIT_NEWEST_OF, 1, ""},
    };
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; row++) {
        landmove_kit_good(&kit);
        kit.fails = rows[row].call;
        kit.fails_after = rows[row].after;
        CHECK(test, !landmove_kit_run(&kit) && kit.moves == 1);
        kit.fails = LANDMOVE_KIT_NO_CALL;
        CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_WAS_DONE, ""));
    }
}

static void a_silent_git_moves_nothing(ctest_t *test) {
    static const unanswered rows[] = {
        {LANDMOVE_KIT_VERSION, 0, "git: it does not say its version"},
        {LANDMOVE_KIT_PLACE, 0, "git: cannot read the line latest"},
        {LANDMOVE_KIT_TREE, 0, "git: cannot read a commit of the order"},
        {LANDMOVE_KIT_BEFORE, 0, "git: cannot compare the old and the new commit"},
        {LANDMOVE_KIT_BEFORE, 1, "git: cannot compare the new commit and the line"},
        {LANDMOVE_KIT_COMMIT, 0, "git: cannot read a commit of the landing"},
        {LANDMOVE_KIT_COMMIT, 3, "git: cannot read a commit of the landing"},
        {LANDMOVE_KIT_COMMIT, 4, "git: cannot read a commit of the landing"},
        {LANDMOVE_KIT_TREE, 2, "git: cannot read a commit of the landing"},
        {LANDMOVE_KIT_BASE, 0, "git: cannot read a commit of the landing"},
        {LANDMOVE_KIT_JOIN, 0, "git: cannot read a commit of the landing"},
        {LANDMOVE_KIT_ROWS, 0, "git: cannot list the changed files"},
    };
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; row++) {
        landmove_kit_good(&kit);
        kit.fails = rows[row].call;
        kit.fails_after = rows[row].after;
        CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_NOT_DONE, rows[row].why));
        CHECK(test, kit.moves == 0 && kit.place == LANDMOVE_KIT_OLD);
    }
}

static void an_old_git_is_named_and_moves_nothing(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.version = LANDMOVE_GIT_LEAST - 1;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_NOT_DONE, "git: version 2.44 is older than 2.45"));
    CHECK(test, kit.moves == 0);
}

static void a_commit_that_is_missing_is_not_here(ctest_t *test) {
    static const uint32_t missing[] = {LANDMOVE_KIT_OLD, LANDMOVE_KIT_TWO};
    for (size_t row = 0; row < sizeof missing / sizeof missing[0]; row++) {
        landmove_kit_good(&kit);
        kit.commits[missing[row]].missing = true;
        CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_NOT_HERE, "a commit of the order is not here"));
        CHECK(test, kit.moves == 0);
    }
    landmove_kit_good(&kit);
    kit.commits[LANDMOVE_KIT_OFFER_TWO].missing = true;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_NOT_HERE, "an agreed commit is not here") && kit.moves == 0);
}

static void the_line_only_goes_forward(ctest_t *test) {
    static const uint32_t pairs[][2] = {{LANDMOVE_KIT_TWO, LANDMOVE_KIT_OLD}, {LANDMOVE_KIT_OLD, LANDMOVE_KIT_OLD}, {LANDMOVE_KIT_ASIDE, LANDMOVE_KIT_TWO}};
    for (size_t row = 0; row < sizeof pairs / sizeof pairs[0]; row++) {
        landmove_kit_good(&kit);
        kit.place = pairs[row][0];
        kit.order.content.move.old = core_str_from_cstr(kit.commits[pairs[row][0]].commit.hex);
        kit.order.content.move.new = core_str_from_cstr(kit.commits[pairs[row][1]].commit.hex);
        CHECK(test, landmove_kit_run(&kit));
        CHECK(test, landmove_kit_says(&kit, LANDORDER_MOVED_REFUSED, "elsewhere: the new commit does not follow the old one") && kit.moves == 0);
    }
}

static void what_is_left_out_is_refused(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.order.content.move.moves = LANDORDER_MOVES_GOOD;
    CHECK(test, landmove_kit_refuses(&kit, "order-text: only the line latest is moved here"));
    landmove_kit_good(&kit);
    kit.order.content.move.reds = 1;
    kit.order.content.move.red[0] = (landorder_red){core_str_from_cstr("a_test"), LANDORDER_BECAUSE_UNSTEADY, 3};
    CHECK(test, landmove_kit_refuses(&kit, "cleared-reds: a landing with cleared reds is not moved here"));
    landmove_kit_good(&kit);
    kit.order.content.move.repository = core_str_from_cstr("home.git");
    CHECK(test, landmove_kit_refuses(&kit, "order-text: the repository is no path from / of at most 1000 bytes"));
}

static void a_broken_order_is_refused_with_its_line(ctest_t *test) {
    static const char text[] = "landorder move 1\nrepository /home.git\n";
    landmove_kit_good(&kit);
    CHECK(test, landmove_read(&kit.room, core_str_from_cstr(text)));
    CHECK(test, landmove_kit_says(&kit, LANDORDER_MOVED_REFUSED, "order-text: line 3: cut off"));
    CHECK(test, strcmp(kit.room.place.hex, "0000000000000000000000000000000000000000") == 0);
}

static void a_lock_of_git_has_its_own_word(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.git_is_locked = true;
    CHECK(test, landmove_kit_run(&kit) && kit.place == LANDMOVE_KIT_OLD);
    CHECK(test, landmove_kit_says(&kit, LANDORDER_MOVED_NOT_DONE, "git-lock: a lock of git is in the way"));
}

CTEST_SUITE("landmove_move", {"a_lock_of_git_has_its_own_word", a_lock_of_git_has_its_own_word},
            {"a_good_landing_moves_the_line", a_good_landing_moves_the_line},
            {"the_same_order_again_was_done", the_same_order_again_was_done},
            {"it_was_done_also_when_others_landed_on_top", it_was_done_also_when_others_landed_on_top},
            {"a_line_at_another_place_is_not_moved", a_line_at_another_place_is_not_moved}, {"somebody_else_was_faster", somebody_else_was_faster},
            {"somebody_landed_right_after_us", somebody_landed_right_after_us},
            {"a_move_that_git_did_not_make_is_not_done", a_move_that_git_did_not_make_is_not_done},
            {"a_line_that_is_wrong_afterwards_stops_the_line", a_line_that_is_wrong_afterwards_stops_the_line},
            {"a_tree_that_differs_stops_the_line", a_tree_that_differs_stops_the_line},
            {"what_is_not_known_after_the_move_gives_no_answer", what_is_not_known_after_the_move_gives_no_answer},
            {"a_silent_git_moves_nothing", a_silent_git_moves_nothing}, {"an_old_git_is_named_and_moves_nothing", an_old_git_is_named_and_moves_nothing},
            {"a_commit_that_is_missing_is_not_here", a_commit_that_is_missing_is_not_here}, {"the_line_only_goes_forward", the_line_only_goes_forward},
            {"what_is_left_out_is_refused", what_is_left_out_is_refused},
            {"a_broken_order_is_refused_with_its_line", a_broken_order_is_refused_with_its_line})
