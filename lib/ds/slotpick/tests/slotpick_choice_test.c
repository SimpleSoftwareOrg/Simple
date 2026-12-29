#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/slotpick/tests/slotpick_kit.h"

static slotpick_kit_case g_case;

static slotpick_slot *north(uint64_t used_s, uint32_t differ) {
    g_case.question.differ[g_case.count] = differ;
    return slotpick_kit_add(&g_case, SLOTPICK_KIT_NORTH, used_s);
}

static bool takes(slotpick_reason reason, uint32_t slot) {
    return slotpick_kit_says(&g_case, SLOTPICK_TAKE, reason, slot);
}

static bool makes(slotpick_reason reason) {
    return slotpick_kit_says(&g_case, SLOTPICK_NEW, reason, SLOTPICK_NO_SLOT);
}

static bool waits(slotpick_reason reason) {
    return slotpick_kit_says(&g_case, SLOTPICK_WAIT, reason, SLOTPICK_NO_SLOT);
}

static void t_the_nearest_tree_wins(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    north(100, 7);
    north(100, 3);
    north(100, 5);
    CHECK(test, takes(SLOTPICK_OWN_PROJECT, 1));
    slotpick_kit_begin(&g_case);
    north(1, 4);
    north(9000, 3);
    CHECK(test, takes(SLOTPICK_OWN_PROJECT, 1));
    slotpick_kit_begin(&g_case);
    north(1, UINT32_MAX);
    north(100, UINT32_MAX - 1);
    CHECK(test, takes(SLOTPICK_OWN_PROJECT, 1));
}

static void t_the_longest_unused_wins_between_equals(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    north(300, 3);
    north(100, 3);
    north(200, 3);
    CHECK(test, takes(SLOTPICK_OWN_PROJECT, 1));
    slotpick_kit_begin(&g_case);
    north(100, 3);
    north(100, 3);
    CHECK(test, takes(SLOTPICK_OWN_PROJECT, 0));
}

static void t_the_same_tree_counts_as_no_difference(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    north(100, 1);
    north(100, 50)->tree = slotpick_kit_digest(99);
    CHECK(test, takes(SLOTPICK_OWN_PROJECT, 1));
    g_case.slots[1].tree = slotpick_kit_digest(0);
    g_case.question.tree = slotpick_kit_digest(0);
    CHECK(test, takes(SLOTPICK_OWN_PROJECT, 0));
}

static void t_the_same_modes_go_before_a_nearer_tree(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    north(100, 0)->modes = 2;
    north(100, 900);
    CHECK(test, takes(SLOTPICK_OWN_PROJECT, 1));
}

static void t_another_trust_group_is_never_chosen(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    north(100, 0)->trust_group = 2;
    CHECK(test, waits(SLOTPICK_NONE_FITS));
    g_case.question.room = true;
    CHECK(test, makes(SLOTPICK_NO_WARM_ONE));
    g_case.question.room = false;
    g_case.question.trust_group = 0;
    g_case.slots[0].trust_group = 0;
    CHECK(test, waits(SLOTPICK_NONE_FITS));
}

static void t_another_engine_is_never_chosen(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    north(100, 0)->engine.bytes[SLOTPICK_DIGEST_BYTES - 1] = 2;
    CHECK(test, waits(SLOTPICK_NONE_FITS));
    g_case.slots[0].engine = slotpick_kit_digest(0);
    g_case.question.engine = slotpick_kit_digest(0);
    CHECK(test, waits(SLOTPICK_NONE_FITS));
}

static void t_an_unknown_project_is_never_chosen(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    north(100, 0)->project = SLOTPICK_KIT_NOBODY;
    CHECK(test, waits(SLOTPICK_NONE_FITS));
    g_case.question.project = SLOTPICK_KIT_NOBODY;
    CHECK(test, waits(SLOTPICK_NONE_FITS));
}

static void t_a_landing_question_never_gets_a_used_slot(ctest_t *test) {
    static const slotpick_question nothing;
    slotpick_table table = {NULL, SLOTPICK_SLOTS + 1};
    slotpick_kit_begin(&g_case);
    g_case.question.use = SLOTPICK_LANDING;
    north(100, 0)->tree = slotpick_kit_digest(99);
    CHECK(test, makes(SLOTPICK_FOR_LANDING));
    while (g_case.count < SLOTPICK_SLOTS) north(100, 0);
    CHECK(test, makes(SLOTPICK_FOR_LANDING));
    CHECK_EQ_U64(test, slotpick_choose(&table, &g_case.question).reason, SLOTPICK_FOR_LANDING);
    slotpick_kit_begin(&g_case);
    g_case.question = nothing;
    CHECK(test, makes(SLOTPICK_FOR_LANDING));
}

static void t_a_busy_slot_is_not_taken(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    north(100, 0)->busy = true;
    CHECK(test, waits(SLOTPICK_ALL_BUSY));
    g_case.question.room = true;
    CHECK(test, makes(SLOTPICK_NO_WARM_ONE));
}

static void t_an_empty_table(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    CHECK(test, waits(SLOTPICK_NONE_FITS));
    g_case.question.room = true;
    CHECK(test, makes(SLOTPICK_NO_WARM_ONE));
}

static void t_a_warm_slot_goes_before_a_new_one(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    g_case.question.room = true;
    north(100, 9000);
    CHECK(test, takes(SLOTPICK_OWN_PROJECT, 0));
}

static void t_a_new_one_goes_before_other_modes(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    north(9999, 9)->modes = 2;
    CHECK(test, takes(SLOTPICK_OTHER_MODES, 0));
    g_case.question.room = true;
    CHECK(test, makes(SLOTPICK_NO_WARM_ONE));
}

static void t_other_modes_go_before_another_project(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    (void)slotpick_kit_add(&g_case, SLOTPICK_KIT_SOUTH, 100);
    north(9999, 9)->modes = 2;
    CHECK(test, takes(SLOTPICK_OTHER_MODES, 1));
}

static void t_sixteen_slots_are_the_most(ctest_t *test) {
    slotpick_table table = {NULL, SLOTPICK_SLOTS + 1};
    slotpick_kit_begin(&g_case);
    g_case.question.room = true;
    while (g_case.count < SLOTPICK_SLOTS - 1) slotpick_kit_add(&g_case, SLOTPICK_KIT_SOUTH, 9999)->busy = true;
    CHECK(test, makes(SLOTPICK_NO_WARM_ONE));
    (void)slotpick_kit_add(&g_case, SLOTPICK_KIT_WEST, 9999);
    CHECK(test, waits(SLOTPICK_KEPT_FOR_OTHERS));
    CHECK_EQ_U64(test, slotpick_choose(&table, &g_case.question).reason, SLOTPICK_TOO_MANY);
    CHECK_EQ_U64(test, slotpick_choose(&table, &g_case.question).kind, SLOTPICK_WAIT);
}

static void t_a_row_without_a_project_is_an_empty_place(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    g_case.count = SLOTPICK_SLOTS;
    CHECK(test, waits(SLOTPICK_NONE_FITS));
    g_case.question.room = true;
    CHECK(test, makes(SLOTPICK_NO_WARM_ONE));
    for (uint32_t index = 0; index < SLOTPICK_SLOTS; index++) g_case.slots[index].busy = true;
    CHECK(test, waits(SLOTPICK_ALL_BUSY));
}

CTEST_SUITE("slotpick_choice", {"the_nearest_tree_wins", t_the_nearest_tree_wins},
            {"the_longest_unused_wins_between_equals", t_the_longest_unused_wins_between_equals},
            {"the_same_tree_counts_as_no_difference", t_the_same_tree_counts_as_no_difference},
            {"the_same_modes_go_before_a_nearer_tree", t_the_same_modes_go_before_a_nearer_tree},
            {"another_trust_group_is_never_chosen", t_another_trust_group_is_never_chosen},
            {"another_engine_is_never_chosen", t_another_engine_is_never_chosen},
            {"an_unknown_project_is_never_chosen", t_an_unknown_project_is_never_chosen},
            {"a_landing_question_never_gets_a_used_slot", t_a_landing_question_never_gets_a_used_slot},
            {"a_busy_slot_is_not_taken", t_a_busy_slot_is_not_taken}, {"an_empty_table", t_an_empty_table},
            {"a_warm_slot_goes_before_a_new_one", t_a_warm_slot_goes_before_a_new_one},
            {"a_new_one_goes_before_other_modes", t_a_new_one_goes_before_other_modes},
            {"other_modes_go_before_another_project", t_other_modes_go_before_another_project},
            {"sixteen_slots_are_the_most", t_sixteen_slots_are_the_most},
            {"a_row_without_a_project_is_an_empty_place", t_a_row_without_a_project_is_an_empty_place})
