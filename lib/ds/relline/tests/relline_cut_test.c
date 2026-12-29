#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/relline/relline.h"
#include "lib/ds/relline/tests/relline_kit.h"

static relline g_line;
static relline g_before;
static relline_release g_frozen;
static relline_landed g_rows[RELLINE_KIT_ROWS];
static relline_system g_systems[RELLINE_SYSTEMS];

static relline_answer cut(uint32_t from, uint32_t version, uint32_t repair) {
    relline_order order = relline_kit_order(g_rows, from, version, repair);
    return relline_cut(&g_line, &order);
}

static bool lists(uint32_t number, const uint32_t *numbers) {
    const relline_release *release = relline_find(&g_line, number);
    return release != NULL && relline_kit_same(release->changes, release->change_count, numbers);
}

static bool names(uint32_t number, uint32_t place, uint32_t change) {
    const relline_change *found = relline_unapproved(relline_find(&g_line, number), place);
    return found != NULL ? found->number == change : change == 0;
}

static void t_a_later_change_does_not_get_into_a_frozen_release(ctest_t *test) {
    relline_kit_rows(g_rows);
    (void)relline_begin(&g_line, 0);
    CHECK_EQ_U64(test, cut(0, 4, 0).rc, RELLINE_DONE);
    CHECK(test, lists(1, (const uint32_t[]){101, 102, 104, 0}));
    CHECK_EQ_U64(test, relline_find(&g_line, 1)->version, 4);
    memcpy(&g_frozen, relline_find(&g_line, 1), sizeof g_frozen);
    for (uint32_t index = 0; index < RELLINE_KIT_ROWS; index++) g_rows[index].change.number = 900 + index;
    CHECK_EQ_MEM(test, relline_find(&g_line, 1), sizeof g_frozen, &g_frozen, sizeof g_frozen);
    relline_kit_rows(g_rows);
    CHECK_EQ_U64(test, cut(1, 8, 0).number, 2);
    CHECK(test, lists(2, (const uint32_t[]){105, 106, 107, 108, 0}));
    CHECK_EQ_MEM(test, relline_find(&g_line, 1), sizeof g_frozen, &g_frozen, sizeof g_frozen);
}

static void t_a_change_for_another_app_is_in_no_list(ctest_t *test) {
    relline_kit_rows(g_rows);
    (void)relline_begin(&g_line, 1);
    CHECK_EQ_U64(test, cut(0, 8, 0).rc, RELLINE_DONE);
    CHECK(test, lists(1, (const uint32_t[]){103, 105, 0}));
    memcpy(&g_before, &g_line, sizeof g_before);
    CHECK_EQ_U64(test, cut(1, 0, 106).rc, RELLINE_NO_REPAIR);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void t_the_last_app_has_its_own_bit(ctest_t *test) {
    relline_order order;
    relline_kit_rows(g_rows);
    for (uint32_t index = 0; index < 3; index++) g_rows[index].change = (relline_change){.approval = 1, .number = index + 1, .version = 1};
    g_rows[0].apps = 32768;
    g_rows[1].apps = 32767;
    g_rows[2].apps = RELLINE_ALL_APPS;
    order = relline_kit_order(g_rows, 0, 1, 0);
    order.landed_count = 3;
    (void)relline_begin(&g_line, RELLINE_APPS - 1);
    CHECK_EQ_U64(test, relline_cut(&g_line, &order).rc, RELLINE_DONE);
    CHECK(test, lists(1, (const uint32_t[]){1, 3, 0}));
}

static void t_a_change_without_approval_is_named(ctest_t *test) {
    relline_answer answer;
    relline_kit_rows(g_rows);
    g_rows[1].change.approval = 0;
    g_rows[2].change.approval = 0;
    g_rows[5].change.approval = 0;
    (void)relline_begin(&g_line, 0);
    answer = cut(0, 4, 0);
    CHECK_EQ_U64(test, answer.rc, RELLINE_DONE);
    CHECK_EQ_U64(test, answer.unapproved, 1);
    CHECK_EQ_U64(test, relline_find(&g_line, 1)->unapproved, 1);
    CHECK(test, !answer.complete);
    CHECK(test, names(1, 0, 102));
    CHECK(test, names(1, 1, 0));
}

static void t_a_new_cut_brings_the_late_approvals(ctest_t *test) {
    relline_answer answer;
    relline_kit_rows(g_rows);
    g_rows[5].change.approval = 0;
    g_rows[7].change.approval = 0;
    (void)relline_begin(&g_line, 0);
    CHECK(test, cut(0, 4, 0).complete);
    answer = cut(1, 8, 0);
    CHECK_EQ_U64(test, answer.unapproved, 2);
    CHECK(test, !answer.complete);
    CHECK(test, names(2, 0, 106) && names(2, 1, 108) && names(2, 2, 0));
    relline_kit_rows(g_rows);
    answer = cut(1, 8, 0);
    CHECK_EQ_U64(test, answer.number, 3);
    CHECK_EQ_U64(test, answer.unapproved, 0);
    CHECK(test, answer.complete);
    CHECK(test, lists(3, (const uint32_t[]){105, 106, 107, 108, 0}));
    CHECK_EQ_U64(test, relline_find(&g_line, 3)->changes[1].approval, 1106);
    CHECK_EQ_U64(test, relline_find(&g_line, 2)->unapproved, 2);
}

static void t_a_release_keeps_its_digests(ctest_t *test) {
    relline_order order = relline_kit_order(NULL, 0, 1, 0);
    const relline_release *release;
    order.landed_count = 0;
    order.systems = g_systems;
    order.system_count = RELLINE_SYSTEMS;
    for (uint32_t index = 0; index < RELLINE_SYSTEMS; index++) {
        g_systems[index] = (relline_system){.digest = {.bytes = {(uint8_t)(index + 1)}}, .system = index + 1};
    }
    (void)relline_begin(&g_line, 0);
    CHECK_EQ_U64(test, relline_cut(&g_line, &order).rc, RELLINE_DONE);
    memset(g_systems, 0, sizeof g_systems);
    release = relline_find(&g_line, 1);
    CHECK_EQ_U64(test, release->system_count, RELLINE_SYSTEMS);
    CHECK_EQ_MEM(test, &release->program, sizeof release->program, &order.program, sizeof order.program);
    for (uint32_t index = 0; index < RELLINE_SYSTEMS; index++) {
        relline_digest wanted = {.bytes = {(uint8_t)(index + 1)}};
        CHECK_EQ_U64(test, release->systems[index].system, index + 1);
        CHECK_EQ_MEM(test, &release->systems[index].digest, sizeof wanted, &wanted, sizeof wanted);
    }
}

CTEST_SUITE("relline_cut",
            {"a_later_change_does_not_get_into_a_frozen_release", t_a_later_change_does_not_get_into_a_frozen_release},
            {"a_change_for_another_app_is_in_no_list", t_a_change_for_another_app_is_in_no_list},
            {"the_last_app_has_its_own_bit", t_the_last_app_has_its_own_bit},
            {"a_change_without_approval_is_named", t_a_change_without_approval_is_named},
            {"a_new_cut_brings_the_late_approvals", t_a_new_cut_brings_the_late_approvals},
            {"a_release_keeps_its_digests", t_a_release_keeps_its_digests})
