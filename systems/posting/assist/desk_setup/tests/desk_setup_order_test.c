#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

enum { DESK_SETUP_ORDER_ADDED = 1, DESK_SETUP_ORDER_REMOVED = 2, DESK_SETUP_ORDER_EMAIL = 3, DESK_SETUP_ORDER_OWNERS = 4 };

enum { DESK_SETUP_ORDER_NONE = 0, DESK_SETUP_ORDER_STAFF = 0, DESK_SETUP_ORDER_OWNER = 2 };

static const int64_t desk_setup_order_now_us = 1800000000000000;
static const int64_t desk_setup_order_ahead_us = 3376800000000000;
static const int64_t desk_setup_order_back_us = 1799996400000000;

static const char desk_setup_order_boss[] = "boss@example.org";
static const char desk_setup_order_crew[] = "crew@example.org";

typedef struct desk_setup_order_step {
    uint8_t what;
    uint32_t person;
    uint64_t seq;
    int64_t time_us;
    const char *email;
} desk_setup_order_step;

typedef struct desk_setup_order_case {
    const desk_setup_order_step *steps;
    uint32_t count;
    uint8_t first;
    uint8_t second;
} desk_setup_order_case;

static desk_setup_bench desk_setup_order_bench;
static _Alignas(8) unsigned char desk_setup_order_buf[256];

static bool desk_setup_order_open(void) {
    return desk_setup_bench_open(&desk_setup_order_bench);
}

static bool desk_setup_order_send(uint16_t kind, size_t length, int64_t time_us) {
    desk_setup_bench_ev item = {.kind = kind, .payload = desk_setup_order_buf, .time_us = time_us};
    if (length > sizeof desk_setup_order_buf) return false;
    item.len = length & UINT32_MAX;
    return desk_setup_bench_step(&desk_setup_order_bench, &item) == EVTEST_OK;
}

static size_t desk_setup_order_tail(size_t fixed, const char *email) {
    size_t length = strlen(email) & UINT8_MAX;
    memcpy(desk_setup_order_buf + fixed, email, length);
    return length;
}

static bool desk_setup_order_person(const desk_setup_order_step *step) {
    people_added added = {.person = step->person};
    people_email_set changed = {.person = step->person};
    if (step->what == DESK_SETUP_ORDER_ADDED) {
        added.email_bytes = desk_setup_order_tail(sizeof added, step->email) & UINT8_MAX;
        memcpy(desk_setup_order_buf, &added, sizeof added);
        return desk_setup_order_send(POSTING_FOREIGN_PEOPLE_ADDED, sizeof added + added.email_bytes, step->time_us);
    }
    changed.email_bytes = desk_setup_order_tail(sizeof changed, step->email) & UINT8_MAX;
    memcpy(desk_setup_order_buf, &changed, sizeof changed);
    return desk_setup_order_send(POSTING_FOREIGN_PEOPLE_EMAIL_SET, sizeof changed + changed.email_bytes, step->time_us);
}

static bool desk_setup_order_take(const desk_setup_order_step *step) {
    const char *list[1] = {step->email};
    people_removed removed = {.person = step->person};
    evtest_set_source(&desk_setup_order_bench.kit.bench, step->seq);
    if (step->what == DESK_SETUP_ORDER_OWNERS) {
        return desk_setup_bench_seed_owners(&desk_setup_order_bench, list, 1, step->time_us) == EVTEST_OK;
    }
    if (step->what != DESK_SETUP_ORDER_REMOVED) return desk_setup_order_person(step);
    memcpy(desk_setup_order_buf, &removed, sizeof removed);
    return desk_setup_order_send(POSTING_FOREIGN_PEOPLE_REMOVED, sizeof removed, step->time_us);
}

static uint8_t desk_setup_order_role(uint32_t person) {
    call_ticket ticket = {.person = person, .caller = CALL_CALLER_PERSON};
    return desk_setup_is_owner(desk_setup_bench_owners(), &ticket) ? DESK_SETUP_ORDER_OWNER : DESK_SETUP_ORDER_NONE;
}

static void desk_setup_order_run(ctest_t *test, const desk_setup_order_case *given) {
    CHECK(test, desk_setup_order_open());
    for (uint32_t index = 0; index < given->count; index++) {
        CHECK(test, desk_setup_order_take(&given->steps[index]));
    }
    CHECK_EQ_U64(test, desk_setup_order_role(1), given->first);
    CHECK_EQ_U64(test, desk_setup_order_role(2), given->second);
}

static void desk_setup_order_t_redelivered_add(ctest_t *test) {
    const desk_setup_order_step steps[] = {
        {DESK_SETUP_ORDER_OWNERS, 0, 5, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_ADDED, 1, 10, desk_setup_order_now_us + 1, desk_setup_order_boss},
        {DESK_SETUP_ORDER_REMOVED, 1, 20, desk_setup_order_now_us + 2, NULL},
        {DESK_SETUP_ORDER_ADDED, 1, 10, desk_setup_order_now_us + 3, desk_setup_order_boss}};
    desk_setup_order_run(test, &(desk_setup_order_case){steps, 4, DESK_SETUP_ORDER_NONE, DESK_SETUP_ORDER_NONE});
}

static void desk_setup_order_t_far_future_add(ctest_t *test) {
    const desk_setup_order_step steps[] = {
        {DESK_SETUP_ORDER_OWNERS, 0, 5, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_ADDED, 1, 10, desk_setup_order_ahead_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_REMOVED, 1, 20, desk_setup_order_now_us, NULL}};
    desk_setup_order_run(test, &(desk_setup_order_case){steps, 3, DESK_SETUP_ORDER_NONE, DESK_SETUP_ORDER_NONE});
}

static void desk_setup_order_t_clock_set_back(ctest_t *test) {
    const desk_setup_order_step steps[] = {
        {DESK_SETUP_ORDER_OWNERS, 0, 5, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_ADDED, 1, 10, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_REMOVED, 1, 20, desk_setup_order_back_us, NULL}};
    desk_setup_order_run(test, &(desk_setup_order_case){steps, 3, DESK_SETUP_ORDER_NONE, DESK_SETUP_ORDER_NONE});
}

static void desk_setup_order_t_clock_never_set(ctest_t *test) {
    const desk_setup_order_step steps[] = {
        {DESK_SETUP_ORDER_OWNERS, 0, 5, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_ADDED, 1, 10, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_REMOVED, 1, 20, 0, NULL},
        {DESK_SETUP_ORDER_ADDED, 2, 30, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_REMOVED, 2, 40, INT64_MIN, NULL}};
    desk_setup_order_run(test, &(desk_setup_order_case){steps, 5, DESK_SETUP_ORDER_NONE, DESK_SETUP_ORDER_NONE});
}

static void desk_setup_order_t_moved_email(ctest_t *test) {
    const desk_setup_order_step steps[] = {
        {DESK_SETUP_ORDER_OWNERS, 0, 5, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_ADDED, 1, 10, desk_setup_order_ahead_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_EMAIL, 1, 20, desk_setup_order_now_us, desk_setup_order_crew}};
    desk_setup_order_run(test, &(desk_setup_order_case){steps, 3, DESK_SETUP_ORDER_STAFF, DESK_SETUP_ORDER_NONE});
}

static void desk_setup_order_t_second_owner_list(ctest_t *test) {
    const desk_setup_order_step steps[] = {
        {DESK_SETUP_ORDER_ADDED, 1, 10, desk_setup_order_now_us, desk_setup_order_crew},
        {DESK_SETUP_ORDER_ADDED, 2, 11, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_OWNERS, 0, 20, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_OWNERS, 0, 30, INT64_MIN, desk_setup_order_crew}};
    desk_setup_order_run(test, &(desk_setup_order_case){steps, 4, DESK_SETUP_ORDER_OWNER, DESK_SETUP_ORDER_STAFF});
}

static void desk_setup_order_t_equal_numbers(ctest_t *test) {
    const desk_setup_order_step steps[] = {
        {DESK_SETUP_ORDER_OWNERS, 0, 5, desk_setup_order_now_us, desk_setup_order_boss},
        {DESK_SETUP_ORDER_REMOVED, 1, 20, desk_setup_order_now_us + 1, NULL},
        {DESK_SETUP_ORDER_ADDED, 1, 20, desk_setup_order_now_us, desk_setup_order_boss}};
    desk_setup_order_run(test, &(desk_setup_order_case){steps, 3, DESK_SETUP_ORDER_OWNER, DESK_SETUP_ORDER_NONE});
}

CTEST_SUITE("desk_setup_order",
            {"a_redelivered_add_does_not_undo_a_removal", desk_setup_order_t_redelivered_add},
            {"a_far_future_add_does_not_outlive_a_removal", desk_setup_order_t_far_future_add},
            {"a_removal_holds_after_the_clock_was_set_back", desk_setup_order_t_clock_set_back},
            {"a_removal_written_with_no_clock_holds", desk_setup_order_t_clock_never_set},
            {"a_moved_email_takes_the_old_address_right", desk_setup_order_t_moved_email},
            {"the_second_owner_list_holds_though_its_time_is_older", desk_setup_order_t_second_owner_list},
            {"equal_numbers_go_to_the_later_delivery", desk_setup_order_t_equal_numbers})
