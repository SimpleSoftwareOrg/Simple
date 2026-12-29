#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkfigures/checkfigures.h"
#include "lib/ds/checkfigures/tests/checkfigures_kit.h"

enum { ROWS = 32, FIRST = 1000, RUNS = 400, CORNERS = 3 };

static checkfigures_rc put(uint32_t index) {
    checkfigures_totals totals = checkfigures_kit_month();
    totals.check = FIRST + index;
    totals.corner = index % CORNERS;
    totals.runs = RUNS + index;
    return checkfigures_kit_put(&totals);
}

static checkfigures_row *fill(ctest_t *test, uint32_t capacity) {
    checkfigures_row *rows = checkfigures_kit_begin(capacity);
    for (uint32_t index = 0; index < capacity; index++) CHECK_EQ_U64(test, put(index), CHECKFIGURES_APPLIED);
    return rows;
}

static uint32_t found(const checkfigures_row *rows, uint32_t capacity, uint32_t checks) {
    uint32_t count = checkfigures_count(rows, capacity);
    uint32_t good = 0;
    for (uint32_t index = 0; index < checks; index++) {
        const checkfigures_row *row = checkfigures_find(rows, capacity, FIRST + index, index % CORNERS);
        if (row != NULL && row < rows + count && row->runs == RUNS + index) good++;
    }
    return good;
}

static void leaves_and_makes_room(ctest_t *test, uint32_t capacity, uint32_t gone) {
    checkfigures_row *rows = fill(test, capacity);
    CHECK_EQ_U64(test, put(capacity), CHECKFIGURES_FULL);
    CHECK_EQ_U64(test, checkfigures_kit_leave(FIRST + gone), CHECKFIGURES_APPLIED);
    CHECK(test, checkfigures_find(rows, capacity, FIRST + gone, gone % CORNERS) == NULL);
    CHECK_EQ_U64(test, checkfigures_count(rows, capacity), capacity - 1u);
    CHECK_EQ_U64(test, found(rows, capacity, capacity), capacity - 1u);
    CHECK_EQ_U64(test, put(capacity), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, found(rows, capacity, capacity + 1u), capacity);
    CHECK_EQ_U64(test, put(gone), CHECKFIGURES_FULL);
    CHECK(test, checkfigures_kit_outside_untouched());
}

static void t_a_check_that_left_makes_room(ctest_t *test) {
    leaves_and_makes_room(test, ROWS, 0);
    leaves_and_makes_room(test, ROWS, ROWS / 2);
    leaves_and_makes_room(test, ROWS, ROWS - 1);
    for (uint32_t capacity = 1; capacity < ROWS; capacity++) {
        for (uint32_t gone = 0; gone < capacity; gone++) leaves_and_makes_room(test, capacity, gone);
    }
}

static void t_the_last_row_takes_the_free_place(ctest_t *test) {
    checkfigures_row *rows = fill(test, 4);
    (void)checkfigures_kit_leave(FIRST + 1);
    CHECK_EQ_U64(test, rows[0].check, FIRST);
    CHECK_EQ_U64(test, rows[1].check, FIRST + 3);
    CHECK_EQ_U64(test, rows[2].check, FIRST + 2);
    CHECK_EQ_U64(test, rows[3].check, 0);
}

static void t_a_check_leaves_in_every_corner(ctest_t *test) {
    checkfigures_row *rows = checkfigures_kit_begin(ROWS);
    for (uint32_t index = 0; index < ROWS; index++) (void)checkfigures_kit_put_check(FIRST + index % 2, index);
    CHECK_EQ_U64(test, checkfigures_kit_leave(FIRST), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_count(rows, ROWS), ROWS / 2);
    for (uint32_t index = 0; index < ROWS; index++) {
        CHECK_EQ_U64(test, checkfigures_kit_row(FIRST + index % 2, index).check, index % 2 == 0 ? 0 : FIRST + 1);
    }
    CHECK_EQ_U64(test, checkfigures_kit_leave(FIRST + 1), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_count(rows, ROWS), 0);
}

static void t_a_check_that_comes_back_starts_empty(ctest_t *test) {
    checkfigures_totals month = checkfigures_kit_month();
    (void)checkfigures_kit_begin(ROWS);
    (void)checkfigures_kit_put(&month);
    (void)checkfigures_kit_miss();
    (void)checkfigures_kit_back();
    CHECK_EQ_U64(test, checkfigures_kit_leave(month.check), CHECKFIGURES_APPLIED);
    month.version++;
    month.series = 1;
    month.runs = 1;
    CHECK_EQ_U64(test, checkfigures_kit_put(&month), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_look().runs, 1);
    CHECK_EQ_U64(test, checkfigures_kit_look().misses, 0);
    CHECK_EQ_U64(test, checkfigures_kit_look().back_runs, 0);
}

static void t_who_is_not_there_cannot_leave(ctest_t *test) {
    checkfigures_row *rows = checkfigures_kit_begin(ROWS);
    put(0);
    checkfigures_kit_remember();
    CHECK_EQ_U64(test, checkfigures_kit_leave(FIRST + 1), CHECKFIGURES_NO_SUCH_ROW);
    CHECK_EQ_U64(test, checkfigures_kit_leave(0), CHECKFIGURES_NO_SUCH_ROW);
    CHECK_EQ_U64(test, checkfigures_leave(rows, 0, FIRST), CHECKFIGURES_NO_SUCH_ROW);
    CHECK(test, checkfigures_kit_unchanged());
}

CTEST_SUITE("checkfigures_leave",
            {"a_check_that_left_makes_room", t_a_check_that_left_makes_room},
            {"the_last_row_takes_the_free_place", t_the_last_row_takes_the_free_place},
            {"a_check_leaves_in_every_corner", t_a_check_leaves_in_every_corner},
            {"a_check_that_comes_back_starts_empty", t_a_check_that_comes_back_starts_empty},
            {"who_is_not_there_cannot_leave", t_who_is_not_there_cannot_leave})
