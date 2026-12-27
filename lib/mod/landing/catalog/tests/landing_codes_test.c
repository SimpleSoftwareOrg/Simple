#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/landdoor/landdoor.h"
#include "lib/ds/landline/landline.h"
#include "lib/fmt/buildask/buildask.h"
#include "lib/fmt/landquestion/landquestion.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/catalog/landing_codes.h"

typedef struct pair {
    uint32_t here;
    uint32_t there;
    uint32_t number;
} pair;

static void expect_pairs(ctest_t *test, const pair *pairs, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, pairs[index].here, pairs[index].number);
        CHECK_EQ_U64(test, pairs[index].there, pairs[index].number);
    }
}

static void t_codes_are_those_of_the_packages_that_judge(ctest_t *test) {
    static const pair pairs[] = {
        {LANDING_CLASS_USUAL, LANDLINE_USUAL, 0},
        {LANDING_CLASS_LATEST, LANDLINE_REPAIR_OF_LATEST, 1},
        {LANDING_CLASS_PRODUCTION, LANDLINE_REPAIR_FOR_PRODUCTION, 2},
        {LANDING_USE_LATEST, LANDQUESTION_LATEST, 1},
        {LANDING_USE_GOOD, LANDQUESTION_GOOD, 2},
        {LANDING_USE_CHECK, LANDQUESTION_ONE, 3},
        {LANDING_VERDICT_GREEN, BUILDASK_GREEN, 1},
        {LANDING_VERDICT_RED, BUILDASK_RED, 2},
        {LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOT_PROVEN, 3},
        {LANDING_VERDICT_MACHINE_FAULT, BUILDASK_MACHINE_FAULT, 4},
        {LANDING_LEVEL_REHEARSAL, BUILDASK_REHEARSAL, 1},
        {LANDING_LEVEL_SHARED_MACHINE, BUILDASK_SHARED_MACHINE, 2},
        {LANDING_LEVEL_CLEAN_MACHINE, BUILDASK_CLEAN_MACHINE, 3},
        {LANDING_DIGEST_BYTES, SHA256_BYTES, 32},
        {LANDING_STACK_MOST, LANDLINE_REPAIR_STACK, 16},
        {LANDING_CHANGES_MOST, LANDLINE_CHANGES, 64},
        {LANDING_REDS_MOST, LANDLINE_NAMED_REDS, 16},
    };
    expect_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

static void t_reasons_of_the_door_are_those_of_landdoor_and_one_more(ctest_t *test) {
    static const pair pairs[] = {
        {LANDING_REASON_NONE, LANDDOOR_NO_REASON, 0},
        {LANDING_REASON_OTHER_WRITER, LANDDOOR_OTHER_WRITER, 1},
        {LANDING_REASON_OLD_NUMBER, LANDDOOR_OLD_NUMBER, 2},
        {LANDING_REASON_ONE_COPY, LANDDOOR_ONE_COPY, 3},
        {LANDING_REASON_WRONG_TREE, LANDDOOR_WRONG_TREE, 4},
        {LANDING_REASON_ANSWER_WITHDRAWN, LANDDOOR_ANSWER_WITHDRAWN, 5},
        {LANDING_REASON_STOPPED, LANDDOOR_STOPPED, 6},
        {LANDING_REASON_GOOD_BEHIND, LANDDOOR_GOOD_BEHIND, 7},
        {LANDING_REASON_NOT_TOLD, LANDDOOR_GOOD_BEHIND + 1, 8},
    };
    expect_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

typedef struct code {
    uint32_t here;
    uint32_t number;
} code;

static void expect_codes(ctest_t *test, const code *codes, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK_EQ_U64(test, codes[index].here, codes[index].number);
}

static void t_codes_of_a_change_keep_their_numbers(ctest_t *test) {
    static const code codes[] = {
        {LANDING_WORD_ITEM, 1}, {LANDING_WORD_PR, 2}, {LANDING_WORD_PUSH, 3}, {LANDING_SOURCE_HOOK, 1},
        {LANDING_SOURCE_RULE, 2}, {LANDING_TREE_GIT, 1}, {LANDING_AGREES_READ, 1}, {LANDING_AGREES_BREAKS, 2},
        {LANDING_AGREES_PROTECTED, 3}, {LANDING_AGREES_TAKEN_BACK, 4}, {LANDING_AGREES_READ_AFTER, 5},
        {LANDING_ROLE_READER, 1}, {LANDING_ROLE_OWNER, 2}, {LANDING_ROLE_RULE, 3}, {LANDING_SAYS_NO_READER, 1},
        {LANDING_SAYS_NO_OWNER, 2}, {LANDING_SAYS_NO_STOPPED, 3}, {LANDING_WISH_FIRST, 1}, {LANDING_WISH_OUT, 2},
        {LANDING_WISH_STOP, 3}, {LANDING_WISH_OPEN, 4}, {LANDING_RESULT_TAKEN, 1}, {LANDING_RESULT_TAKEN_ALREADY, 2},
        {LANDING_RESULT_REFUSED, 3}, {LANDING_RESULT_TAKEN_FOR_LATER, 4}, {LANDING_REFUSED_NOT, 0},
        {LANDING_REFUSED_FULL, 1}, {LANDING_REFUSED_NO_CHANGE, 2}, {LANDING_REFUSED_OLD_VERSION, 3},
        {LANDING_REFUSED_OTHER_COMMIT, 4}, {LANDING_REFUSED_OWN_CHANGE, 5}, {LANDING_REFUSED_LANDS_ALREADY, 6},
        {LANDING_REFUSED_LANDING_OPEN, 7}, {LANDING_REFUSED_NO_LANDING, 8}, {LANDING_REFUSED_NOT_FOR_PERSON, 9},
        {LANDING_REFUSED_SAME_COMMIT, 10}, {LANDING_REFUSED_FOLDER_NOT_NAMED, 11}, {LANDING_REFUSED_OTHER_PERSON, 12},
        {LANDING_REFUSED_NOT_YET, 13},
        {LANDING_HELD_NOT, 0}, {LANDING_HELD_NO_FIT, 1}, {LANDING_HELD_RED_AHEAD, 2}, {LANDING_HELD_TWO_READERS, 3},
        {LANDING_HELD_OWNER, 4}, {LANDING_LEFT_WITHDRAWN, 1}, {LANDING_LEFT_RED, 2}, {LANDING_LEFT_RED_TOGETHER, 3},
        {LANDING_LEFT_NO_FIT, 4}, {LANDING_LEFT_SLOW, 5}, {LANDING_LEFT_UNSTEADY, 6}, {LANDING_LEFT_NEW_VERSION, 7},
        {LANDING_LEFT_READER_NO, 8}, {LANDING_LEFT_REFUSED, 9}, {LANDING_LEFT_STOPPED, 10}, {LANDING_LEFT_RULE, 11},
        {LANDING_LEFT_NOT_HERE, 12},
    };
    expect_codes(test, codes, sizeof codes / sizeof codes[0]);
}

static void t_codes_of_a_trial_keep_their_numbers(ctest_t *test) {
    static const code codes[] = {
        {LANDING_PLACE_NONE, 0}, {LANDING_PLACE_AHEAD, 1}, {LANDING_FIT_TREES, 1}, {LANDING_FIT_COMMITS, 2},
        {LANDING_FIT_UNDO, 3}, {LANDING_RUN_ENDED, 1}, {LANDING_RUN_SIGNAL, 2}, {LANDING_RUN_TIME_OVER, 3},
        {LANDING_RUN_NOT_STARTED, 4}, {LANDING_RUN_NOT_KNOWN, 5}, {LANDING_RUN_HANGS, 6}, {LANDING_FITTED_FITS, 1},
        {LANDING_FITTED_NOT_LATEST, 2}, {LANDING_FITTED_NOT_AHEAD, 3}, {LANDING_FITTED_MAKE_AGAIN, 4},
        {LANDING_FITTED_NOT_KNOWN, 5}, {LANDING_FITTED_NOT_HERE, 6}, {LANDING_FITTED_LATEST_NOT_HERE, 7},
        {LANDING_BUILT_ON_NOT_KNOWN, 0},
        {LANDING_BUILT_ON_NOTHING, 1}, {LANDING_BUILT_ON_SAME_FOLDERS, 2}, {LANDING_BUILT_ON_USERS, 3},
        {LANDING_LAYOUT_NOT_KNOWN, 0}, {LANDING_LAYOUT_SAME, 1}, {LANDING_LAYOUT_CHANGED, 2},
        {LANDING_GUARD_NOT_KNOWN, 0}, {LANDING_GUARD_NOBODY, 1}, {LANDING_GUARD_TWO_READERS, 2},
        {LANDING_GUARD_OWNER, 3}, {LANDING_GUARD_JUDGE, 4}, {LANDING_FORM_GREEN, 1}, {LANDING_FORM_LIST, 2},
        {LANDING_ASKS_ALONE, 1}, {LANDING_ASKS_STACK, 2}, {LANDING_ASKS_WHOSE_RED, 3}, {LANDING_ASKS_WHOLE, 4},
        {LANDING_ASKS_AGAIN, 5}, {LANDING_ASKS_REPAIRS, 6}, {LANDING_CAME_ANSWER, 1}, {LANDING_CAME_WITHDRAWN, 2},
        {LANDING_CAME_NOT_READABLE, 3}, {LANDING_VERDICT_NO_ANSWER, 5}, {LANDING_VERDICT_OTHER_QUESTION, 6},
        {LANDING_VERDICT_LOWER_LEVEL, 7}, {LANDING_LEVEL_NONE, 0}, {LANDING_DROPPED_NOT_IN_LINE, 1},
        {LANDING_DROPPED_SEARCH_OVER, 2}, {LANDING_DROPPED_NEWER_QUESTION, 3}, {LANDING_CLEARED_UNSTEADY, 1},
        {LANDING_CLEARED_OWED, 2}, {LANDING_CLEARED_AGREED, 3},
    };
    expect_codes(test, codes, sizeof codes / sizeof codes[0]);
}

static void t_codes_of_a_line_keep_their_numbers(ctest_t *test) {
    static const code codes[] = {
        {LANDING_LINE_LATEST, 1}, {LANDING_LINE_GOOD, 2}, {LANDING_LINE_RELEASE_MARK, 3},
        {LANDING_WITHDRAWN_BY_BUILDS, 1}, {LANDING_WITHDRAWN_MACHINE, 2}, {LANDING_WITHDRAWN_PERSON, 3},
        {LANDING_WITHDRAWN_LATE_RED, 4}, {LANDING_MACHINE_DOUBTED, 1}, {LANDING_MACHINE_TRUSTED, 2},
        {LANDING_PROGRAM_MOVE, 1}, {LANDING_PROGRAM_COPY, 2}, {LANDING_SAID_DONE, 1}, {LANDING_SAID_WAS_DONE, 2},
        {LANDING_SAID_REFUSED, 3}, {LANDING_SAID_NOT_DONE, 4}, {LANDING_SAID_MOVED_BY_OTHER, 5},
        {LANDING_SAID_STOP_THE_LINE, 6}, {LANDING_SAID_NOT_REACHED, 7}, {LANDING_SAID_NOT_KNOWN, 8},
        {LANDING_WONT_NOT, 0}, {LANDING_WONT_ELSEWHERE, 1}, {LANDING_WONT_NO_PROOF, 2}, {LANDING_WONT_CLEARED_REDS, 3},
        {LANDING_WONT_NOT_WHAT_WAS_READ, 4}, {LANDING_WONT_YES_MISSING, 5}, {LANDING_WONT_SECRET, 6},
        {LANDING_WONT_NOT_THAT_UNDOING, 7}, {LANDING_WONT_COMMIT_LINES, 8}, {LANDING_WONT_OLD_WRITER, 9},
        {LANDING_WONT_NAME_NOT_LISTED, 10}, {LANDING_WONT_BY_PLACE, 11}, {LANDING_WONT_ORDER_TEXT, 12},
        {LANDING_WONT_JUDGE_ALONE, 13}, {LANDING_WONT_NOT_HERE, 14}, {LANDING_MARK_RED, 1},
        {LANDING_MARK_GREEN_AGAIN, 2}, {LANDING_FAULT_NONE, 0}, {LANDING_FAULT_THIS_LANDING, 1},
        {LANDING_FAULT_OLD_TREE, 2}, {LANDING_FAULT_NOT_SEARCHED, 3}, {LANDING_OWES_OPEN, 1},
        {LANDING_OWES_RED_AGAIN, 2}, {LANDING_OWES_PAID, 3}, {LANDING_OWES_ITEM_KNOWN, 4}, {LANDING_GOOD_STANDS, 1},
        {LANDING_GOOD_DOUBTED, 2}, {LANDING_DOOR_BEGINS, 1}, {LANDING_DOOR_ENDS, 2}, {LANDING_WAY_OPEN, 1},
        {LANDING_WAY_REPAIRS, 2}, {LANDING_WAY_SHUT, 3}, {LANDING_SORT_SECOND_MACHINE, 1}, {LANDING_SORT_PUBLIC, 2},
        {LANDING_COPIED_DONE, 1}, {LANDING_COPIED_WAS_DONE, 2}, {LANDING_COPIED_FOREIGN, 3},
        {LANDING_COPIED_BY_PLACE, 4}, {LANDING_COPIED_NOT_REACHED, 5}, {LANDING_COPIED_SECRET, 6},
        {LANDING_COPIED_NAME_NOT_LISTED, 7}, {LANDING_COPIED_NOT_KNOWN, 8}, {LANDING_TASK_UNSTEADY, 1},
        {LANDING_TASK_OWED, 2}, {LANDING_TASK_OUTSIDE, 3}, {LANDING_TASK_RED_LANDING, 4}, {LANDING_TASK_TAKEN_BACK, 5},
        {LANDING_TASK_FOREIGN_COMMIT, 6}, {LANDING_TASK_WRONG_TREE, 7}, {LANDING_TASK_SECRET, 8},
        {LANDING_TASK_GOOD_STUCK, 9}, {LANDING_WHY_NOT_FEW_REDS, 1}, {LANDING_WHY_NOT_FEW_GREENS, 2},
        {LANDING_WHY_NOT_UNSTEADY, 4}, {LANDING_WHY_NOT_NO_FIT, 8}, {LANDING_WHY_NOT_LATER_WORK, 16},
        {LANDING_WHY_NOT_LAYOUT, 32}, {LANDING_WHY_NOT_IS_UNDOING, 64}, {LANDING_WHY_NOT_TWO_A_DAY, 128},
        {LANDING_WHY_NOT_WENT_BACK, 256}, {LANDING_WHY_NOT_PROTECTED, 512},
    };
    expect_codes(test, codes, sizeof codes / sizeof codes[0]);
}

CTEST_SUITE("landing_codes",
            {"codes_are_those_of_the_packages_that_judge", t_codes_are_those_of_the_packages_that_judge},
            {"reasons_of_the_door_are_those_of_landdoor_and_one_more", t_reasons_of_the_door_are_those_of_landdoor_and_one_more},
            {"codes_of_a_change_keep_their_numbers", t_codes_of_a_change_keep_their_numbers},
            {"codes_of_a_trial_keep_their_numbers", t_codes_of_a_trial_keep_their_numbers},
            {"codes_of_a_line_keep_their_numbers", t_codes_of_a_line_keep_their_numbers})
