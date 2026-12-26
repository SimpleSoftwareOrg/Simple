#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/house/shared/house_access/tests/house_access_bench.h"

static house_caller house_access_opens_make(uint32_t person, uint8_t caller_class, uint8_t role, bool active) {
    house_caller caller = {.person = person, .caller_class = caller_class, .role = role, .active = active, .door = false};
    return caller;
}

static void t_house_access_opens_true_for_active_staff_and_owners(ctest_t *test) {
    house_caller staff = house_access_opens_make(1, 1, 1, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&staff), true);
    staff.door = true;
    CHECK_EQ_I64(test, house_access_knowhow_opens(&staff), true);
    staff = house_access_opens_make(UINT32_MAX, 1, 1, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&staff), true);
    staff.door = true;
    CHECK_EQ_I64(test, house_access_knowhow_opens(&staff), true);

    house_caller owner = house_access_opens_make(1, 1, 2, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&owner), true);
    owner.door = true;
    CHECK_EQ_I64(test, house_access_knowhow_opens(&owner), true);
    owner = house_access_opens_make(UINT32_MAX, 1, 2, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&owner), true);
    owner.door = true;
    CHECK_EQ_I64(test, house_access_knowhow_opens(&owner), true);
}

static void t_house_access_opens_false_for_null_and_zero_struct(ctest_t *test) {
    house_caller zeroed = {0};
    CHECK_EQ_I64(test, house_access_knowhow_opens(NULL), false);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&zeroed), false);
}

static void t_house_access_opens_false_for_person_zero_or_inactive(ctest_t *test) {
    house_caller caller = house_access_opens_make(0, 1, 1, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(0, 1, 2, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(7, 1, 1, false);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(7, 1, 2, false);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller.door = true;
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
}

static void t_house_access_opens_false_for_other_classes(ctest_t *test) {
    house_caller caller = house_access_opens_make(7, 2, 1, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(7, 3, 1, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(7, 0, 1, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(7, 4, 1, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(7, 255, 1, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(7, 2, 2, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(7, 3, 2, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
}

static void t_house_access_opens_false_for_bad_roles_and_door_alone(ctest_t *test) {
    house_caller caller = house_access_opens_make(7, 1, 0, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller.door = true;
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(7, 1, 3, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
    caller = house_access_opens_make(7, 1, 255, true);
    CHECK_EQ_I64(test, house_access_knowhow_opens(&caller), false);
}

static void t_house_access_opens_exact_two_of_all_class_role_pairs(ctest_t *test) {
    uint32_t open_count = 0;
    for (uint32_t caller_class = 0; caller_class < 256; caller_class++) {
        for (uint32_t role = 0; role < 256; role++) {
            house_caller caller = house_access_opens_make(7, (uint8_t)caller_class, (uint8_t)role, true);
            if (house_access_knowhow_opens(&caller)) open_count++;
        }
    }
    CHECK_EQ_U64(test, open_count, 2);
}

CTEST_SUITE("house_access_opens",
            {"true_for_active_staff_and_owners", t_house_access_opens_true_for_active_staff_and_owners},
            {"false_for_null_and_zero_struct", t_house_access_opens_false_for_null_and_zero_struct},
            {"false_for_person_zero_or_inactive", t_house_access_opens_false_for_person_zero_or_inactive},
            {"false_for_other_classes", t_house_access_opens_false_for_other_classes},
            {"false_for_bad_roles_and_door_alone", t_house_access_opens_false_for_bad_roles_and_door_alone},
            {"exact_two_of_all_class_role_pairs", t_house_access_opens_exact_two_of_all_class_role_pairs})
