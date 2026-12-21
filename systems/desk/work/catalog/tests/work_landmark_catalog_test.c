#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/desk/work/catalog/work_catalog.h"

static void t_work_landmark_entries_pin_kinds_sizes_and_borders(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_GUEST_LANDMARK_WANTED, 8269);
    CHECK_EQ_U64(test, WORK_GUEST_LANDMARK_CHECKED, 8270);
    CHECK_EQ_U64(test, sizeof(work_guest_landmark_wanted), 48);
    CHECK_EQ_U64(test, sizeof(work_guest_landmark_checked), 16);
    CHECK_EQ_I64(test, work_catalog.entries[77]->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, work_catalog.entries[78]->border, EV_EXTERNAL);
}

static void t_work_landmark_question_kind_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_QKIND_STEP, 1);
    CHECK_EQ_U64(test, WORK_QKIND_PREVIEW, 2);
    CHECK_EQ_U64(test, WORK_QKIND_READBACK, 3);
    CHECK_EQ_U64(test, WORK_QKIND_LANDMARK, 4);
    CHECK_EQ_U64(test, WORK_QKIND_MAX, 4);
}

CTEST_SUITE("work_landmark_catalog",
            {"landmark_entries_pin_kinds_sizes_and_borders",
             t_work_landmark_entries_pin_kinds_sizes_and_borders},
            {"landmark_question_kind_is_pinned", t_work_landmark_question_kind_is_pinned})
