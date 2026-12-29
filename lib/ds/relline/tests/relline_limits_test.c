#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/relline/relline.h"
#include "lib/ds/relline/tests/relline_kit.h"

enum { MANY = RELLINE_CHANGES + 1, REPAIRS = RELLINE_REPAIRS + 1 };

static relline g_line;
static relline g_before;
static relline_landed g_rows[MANY];

static relline_answer cut(uint32_t count, relline_order order) {
    order.landed = count != 0 ? g_rows : NULL;
    order.landed_count = count;
    return relline_cut(&g_line, &order);
}

static void refused(ctest_t *test, uint32_t count, relline_order order, relline_rc wanted) {
    relline_answer answer;
    memcpy(&g_before, &g_line, sizeof g_before);
    answer = cut(count, order);
    CHECK_EQ_U64(test, answer.rc, wanted);
    CHECK_EQ_U64(test, answer.number, 0);
    CHECK(test, !answer.complete);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void t_the_seventeenth_app_is_refused(ctest_t *test) {
    relline_kit_rows(g_rows);
    CHECK(test, relline_kit_story(&g_line, g_rows));
    memcpy(&g_before, &g_line, sizeof g_before);
    CHECK(test, !relline_begin(&g_line, RELLINE_APPS));
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
    CHECK(test, relline_begin(&g_line, RELLINE_APPS - 1));
    memset(&g_before, 0, sizeof g_before);
    g_before.app = RELLINE_APPS - 1;
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void t_the_513th_change_is_refused(ctest_t *test) {
    relline_order order = relline_kit_order(NULL, 0, 1, 0);
    for (uint32_t index = 0; index < MANY; index++) {
        g_rows[index] = (relline_landed){.change = {.approval = 1, .number = index + 1, .version = 1}, .apps = 1};
    }
    (void)relline_begin(&g_line, 0);
    CHECK_EQ_U64(test, cut(RELLINE_CHANGES, order).rc, RELLINE_DONE);
    CHECK_EQ_U64(test, relline_find(&g_line, 1)->change_count, RELLINE_CHANGES);
    CHECK_EQ_U64(test, relline_find(&g_line, 1)->changes[RELLINE_CHANGES - 1].number, RELLINE_CHANGES);
    (void)relline_begin(&g_line, 0);
    refused(test, MANY, order, RELLINE_CHANGES_FULL);
    g_rows[RELLINE_CHANGES].apps = 2;
    CHECK_EQ_U64(test, cut(MANY, order).rc, RELLINE_DONE);
    CHECK_EQ_U64(test, relline_find(&g_line, 1)->change_count, RELLINE_CHANGES);
}

static bool is_kept(uint32_t number) {
    const relline_release *release = relline_find(&g_line, number);
    return release != NULL && release->number == number;
}

static void t_the_65th_release_is_refused(ctest_t *test) {
    (void)relline_begin(&g_line, 0);
    for (uint32_t from = 0; from < RELLINE_RELEASES; from++) {
        CHECK_EQ_U64(test, cut(0, relline_kit_order(NULL, from, 1, 0)).number, from + 1);
    }
    CHECK(test, is_kept(1) && is_kept(RELLINE_RELEASES));
    refused(test, 0, relline_kit_order(NULL, RELLINE_RELEASES, 1, 0), RELLINE_RELEASES_FULL);
    CHECK_EQ_U64(test, relline_forget(&g_line), RELLINE_DONE);
    CHECK_EQ_U64(test, cut(0, relline_kit_order(NULL, RELLINE_RELEASES, 1, 0)).number, RELLINE_RELEASES + 1);
    CHECK(test, relline_find(&g_line, 0) == NULL && relline_find(&g_line, 1) == NULL);
    CHECK(test, relline_find(&g_line, RELLINE_RELEASES + 2) == NULL);
    CHECK(test, is_kept(2) && is_kept(RELLINE_RELEASES + 1));
}

static void t_the_numbers_do_not_begin_again(ctest_t *test) {
    (void)relline_begin(&g_line, 0);
    g_line.newest = UINT32_MAX - 1;
    g_line.kept = 1;
    g_line.releases[g_line.newest % RELLINE_RELEASES].version = 1;
    CHECK_EQ_U64(test, cut(0, relline_kit_order(NULL, UINT32_MAX - 1, 1, 0)).number, UINT32_MAX);
    refused(test, 0, relline_kit_order(NULL, UINT32_MAX, 1, 0), RELLINE_RELEASES_FULL);
}

static void t_the_last_release_is_never_forgotten(ctest_t *test) {
    (void)relline_begin(&g_line, 0);
    CHECK_EQ_U64(test, relline_forget(&g_line), RELLINE_LAST_ONE);
    CHECK_EQ_U64(test, cut(0, relline_kit_order(NULL, 0, 1, 0)).rc, RELLINE_DONE);
    CHECK_EQ_U64(test, relline_forget(&g_line), RELLINE_LAST_ONE);
    CHECK(test, is_kept(1));
}

static void begin_repairs(ctest_t *test) {
    for (uint32_t index = 0; index < REPAIRS; index++) {
        g_rows[index] = (relline_landed){.change = {.approval = 1, .number = 201 + index, .version = 21 + index}, .apps = 1};
    }
    (void)relline_begin(&g_line, 0);
    CHECK_EQ_U64(test, cut(REPAIRS, relline_kit_order(NULL, 0, 1, 0)).rc, RELLINE_DONE);
    for (uint32_t from = 1; from <= RELLINE_REPAIRS; from++) {
        CHECK_EQ_U64(test, cut(REPAIRS, relline_kit_order(NULL, from, 0, 200 + from)).rc, RELLINE_DONE);
    }
}

static void t_the_17th_open_repair_is_refused(ctest_t *test) {
    begin_repairs(test);
    CHECK_EQ_U64(test, relline_find(&g_line, 17)->repair_count, RELLINE_REPAIRS);
    refused(test, REPAIRS, relline_kit_order(NULL, 17, 0, 217), RELLINE_REPAIRS_FULL);
}

static void t_a_later_place_makes_room_for_repairs(ctest_t *test) {
    const relline_release *release;
    begin_repairs(test);
    CHECK_EQ_U64(test, cut(REPAIRS, relline_kit_order(NULL, 17, 30, 0)).rc, RELLINE_DONE);
    release = relline_find(&g_line, 18);
    CHECK_EQ_U64(test, release->change_count, 0);
    CHECK(test, relline_kit_same(release->repairs, release->repair_count, (const uint32_t[]){211, 212, 213, 214, 215, 216, 0}));
    CHECK_EQ_U64(test, cut(REPAIRS, relline_kit_order(NULL, 18, 0, 217)).rc, RELLINE_DONE);
    release = relline_find(&g_line, 19);
    CHECK(test, relline_kit_same(release->changes, release->change_count, (const uint32_t[]){217, 0}));
    CHECK_EQ_U64(test, release->repair_count, 7);
}

CTEST_SUITE("relline_limits",
            {"the_seventeenth_app_is_refused", t_the_seventeenth_app_is_refused},
            {"the_513th_change_is_refused", t_the_513th_change_is_refused},
            {"the_65th_release_is_refused", t_the_65th_release_is_refused},
            {"the_numbers_do_not_begin_again", t_the_numbers_do_not_begin_again},
            {"the_last_release_is_never_forgotten", t_the_last_release_is_never_forgotten},
            {"the_17th_open_repair_is_refused", t_the_17th_open_repair_is_refused},
            {"a_later_place_makes_room_for_repairs", t_a_later_place_makes_room_for_repairs})
