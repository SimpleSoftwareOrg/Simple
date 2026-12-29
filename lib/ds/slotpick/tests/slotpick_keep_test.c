#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/slotpick/tests/slotpick_kit.h"

static slotpick_kit_case g_case;

static slotpick_slot *south(uint64_t used_s) {
    return slotpick_kit_add(&g_case, SLOTPICK_KIT_SOUTH, used_s);
}

static bool gives(uint32_t slot) {
    return slotpick_kit_says(&g_case, SLOTPICK_TAKE, SLOTPICK_OTHER_PROJECT, slot);
}

static bool keeps(void) {
    return slotpick_kit_says(&g_case, SLOTPICK_WAIT, SLOTPICK_KEPT_FOR_OTHERS, SLOTPICK_NO_SLOT);
}

static bool takes_own(slotpick_reason reason, uint32_t slot) {
    bool said = slotpick_kit_says(&g_case, SLOTPICK_TAKE, reason, slot);
    g_case.slots[slot].project = SLOTPICK_KIT_NORTH;
    g_case.slots[slot].used_s = g_case.question.now_s;
    g_case.slots[slot].busy = true;
    return said;
}

static void t_another_project_gives_a_slot_after_a_minute(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    south(9941);
    south(9999)->busy = true;
    CHECK(test, keeps());
    g_case.slots[0].used_s = 9940;
    CHECK(test, gives(0));
}

static void t_the_last_slot_of_a_project_stays_for_an_hour(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    south(6401);
    CHECK(test, keeps());
    g_case.slots[0].used_s = 6400;
    CHECK(test, gives(0));
}

static void t_one_of_two_may_go(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    south(100);
    south(9880);
    g_case.question.differ[0] = 5;
    g_case.question.differ[1] = 4;
    CHECK(test, gives(1));
}

static void t_a_slot_that_does_not_fit_is_no_second_one(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    south(9000);
    south(9000)->trust_group = 2;
    CHECK(test, keeps());
    g_case.slots[1].trust_group = 1;
    g_case.slots[1].engine = slotpick_kit_digest(2);
    CHECK(test, keeps());
    g_case.slots[1].engine = slotpick_kit_digest(1);
    g_case.slots[1].project = SLOTPICK_KIT_WEST;
    CHECK(test, keeps());
}

static void t_a_clock_that_went_back(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    south(20000);
    south(20000);
    CHECK(test, keeps());
    (void)slotpick_kit_add(&g_case, SLOTPICK_KIT_NORTH, 20000);
    CHECK(test, slotpick_kit_says(&g_case, SLOTPICK_TAKE, SLOTPICK_OWN_PROJECT, 2));
}

static void t_one_project_cannot_take_all_slots(ctest_t *test) {
    slotpick_kit_begin(&g_case);
    (void)slotpick_kit_add(&g_case, SLOTPICK_KIT_NORTH, 9400);
    (void)slotpick_kit_add(&g_case, SLOTPICK_KIT_NORTH, 9401);
    south(9400);
    (void)slotpick_kit_add(&g_case, SLOTPICK_KIT_WEST, 9400);
    CHECK(test, takes_own(SLOTPICK_OWN_PROJECT, 0));
    g_case.question.now_s = 10001;
    CHECK(test, takes_own(SLOTPICK_OWN_PROJECT, 1));
    g_case.question.now_s = 10002;
    CHECK(test, keeps());
    g_case.question.now_s = 13000;
    CHECK(test, takes_own(SLOTPICK_OTHER_PROJECT, 2));
}

CTEST_SUITE("slotpick_keep", {"another_project_gives_a_slot_after_a_minute", t_another_project_gives_a_slot_after_a_minute},
            {"the_last_slot_of_a_project_stays_for_an_hour", t_the_last_slot_of_a_project_stays_for_an_hour},
            {"one_of_two_may_go", t_one_of_two_may_go},
            {"a_slot_that_does_not_fit_is_no_second_one", t_a_slot_that_does_not_fit_is_no_second_one},
            {"a_clock_that_went_back", t_a_clock_that_went_back},
            {"one_project_cannot_take_all_slots", t_one_project_cannot_take_all_slots})
