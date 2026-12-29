#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landowed/landowed.h"
#include "lib/ds/landowed/tests/landowed_kit.h"

enum { FOLDER = 40, CHECK = LANDOWED_KIT_CHECK, NO_KIND = 200, TASK = 321 };

static landowed g_table;
static landowed g_before;
static landowed_red g_reds[LANDOWED_ROWS + 1];

static const landowed_change first = {11, 2};
static const landowed_change second = {12, 1};
static const landowed_red red = {FOLDER, CHECK};
static const landowed_red unknown = {FOLDER, CHECK - 1};

static void begin(uint32_t rows) {
    const landowed_build build = {&first, g_reds, 1, rows};
    memset(&g_table, 0, sizeof g_table);
    for (uint32_t index = 0; index <= LANDOWED_ROWS; index++) g_reds[index] = (landowed_red){FOLDER, CHECK + index};
    (void)landowed_kit_name(&g_table, first, FOLDER, 1);
    (void)landowed_kit_agree(&g_table, first);
    if (rows != 0) (void)landowed_kit_land(&g_table, 1, &build);
}

static void remember(void) {
    memcpy(&g_before, &g_table, sizeof g_before);
}

static void refused(ctest_t *test, landowed_rc answer, landowed_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK_EQ_MEM(test, &g_table, sizeof g_table, &g_before, sizeof g_before);
}

static void name_second(void) {
    (void)landowed_kit_name(&g_table, second, FOLDER, 1);
    (void)landowed_kit_agree(&g_table, second);
    remember();
}

static void t_the_257th_row_is_refused_and_nothing_is_forgotten(ctest_t *test) {
    begin(LANDOWED_ROWS);
    CHECK_EQ_U64(test, g_table.row_count, LANDOWED_ROWS);
    name_second();
    refused(test, landowed_kit_land_one(&g_table, 2, second, g_reds[LANDOWED_ROWS]), LANDOWED_ROWS_FULL);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 2, second, red), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_land(&g_table, 3, &(landowed_build){0}), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_green(&g_table, 3, red), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_break(&g_table, 4, second, g_reds[LANDOWED_ROWS]), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, g_table.row_count, LANDOWED_ROWS);
}

static void t_a_landing_enters_all_its_rows_or_none(ctest_t *test) {
    const landowed_build two = {&second, &g_reds[LANDOWED_ROWS - 1], 1, 2};
    begin(LANDOWED_ROWS - 1);
    name_second();
    refused(test, landowed_kit_land(&g_table, 2, &two), LANDOWED_ROWS_FULL);
}

static void t_one_check_in_two_folders_needs_two_rows(ctest_t *test) {
    const landowed_red two[] = {{FOLDER, CHECK + LANDOWED_ROWS}, {FOLDER + 1, CHECK + LANDOWED_ROWS}};
    const landowed_build build = {&second, two, 1, 2};
    begin(LANDOWED_ROWS - 1);
    (void)landowed_kit_name(&g_table, second, FOLDER, 2);
    (void)landowed_kit_agree(&g_table, second);
    remember();
    CHECK_EQ_U64(test, g_table.row_count, LANDOWED_ROWS - 1);
    CHECK_EQ_U64(test, landowed_may_land(&g_table, &build), LANDOWED_ROWS_FULL);
    refused(test, landowed_kit_land(&g_table, 2, &build), LANDOWED_ROWS_FULL);
}

static void t_a_red_that_is_told_twice_takes_one_row(ctest_t *test) {
    landowed_red twice[2];
    const landowed_build build = {&second, twice, 1, 2};
    begin(LANDOWED_ROWS - 1);
    twice[0] = g_reds[LANDOWED_ROWS - 1];
    twice[1] = twice[0];
    name_second();
    CHECK_EQ_U64(test, landowed_kit_land(&g_table, 2, &build), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, g_table.row_count, LANDOWED_ROWS);
}

static void t_the_33rd_folder_is_refused(ctest_t *test) {
    begin(1);
    remember();
    refused(test, landowed_kit_name(&g_table, second, FOLDER, LANDOWED_FOLDERS + 1), LANDOWED_TOO_MANY_FOLDERS);
    refused(test, landowed_kit_name(&g_table, second, FOLDER, 0), LANDOWED_NO_FOLDERS);
    CHECK_EQ_U64(test, landowed_kit_name(&g_table, second, FOLDER, LANDOWED_FOLDERS), LANDOWED_APPLIED);
    (void)landowed_kit_agree(&g_table, second);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 2, second, (landowed_red){FOLDER + LANDOWED_FOLDERS, CHECK}), LANDOWED_RED_NOT_NAMED);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 2, second, (landowed_red){FOLDER + LANDOWED_FOLDERS - 1, CHECK}), LANDOWED_APPLIED);
}

static void t_the_65th_offer_is_refused(ctest_t *test) {
    memset(&g_table, 0, sizeof g_table);
    for (uint32_t change = 1; change <= LANDOWED_OFFERS; change++) (void)landowed_kit_name(&g_table, (landowed_change){change, 1}, FOLDER, 1);
    CHECK_EQ_U64(test, g_table.offer_count, LANDOWED_OFFERS);
    remember();
    refused(test, landowed_kit_name(&g_table, (landowed_change){LANDOWED_OFFERS + 1, 1}, FOLDER, 1), LANDOWED_OFFERS_FULL);
    CHECK_EQ_U64(test, landowed_kit_name(&g_table, (landowed_change){1, 2}, FOLDER, 1), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_gone(&g_table, 2), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_name(&g_table, (landowed_change){LANDOWED_OFFERS + 1, 1}, FOLDER, 1), LANDOWED_APPLIED);
}

static void t_an_offer_is_named_and_agreed_once(ctest_t *test) {
    begin(0);
    remember();
    refused(test, landowed_kit_name(&g_table, first, FOLDER + 1, 1), LANDOWED_OLD_VERSION);
    refused(test, landowed_kit_name(&g_table, (landowed_change){first.change, first.version - 1}, FOLDER, 1), LANDOWED_OLD_VERSION);
    refused(test, landowed_kit_agree(&g_table, first), LANDOWED_AGREED_ALREADY);
    refused(test, landowed_kit_agree(&g_table, second), LANDOWED_NO_SUCH_OFFER);
    refused(test, landowed_kit_gone(&g_table, second.change), LANDOWED_NO_SUCH_OFFER);
}

static void t_a_refused_fact_about_a_row_changes_nothing(ctest_t *test) {
    begin(1);
    name_second();
    refused(test, landowed_kit_land_one(&g_table, 1, second, red), LANDOWED_OLD_LANDING);
    refused(test, landowed_kit_land_one(&g_table, 2, first, unknown), LANDOWED_RED_NOT_NAMED);
    refused(test, landowed_kit_task(&g_table, unknown, TASK), LANDOWED_NOT_OWED);
    refused(test, landowed_kit_task(&g_table, red, 0), LANDOWED_NO_TASK);
    refused(test, landowed_kit_green(&g_table, 1, unknown), LANDOWED_NOT_OWED);
    refused(test, landowed_kit_green(&g_table, 1, red), LANDOWED_OLD_GREEN);
    refused(test, landowed_kit_green(&g_table, 2, red), LANDOWED_NO_SUCH_LANDING);
}

static void t_a_fact_without_a_kind(ctest_t *test) {
    begin(1);
    remember();
    refused(test, landowed_apply(&g_table, &(landowed_fact){.kind = LANDOWED_NO_FACT}), LANDOWED_UNKNOWN_FACT);
    refused(test, landowed_apply(&g_table, &(landowed_fact){.kind = (landowed_kind)(LANDOWED_CHECK_GREEN + 1)}), LANDOWED_UNKNOWN_FACT);
    refused(test, landowed_apply(&g_table, &(landowed_fact){.kind = (landowed_kind)NO_KIND}), LANDOWED_UNKNOWN_FACT);
}

CTEST_SUITE("landowed_limits",
            {"the_257th_row_is_refused_and_nothing_is_forgotten", t_the_257th_row_is_refused_and_nothing_is_forgotten},
            {"a_landing_enters_all_its_rows_or_none", t_a_landing_enters_all_its_rows_or_none},
            {"one_check_in_two_folders_needs_two_rows", t_one_check_in_two_folders_needs_two_rows},
            {"a_red_that_is_told_twice_takes_one_row", t_a_red_that_is_told_twice_takes_one_row},
            {"the_33rd_folder_is_refused", t_the_33rd_folder_is_refused},
            {"the_65th_offer_is_refused", t_the_65th_offer_is_refused},
            {"an_offer_is_named_and_agreed_once", t_an_offer_is_named_and_agreed_once},
            {"a_refused_fact_about_a_row_changes_nothing", t_a_refused_fact_about_a_row_changes_nothing},
            {"a_fact_without_a_kind", t_a_fact_without_a_kind})
