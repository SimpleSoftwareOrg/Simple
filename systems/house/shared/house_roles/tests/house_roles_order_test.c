#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/shared/house_roles/tests/house_roles_bench.h"

enum { HOUSE_ROLES_ORDER_ADDED = 1, HOUSE_ROLES_ORDER_REMOVED = 2, HOUSE_ROLES_ORDER_EMAIL = 3, HOUSE_ROLES_ORDER_OWNERS = 4 };

enum { HOUSE_ROLES_ORDER_NONE = 0, HOUSE_ROLES_ORDER_STAFF = 1, HOUSE_ROLES_ORDER_OWNER = 2 };

static const int64_t house_roles_order_now_us = 1800000000000000;
static const int64_t house_roles_order_ahead_us = 3376800000000000;
static const int64_t house_roles_order_back_us = 1799996400000000;

static const char house_roles_order_boss[] = "boss@example.org";
static const char house_roles_order_crew[] = "crew@example.org";

typedef struct house_roles_order_step {
    uint8_t what;
    uint32_t person;
    uint64_t seq;
    int64_t time_us;
    const char *email;
} house_roles_order_step;

typedef struct house_roles_order_case {
    const house_roles_order_step *steps;
    uint32_t count;
    uint8_t first;
    uint8_t second;
} house_roles_order_case;

static bool house_roles_order_open(void) {
    return roles_bench_open();
}

static bool house_roles_order_take(const house_roles_order_step *step) {
    const char *list[1] = {step->email};
    roles_bench_source(step->seq);
    roles_bench_at(step->time_us);
    if (step->what == HOUSE_ROLES_ORDER_ADDED) return roles_bench_added(step->person, "Invented Person", step->email) == EVTEST_OK;
    if (step->what == HOUSE_ROLES_ORDER_REMOVED) return roles_bench_removed(step->person) == EVTEST_OK;
    if (step->what == HOUSE_ROLES_ORDER_EMAIL) return roles_bench_email(step->person, step->email) == EVTEST_OK;
    return roles_bench_owners(1, list) == EVTEST_OK;
}

static uint8_t house_roles_order_role(uint32_t person) {
    uint8_t role = roles_bench_caller(person, CALL_CALLER_PERSON).role;
    if (role == HOUSE_ROLE_OWNER) return HOUSE_ROLES_ORDER_OWNER;
    return role == HOUSE_ROLE_STAFF ? HOUSE_ROLES_ORDER_STAFF : HOUSE_ROLES_ORDER_NONE;
}

static void house_roles_order_run(ctest_t *test, const house_roles_order_case *given) {
    CHECK(test, house_roles_order_open());
    for (uint32_t index = 0; index < given->count; index++) {
        CHECK(test, house_roles_order_take(&given->steps[index]));
    }
    CHECK_EQ_U64(test, house_roles_order_role(1), given->first);
    CHECK_EQ_U64(test, house_roles_order_role(2), given->second);
}

static void house_roles_order_t_redelivered_add(ctest_t *test) {
    const house_roles_order_step steps[] = {
        {HOUSE_ROLES_ORDER_OWNERS, 0, 5, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_ADDED, 1, 10, house_roles_order_now_us + 1, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_REMOVED, 1, 20, house_roles_order_now_us + 2, NULL},
        {HOUSE_ROLES_ORDER_ADDED, 1, 10, house_roles_order_now_us + 3, house_roles_order_boss}};
    house_roles_order_run(test, &(house_roles_order_case){steps, 4, HOUSE_ROLES_ORDER_NONE, HOUSE_ROLES_ORDER_NONE});
}

static void house_roles_order_t_far_future_add(ctest_t *test) {
    const house_roles_order_step steps[] = {
        {HOUSE_ROLES_ORDER_OWNERS, 0, 5, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_ADDED, 1, 10, house_roles_order_ahead_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_REMOVED, 1, 20, house_roles_order_now_us, NULL}};
    house_roles_order_run(test, &(house_roles_order_case){steps, 3, HOUSE_ROLES_ORDER_NONE, HOUSE_ROLES_ORDER_NONE});
}

static void house_roles_order_t_clock_set_back(ctest_t *test) {
    const house_roles_order_step steps[] = {
        {HOUSE_ROLES_ORDER_OWNERS, 0, 5, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_ADDED, 1, 10, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_REMOVED, 1, 20, house_roles_order_back_us, NULL}};
    house_roles_order_run(test, &(house_roles_order_case){steps, 3, HOUSE_ROLES_ORDER_NONE, HOUSE_ROLES_ORDER_NONE});
}

static void house_roles_order_t_clock_never_set(ctest_t *test) {
    const house_roles_order_step steps[] = {
        {HOUSE_ROLES_ORDER_OWNERS, 0, 5, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_ADDED, 1, 10, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_REMOVED, 1, 20, 0, NULL},
        {HOUSE_ROLES_ORDER_ADDED, 2, 30, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_REMOVED, 2, 40, INT64_MIN, NULL}};
    house_roles_order_run(test, &(house_roles_order_case){steps, 5, HOUSE_ROLES_ORDER_NONE, HOUSE_ROLES_ORDER_NONE});
}

static void house_roles_order_t_moved_email(ctest_t *test) {
    const house_roles_order_step steps[] = {
        {HOUSE_ROLES_ORDER_OWNERS, 0, 5, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_ADDED, 1, 10, house_roles_order_ahead_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_EMAIL, 1, 20, house_roles_order_now_us, house_roles_order_crew}};
    house_roles_order_run(test, &(house_roles_order_case){steps, 3, HOUSE_ROLES_ORDER_STAFF, HOUSE_ROLES_ORDER_NONE});
}

static void house_roles_order_t_second_owner_list(ctest_t *test) {
    const house_roles_order_step steps[] = {
        {HOUSE_ROLES_ORDER_ADDED, 1, 10, house_roles_order_now_us, house_roles_order_crew},
        {HOUSE_ROLES_ORDER_ADDED, 2, 11, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_OWNERS, 0, 20, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_OWNERS, 0, 30, INT64_MIN, house_roles_order_crew}};
    house_roles_order_run(test, &(house_roles_order_case){steps, 4, HOUSE_ROLES_ORDER_OWNER, HOUSE_ROLES_ORDER_STAFF});
}

static void house_roles_order_t_equal_numbers(ctest_t *test) {
    const house_roles_order_step steps[] = {
        {HOUSE_ROLES_ORDER_OWNERS, 0, 5, house_roles_order_now_us, house_roles_order_boss},
        {HOUSE_ROLES_ORDER_REMOVED, 1, 20, house_roles_order_now_us + 1, NULL},
        {HOUSE_ROLES_ORDER_ADDED, 1, 20, house_roles_order_now_us, house_roles_order_boss}};
    house_roles_order_run(test, &(house_roles_order_case){steps, 3, HOUSE_ROLES_ORDER_OWNER, HOUSE_ROLES_ORDER_NONE});
}

CTEST_SUITE("house_roles_order",
            {"a_redelivered_add_does_not_undo_a_removal", house_roles_order_t_redelivered_add},
            {"a_far_future_add_does_not_outlive_a_removal", house_roles_order_t_far_future_add},
            {"a_removal_holds_after_the_clock_was_set_back", house_roles_order_t_clock_set_back},
            {"a_removal_written_with_no_clock_holds", house_roles_order_t_clock_never_set},
            {"a_moved_email_takes_the_old_address_right", house_roles_order_t_moved_email},
            {"the_second_owner_list_holds_though_its_time_is_older", house_roles_order_t_second_owner_list},
            {"equal_numbers_go_to_the_later_delivery", house_roles_order_t_equal_numbers})
