#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/shared/picture_people/tests/picture_people_bench.h"

enum { POSTING_UNSET = 3, AUTHORIZE_ACTION_ROWS = 12 };

typedef struct authorize_action_row {
    uint8_t role;
    uint8_t approval;
    bool edits;
    bool approves;
} authorize_action_row;

static const authorize_action_row authorize_action_rows[AUTHORIZE_ACTION_ROWS] = {
    {POSTING_UNSET, 0, false, false},
    {POSTING_UNSET, 1, false, false},
    {POSTING_UNSET, 2, false, true},
    {0, 0, false, false},
    {0, 1, false, false},
    {0, 2, false, true},
    {1, 0, false, false},
    {1, 1, false, false},
    {1, 2, false, true},
    {2, 0, true, false},
    {2, 1, true, false},
    {2, 2, true, true},
};

static void posting_facts(const authorize_action_row *row) {
    picture_people_bench_open();
    picture_people_bench_added(1, "ada@x.test");
    if (row->role != POSTING_UNSET) picture_people_bench_editor(1, row->role);
    if (row->approval != 0) picture_people_bench_approver(1, row->approval == 2 ? 1 : 0);
}

static void t_the_12_combinations_answer_as_authorize_action(ctest_t *test) {
    for (uint32_t index = 0; index < AUTHORIZE_ACTION_ROWS; index++) {
        const authorize_action_row *row = &authorize_action_rows[index];
        uint32_t person = 0;
        posting_facts(row);
        uint32_t right = picture_people_bench_right("ada@x.test", &person);
        CHECK_EQ_U64(test, (right & PICTURE_PEOPLE_APPROVES) != 0, row->approves);
        CHECK_EQ_U64(test, (right & PICTURE_PEOPLE_BRINGS) != 0, row->edits);
    }
}

CTEST_SUITE("picture_people_posting",
            {"the_12_combinations_answer_as_authorize_action", t_the_12_combinations_answer_as_authorize_action})
