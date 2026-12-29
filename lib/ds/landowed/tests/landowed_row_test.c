#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landowed/landowed.h"
#include "lib/ds/landowed/tests/landowed_kit.h"

enum { FOLDER = 40, CHECK = LANDOWED_KIT_CHECK, TASK = 321, OPENED = 5, REPAIRED = 9, DAY_S = 86400 };

static landowed g_table;

static const landowed_change first = {11, 1};
static const landowed_change second = {12, 1};
static const landowed_red red = {FOLDER, CHECK};
static const landowed_red other_folder = {FOLDER + 1, CHECK};
static const landowed_red other_check = {FOLDER, CHECK + 1};
static const landowed_build nothing_red = {0};

static void begin(void) {
    memset(&g_table, 0, sizeof g_table);
}

static void t_a_row_says_what_is_owed_by_whom_and_since_when(ctest_t *test) {
    const landowed_row wanted = {FOLDER, CHECK, first.change, OPENED, OPENED, LANDOWED_KIT_TIME + OPENED, TASK};
    begin();
    CHECK_EQ_U64(test, landowed_kit_break(&g_table, OPENED, first, red), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, g_table.rows[0].task, 0);
    CHECK_EQ_U64(test, landowed_kit_task(&g_table, red, TASK), LANDOWED_APPLIED);
    CHECK_EQ_MEM(test, &g_table.rows[0], sizeof wanted, &wanted, sizeof wanted);
}

static void t_a_repair_closes_only_its_own_row(ctest_t *test) {
    static const landowed_red reds[] = {{FOLDER + 1, CHECK}, {FOLDER, CHECK}, {FOLDER, CHECK + 1}};
    const landowed_build build = {&first, reds, 1, 3};
    begin();
    (void)landowed_kit_name(&g_table, first, FOLDER, 2);
    (void)landowed_kit_agree(&g_table, first);
    CHECK_EQ_U64(test, landowed_kit_land(&g_table, 1, &build), LANDOWED_APPLIED);
    (void)landowed_kit_land(&g_table, 2, &nothing_red);
    CHECK_EQ_U64(test, g_table.row_count, 3);
    CHECK_EQ_U64(test, landowed_kit_green(&g_table, 2, red), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, g_table.row_count, 2);
    CHECK_EQ_U64(test, landowed_look(&g_table, &nothing_red, &red).why, LANDOWED_NOT_NAMED);
    CHECK_EQ_U64(test, landowed_look(&g_table, &nothing_red, &other_folder).why, LANDOWED_OWED);
    CHECK_EQ_U64(test, landowed_look(&g_table, &nothing_red, &other_check).why, LANDOWED_OWED);
    CHECK_EQ_U64(test, landowed_kit_green(&g_table, 2, red), LANDOWED_NOT_OWED);
}

static void t_a_green_counts_only_after_the_last_red(ctest_t *test) {
    begin();
    (void)landowed_kit_break(&g_table, OPENED, first, red);
    CHECK_EQ_U64(test, landowed_kit_green(&g_table, OPENED, red), LANDOWED_OLD_GREEN);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, OPENED + 1, second, red), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_green(&g_table, OPENED + 1, red), LANDOWED_OLD_GREEN);
    CHECK_EQ_U64(test, landowed_kit_green(&g_table, OPENED + 2, red), LANDOWED_NO_SUCH_LANDING);
    (void)landowed_kit_land(&g_table, OPENED + 2, &nothing_red);
    CHECK_EQ_U64(test, landowed_kit_green(&g_table, OPENED + 2, red), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, g_table.row_count, 0);
}

static void t_good_stays_before_the_landing_that_opened_a_row(ctest_t *test) {
    begin();
    (void)landowed_kit_break(&g_table, OPENED, first, red);
    (void)landowed_kit_break(&g_table, OPENED + 1, second, other_folder);
    (void)landowed_kit_land(&g_table, REPAIRED, &nothing_red);
    CHECK(test, !landowed_holds_good(&g_table, OPENED - 1));
    CHECK(test, landowed_holds_good(&g_table, OPENED));
    CHECK(test, landowed_holds_good(&g_table, REPAIRED));
    (void)landowed_kit_green(&g_table, REPAIRED, red);
    CHECK(test, !landowed_holds_good(&g_table, OPENED));
    CHECK(test, landowed_holds_good(&g_table, OPENED + 1));
    (void)landowed_kit_green(&g_table, REPAIRED, other_folder);
    CHECK(test, !landowed_holds_good(&g_table, REPAIRED));
}

static void t_a_row_is_overdue_after_a_day(ctest_t *test) {
    const landowed_row row = {.since_s = LANDOWED_KIT_TIME};
    CHECK(test, !landowed_overdue(&row, LANDOWED_KIT_TIME + DAY_S - 1));
    CHECK(test, landowed_overdue(&row, LANDOWED_KIT_TIME + DAY_S));
    CHECK(test, !landowed_overdue(&row, LANDOWED_KIT_TIME - 1));
}

static void t_the_clock_of_a_row_does_not_begin_again(ctest_t *test) {
    begin();
    (void)landowed_kit_break(&g_table, 1, first, red);
    (void)landowed_kit_land_one(&g_table, DAY_S, second, red);
    CHECK(test, landowed_overdue(&g_table.rows[0], LANDOWED_KIT_TIME + 1 + DAY_S));
}

CTEST_SUITE("landowed_row",
            {"a_row_says_what_is_owed_by_whom_and_since_when", t_a_row_says_what_is_owed_by_whom_and_since_when},
            {"a_repair_closes_only_its_own_row", t_a_repair_closes_only_its_own_row},
            {"a_green_counts_only_after_the_last_red", t_a_green_counts_only_after_the_last_red},
            {"good_stays_before_the_landing_that_opened_a_row", t_good_stays_before_the_landing_that_opened_a_row},
            {"a_row_is_overdue_after_a_day", t_a_row_is_overdue_after_a_day},
            {"the_clock_of_a_row_does_not_begin_again", t_the_clock_of_a_row_does_not_begin_again})
