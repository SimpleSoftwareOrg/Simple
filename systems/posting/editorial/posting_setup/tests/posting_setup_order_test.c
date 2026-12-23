#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_setup/tests/posting_setup_bench.h"

enum { POSTING_SETUP_ORDER_ADDED = 1, POSTING_SETUP_ORDER_REMOVED = 2, POSTING_SETUP_ORDER_EMAIL = 3, POSTING_SETUP_ORDER_OWNERS = 4 };

enum { POSTING_SETUP_ORDER_NONE = 0, POSTING_SETUP_ORDER_STAFF = 0, POSTING_SETUP_ORDER_OWNER = 2 };

static const int64_t posting_setup_order_now_us = 1800000000000000;
static const int64_t posting_setup_order_ahead_us = 3376800000000000;
static const int64_t posting_setup_order_back_us = 1799996400000000;

static const char posting_setup_order_boss[] = "boss@example.org";
static const char posting_setup_order_crew[] = "crew@example.org";

typedef struct posting_setup_order_step {
    uint8_t what;
    uint32_t person;
    uint64_t seq;
    int64_t time_us;
    const char *email;
} posting_setup_order_step;

typedef struct posting_setup_order_case {
    const posting_setup_order_step *steps;
    uint32_t count;
    uint8_t first;
    uint8_t second;
} posting_setup_order_case;

static posting_setup_bench posting_setup_order_bench;
static _Alignas(8) unsigned char posting_setup_order_buf[256];

static bool posting_setup_order_open(void) {
    return posting_setup_bench_open(&posting_setup_order_bench);
}

static bool posting_setup_order_send(uint16_t kind, size_t length, int64_t time_us) {
    posting_setup_bench_ev item = {.kind = kind, .payload = posting_setup_order_buf, .time_us = time_us};
    if (length > sizeof posting_setup_order_buf) return false;
    item.len = length & UINT32_MAX;
    return posting_setup_bench_step(&posting_setup_order_bench, &item) == EVTEST_OK;
}

static size_t posting_setup_order_tail(size_t fixed, const char *email) {
    size_t length = strlen(email) & UINT8_MAX;
    memcpy(posting_setup_order_buf + fixed, email, length);
    return length;
}

static bool posting_setup_order_person(const posting_setup_order_step *step) {
    people_added added = {.person = step->person};
    people_email_set changed = {.person = step->person};
    if (step->what == POSTING_SETUP_ORDER_ADDED) {
        added.email_bytes = posting_setup_order_tail(sizeof added, step->email) & UINT8_MAX;
        memcpy(posting_setup_order_buf, &added, sizeof added);
        return posting_setup_order_send(POSTING_FOREIGN_PEOPLE_ADDED, sizeof added + added.email_bytes, step->time_us);
    }
    changed.email_bytes = posting_setup_order_tail(sizeof changed, step->email) & UINT8_MAX;
    memcpy(posting_setup_order_buf, &changed, sizeof changed);
    return posting_setup_order_send(POSTING_FOREIGN_PEOPLE_EMAIL_SET, sizeof changed + changed.email_bytes, step->time_us);
}

static bool posting_setup_order_take(const posting_setup_order_step *step) {
    const char *list[1] = {step->email};
    people_removed removed = {.person = step->person};
    evtest_set_source(&posting_setup_order_bench.kit.bench, step->seq);
    if (step->what == POSTING_SETUP_ORDER_OWNERS) {
        return posting_setup_bench_seed_owners(&posting_setup_order_bench, list, 1, step->time_us) == EVTEST_OK;
    }
    if (step->what != POSTING_SETUP_ORDER_REMOVED) return posting_setup_order_person(step);
    memcpy(posting_setup_order_buf, &removed, sizeof removed);
    return posting_setup_order_send(POSTING_FOREIGN_PEOPLE_REMOVED, sizeof removed, step->time_us);
}

static uint8_t posting_setup_order_role(uint32_t person) {
    call_ticket ticket = {.person = person, .caller = CALL_CALLER_PERSON};
    return posting_setup_is_owner(posting_setup_bench_owners(), &ticket) ? POSTING_SETUP_ORDER_OWNER : POSTING_SETUP_ORDER_NONE;
}

static void posting_setup_order_run(ctest_t *test, const posting_setup_order_case *given) {
    CHECK(test, posting_setup_order_open());
    for (uint32_t index = 0; index < given->count; index++) {
        CHECK(test, posting_setup_order_take(&given->steps[index]));
    }
    CHECK_EQ_U64(test, posting_setup_order_role(1), given->first);
    CHECK_EQ_U64(test, posting_setup_order_role(2), given->second);
}

static void posting_setup_order_t_redelivered_add(ctest_t *test) {
    const posting_setup_order_step steps[] = {
        {POSTING_SETUP_ORDER_OWNERS, 0, 5, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_ADDED, 1, 10, posting_setup_order_now_us + 1, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_REMOVED, 1, 20, posting_setup_order_now_us + 2, NULL},
        {POSTING_SETUP_ORDER_ADDED, 1, 10, posting_setup_order_now_us + 3, posting_setup_order_boss}};
    posting_setup_order_run(test, &(posting_setup_order_case){steps, 4, POSTING_SETUP_ORDER_NONE, POSTING_SETUP_ORDER_NONE});
}

static void posting_setup_order_t_far_future_add(ctest_t *test) {
    const posting_setup_order_step steps[] = {
        {POSTING_SETUP_ORDER_OWNERS, 0, 5, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_ADDED, 1, 10, posting_setup_order_ahead_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_REMOVED, 1, 20, posting_setup_order_now_us, NULL}};
    posting_setup_order_run(test, &(posting_setup_order_case){steps, 3, POSTING_SETUP_ORDER_NONE, POSTING_SETUP_ORDER_NONE});
}

static void posting_setup_order_t_clock_set_back(ctest_t *test) {
    const posting_setup_order_step steps[] = {
        {POSTING_SETUP_ORDER_OWNERS, 0, 5, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_ADDED, 1, 10, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_REMOVED, 1, 20, posting_setup_order_back_us, NULL}};
    posting_setup_order_run(test, &(posting_setup_order_case){steps, 3, POSTING_SETUP_ORDER_NONE, POSTING_SETUP_ORDER_NONE});
}

static void posting_setup_order_t_clock_never_set(ctest_t *test) {
    const posting_setup_order_step steps[] = {
        {POSTING_SETUP_ORDER_OWNERS, 0, 5, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_ADDED, 1, 10, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_REMOVED, 1, 20, 0, NULL},
        {POSTING_SETUP_ORDER_ADDED, 2, 30, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_REMOVED, 2, 40, INT64_MIN, NULL}};
    posting_setup_order_run(test, &(posting_setup_order_case){steps, 5, POSTING_SETUP_ORDER_NONE, POSTING_SETUP_ORDER_NONE});
}

static void posting_setup_order_t_moved_email(ctest_t *test) {
    const posting_setup_order_step steps[] = {
        {POSTING_SETUP_ORDER_OWNERS, 0, 5, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_ADDED, 1, 10, posting_setup_order_ahead_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_EMAIL, 1, 20, posting_setup_order_now_us, posting_setup_order_crew}};
    posting_setup_order_run(test, &(posting_setup_order_case){steps, 3, POSTING_SETUP_ORDER_STAFF, POSTING_SETUP_ORDER_NONE});
}

static void posting_setup_order_t_second_owner_list(ctest_t *test) {
    const posting_setup_order_step steps[] = {
        {POSTING_SETUP_ORDER_ADDED, 1, 10, posting_setup_order_now_us, posting_setup_order_crew},
        {POSTING_SETUP_ORDER_ADDED, 2, 11, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_OWNERS, 0, 20, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_OWNERS, 0, 30, INT64_MIN, posting_setup_order_crew}};
    posting_setup_order_run(test, &(posting_setup_order_case){steps, 4, POSTING_SETUP_ORDER_OWNER, POSTING_SETUP_ORDER_STAFF});
}

static void posting_setup_order_t_equal_numbers(ctest_t *test) {
    const posting_setup_order_step steps[] = {
        {POSTING_SETUP_ORDER_OWNERS, 0, 5, posting_setup_order_now_us, posting_setup_order_boss},
        {POSTING_SETUP_ORDER_REMOVED, 1, 20, posting_setup_order_now_us + 1, NULL},
        {POSTING_SETUP_ORDER_ADDED, 1, 20, posting_setup_order_now_us, posting_setup_order_boss}};
    posting_setup_order_run(test, &(posting_setup_order_case){steps, 3, POSTING_SETUP_ORDER_OWNER, POSTING_SETUP_ORDER_NONE});
}

CTEST_SUITE("posting_setup_order",
            {"a_redelivered_add_does_not_undo_a_removal", posting_setup_order_t_redelivered_add},
            {"a_far_future_add_does_not_outlive_a_removal", posting_setup_order_t_far_future_add},
            {"a_removal_holds_after_the_clock_was_set_back", posting_setup_order_t_clock_set_back},
            {"a_removal_written_with_no_clock_holds", posting_setup_order_t_clock_never_set},
            {"a_moved_email_takes_the_old_address_right", posting_setup_order_t_moved_email},
            {"the_second_owner_list_holds_though_its_time_is_older", posting_setup_order_t_second_owner_list},
            {"equal_numbers_go_to_the_later_delivery", posting_setup_order_t_equal_numbers})
