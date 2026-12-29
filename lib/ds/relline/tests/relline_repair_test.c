#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/relline/relline.h"
#include "lib/ds/relline/tests/relline_kit.h"

enum { ROOM = 8 };

static relline g_line;
static relline g_before;
static relline_landed g_rows[RELLINE_KIT_ROWS];
static relline_change g_gained[ROOM];
static relline_change g_lost[ROOM];

static const relline_landed g_landings[] = {
    {.change = {.approval = 1001, .number = 1, .version = 2}, .apps = 1},
    {.change = {.approval = 1001, .number = 1, .version = 5}, .apps = 1},
};

static relline_answer cut(const relline_landed *rows, uint32_t count, relline_order order) {
    order.landed = rows;
    order.landed_count = count;
    return relline_cut(&g_line, &order);
}

static bool lists(uint32_t number, const uint32_t *numbers) {
    const relline_release *release = relline_find(&g_line, number);
    return release != NULL && relline_kit_same(release->changes, release->change_count, numbers);
}

static bool has_open(uint32_t number, const uint32_t *numbers) {
    const relline_release *release = relline_find(&g_line, number);
    return release != NULL && relline_kit_same(release->repairs, release->repair_count, numbers);
}

static bool has_versions(const relline_change *rows, uint32_t count, const uint32_t *versions) {
    for (uint32_t index = 0; index < count; index++) {
        if (versions[index] == 0 || rows[index].version != versions[index]) return false;
    }
    return versions[count] == 0;
}

static void check_versions(ctest_t *test, uint32_t number, const uint32_t *changes, const uint32_t *repairs) {
    const relline_release *release = relline_find(&g_line, number);
    CHECK(test, has_versions(release->changes, release->change_count, changes));
    CHECK(test, has_versions(release->repairs, release->repair_count, repairs));
}

static void refused(ctest_t *test, const relline_landed *rows, uint32_t count, relline_order order) {
    memcpy(&g_before, &g_line, sizeof g_before);
    CHECK_EQ_U64(test, cut(rows, count, order).rc, RELLINE_TWICE);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void t_a_repair_on_an_old_release_holds_only_the_repair(ctest_t *test) {
    relline_kit_rows(g_rows);
    CHECK(test, relline_kit_story(&g_line, g_rows));
    CHECK(test, lists(3, (const uint32_t[]){110, 0}));
    CHECK(test, has_open(3, (const uint32_t[]){110, 0}));
    CHECK_EQ_U64(test, relline_find(&g_line, 3)->version, 4);
    CHECK_EQ_U64(test, relline_find(&g_line, 3)->from, 1);
    CHECK(test, lists(6, (const uint32_t[]){112, 0}));
    CHECK(test, has_open(6, (const uint32_t[]){110, 112, 0}));
    CHECK_EQ_U64(test, relline_find(&g_line, 6)->version, 4);
    CHECK_EQ_U64(test, relline_find(&g_line, 6)->from, 3);
}

static void t_a_repair_is_not_listed_a_second_time(ctest_t *test) {
    relline_kit_rows(g_rows);
    CHECK(test, relline_kit_story(&g_line, g_rows));
    CHECK(test, lists(4, (const uint32_t[]){105, 106, 0}));
    CHECK(test, has_open(4, (const uint32_t[]){110, 0}));
    CHECK(test, lists(5, (const uint32_t[]){107, 108, 109, 111, 112, 0}));
    CHECK(test, has_open(5, (const uint32_t[]){0}));
}

static void t_a_change_that_landed_twice_is_listed_twice(ctest_t *test) {
    static const relline_landed rows[] = {
        {.change = {.approval = 1, .number = 1, .version = 1}, .apps = 1},
        {.change = {.approval = 1, .number = 1, .version = 3}, .apps = 1},
    };
    (void)relline_begin(&g_line, 0);
    CHECK_EQ_U64(test, cut(rows, 2, relline_kit_order(NULL, 0, 2, 0)).rc, RELLINE_DONE);
    CHECK_EQ_U64(test, cut(rows, 2, relline_kit_order(NULL, 1, 3, 0)).rc, RELLINE_DONE);
    check_versions(test, 1, (const uint32_t[]){1, 0}, (const uint32_t[]){0});
    check_versions(test, 2, (const uint32_t[]){3, 0}, (const uint32_t[]){0});
    (void)relline_begin(&g_line, 0);
    refused(test, rows, 2, relline_kit_order(NULL, 0, 3, 0));
}

static void begin_landings(ctest_t *test) {
    (void)relline_begin(&g_line, 0);
    CHECK_EQ_U64(test, cut(g_landings, 1, relline_kit_order(NULL, 0, 1, 0)).rc, RELLINE_DONE);
    CHECK_EQ_U64(test, cut(g_landings, 1, relline_kit_order(NULL, 1, 0, 1)).rc, RELLINE_DONE);
    CHECK(test, cut(g_landings, 2, relline_kit_order(NULL, 2, 6, 0)).complete);
}

static void t_a_repair_that_landed_again_is_not_lost(ctest_t *test) {
    begin_landings(test);
    CHECK_EQ_U64(test, cut(g_landings, 2, relline_kit_order(NULL, 2, 0, 1)).rc, RELLINE_DONE);
    CHECK_EQ_U64(test, cut(g_landings, 2, relline_kit_order(NULL, 4, 6, 0)).rc, RELLINE_DONE);
    check_versions(test, 1, (const uint32_t[]){0}, (const uint32_t[]){0});
    check_versions(test, 2, (const uint32_t[]){2, 0}, (const uint32_t[]){2, 0});
    check_versions(test, 3, (const uint32_t[]){5, 0}, (const uint32_t[]){0});
    check_versions(test, 4, (const uint32_t[]){5, 0}, (const uint32_t[]){2, 5, 0});
    check_versions(test, 5, (const uint32_t[]){0}, (const uint32_t[]){0});
}

static void t_of_two_landings_the_caller_hands_in_one(ctest_t *test) {
    begin_landings(test);
    refused(test, g_landings, 2, relline_kit_order(NULL, 1, 0, 1));
    CHECK_EQ_U64(test, cut(&g_landings[1], 1, relline_kit_order(NULL, 1, 0, 1)).rc, RELLINE_DONE);
    check_versions(test, 4, (const uint32_t[]){5, 0}, (const uint32_t[]){5, 0});
    CHECK_EQ_U64(test, relline_find(&g_line, 4)->version, 1);
}

static void t_a_second_landing_is_gained_again(ctest_t *test) {
    relline_difference difference = {.gained = {.rows = g_gained, .room = ROOM}, .lost = {.rows = g_lost, .room = ROOM}};
    begin_landings(test);
    CHECK_EQ_U64(test, relline_between(&g_line, 2, 3, &difference), RELLINE_DONE);
    CHECK(test, has_versions(g_gained, difference.gained.count, (const uint32_t[]){5, 0}));
    CHECK_EQ_U64(test, difference.lost.count, 0);
    CHECK_EQ_U64(test, relline_between(&g_line, 1, 3, &difference), RELLINE_DONE);
    CHECK(test, has_versions(g_gained, difference.gained.count, (const uint32_t[]){5, 2, 0}));
    CHECK_EQ_U64(test, difference.lost.count, 0);
}

CTEST_SUITE("relline_repair",
            {"a_repair_on_an_old_release_holds_only_the_repair", t_a_repair_on_an_old_release_holds_only_the_repair},
            {"a_repair_is_not_listed_a_second_time", t_a_repair_is_not_listed_a_second_time},
            {"a_change_that_landed_twice_is_listed_twice", t_a_change_that_landed_twice_is_listed_twice},
            {"a_repair_that_landed_again_is_not_lost", t_a_repair_that_landed_again_is_not_lost},
            {"of_two_landings_the_caller_hands_in_one", t_of_two_landings_the_caller_hands_in_one},
            {"a_second_landing_is_gained_again", t_a_second_landing_is_gained_again})
