#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_bench.h"

enum { CHAN_SETUP_ORDER_ADDED = 1, CHAN_SETUP_ORDER_REMOVED = 2, CHAN_SETUP_ORDER_EMAIL = 3, CHAN_SETUP_ORDER_OWNERS = 4 };

enum { CHAN_SETUP_ORDER_NONE = 0, CHAN_SETUP_ORDER_STAFF = 0, CHAN_SETUP_ORDER_OWNER = 2 };

static const int64_t chan_setup_order_now_us = 1800000000000000;
static const int64_t chan_setup_order_ahead_us = 3376800000000000;
static const int64_t chan_setup_order_back_us = 1799996400000000;

static const char chan_setup_order_boss[] = "boss@example.org";
static const char chan_setup_order_crew[] = "crew@example.org";

typedef struct chan_setup_order_step {
    uint8_t what;
    uint32_t person;
    uint64_t seq;
    int64_t time_us;
    const char *email;
} chan_setup_order_step;

typedef struct chan_setup_order_case {
    const chan_setup_order_step *steps;
    uint32_t count;
    uint8_t first;
    uint8_t second;
} chan_setup_order_case;

static chan_setup_bench chan_setup_order_bench;
static _Alignas(8) unsigned char chan_setup_order_buf[256];

static bool chan_setup_order_open(void) {
    return chan_setup_bench_open(&chan_setup_order_bench);
}

static bool chan_setup_order_send(uint16_t kind, size_t length, int64_t time_us) {
    chan_setup_bench_ev item = {.kind = kind, .payload = chan_setup_order_buf, .time_us = time_us};
    if (length > sizeof chan_setup_order_buf) return false;
    item.len = length & UINT32_MAX;
    return chan_setup_bench_step(&chan_setup_order_bench, &item) == EVTEST_OK;
}

static size_t chan_setup_order_tail(size_t fixed, const char *email) {
    size_t length = strlen(email) & UINT8_MAX;
    memcpy(chan_setup_order_buf + fixed, email, length);
    return length;
}

static bool chan_setup_order_person(const chan_setup_order_step *step) {
    people_added added = {.person = step->person};
    people_email_set changed = {.person = step->person};
    if (step->what == CHAN_SETUP_ORDER_ADDED) {
        added.email_bytes = chan_setup_order_tail(sizeof added, step->email) & UINT8_MAX;
        memcpy(chan_setup_order_buf, &added, sizeof added);
        return chan_setup_order_send(POSTING_FOREIGN_PEOPLE_ADDED, sizeof added + added.email_bytes, step->time_us);
    }
    changed.email_bytes = chan_setup_order_tail(sizeof changed, step->email) & UINT8_MAX;
    memcpy(chan_setup_order_buf, &changed, sizeof changed);
    return chan_setup_order_send(POSTING_FOREIGN_PEOPLE_EMAIL_SET, sizeof changed + changed.email_bytes, step->time_us);
}

static bool chan_setup_order_take(const chan_setup_order_step *step) {
    const char *list[1] = {step->email};
    people_removed removed = {.person = step->person};
    evtest_set_source(&chan_setup_order_bench.kit.bench, step->seq);
    if (step->what == CHAN_SETUP_ORDER_OWNERS) {
        return chan_setup_bench_seed_owners(&chan_setup_order_bench, list, 1, step->time_us) == EVTEST_OK;
    }
    if (step->what != CHAN_SETUP_ORDER_REMOVED) return chan_setup_order_person(step);
    memcpy(chan_setup_order_buf, &removed, sizeof removed);
    return chan_setup_order_send(POSTING_FOREIGN_PEOPLE_REMOVED, sizeof removed, step->time_us);
}

static uint8_t chan_setup_order_role(uint32_t person) {
    call_ticket ticket = {.person = person, .caller = CALL_CALLER_PERSON};
    return chan_setup_is_owner(chan_setup_bench_owners(), &ticket) ? CHAN_SETUP_ORDER_OWNER : CHAN_SETUP_ORDER_NONE;
}

static void chan_setup_order_run(ctest_t *test, const chan_setup_order_case *given) {
    CHECK(test, chan_setup_order_open());
    for (uint32_t index = 0; index < given->count; index++) {
        CHECK(test, chan_setup_order_take(&given->steps[index]));
    }
    CHECK_EQ_U64(test, chan_setup_order_role(1), given->first);
    CHECK_EQ_U64(test, chan_setup_order_role(2), given->second);
}

static void chan_setup_order_t_redelivered_add(ctest_t *test) {
    const chan_setup_order_step steps[] = {
        {CHAN_SETUP_ORDER_OWNERS, 0, 5, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_ADDED, 1, 10, chan_setup_order_now_us + 1, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_REMOVED, 1, 20, chan_setup_order_now_us + 2, NULL},
        {CHAN_SETUP_ORDER_ADDED, 1, 10, chan_setup_order_now_us + 3, chan_setup_order_boss}};
    chan_setup_order_run(test, &(chan_setup_order_case){steps, 4, CHAN_SETUP_ORDER_NONE, CHAN_SETUP_ORDER_NONE});
}

static void chan_setup_order_t_far_future_add(ctest_t *test) {
    const chan_setup_order_step steps[] = {
        {CHAN_SETUP_ORDER_OWNERS, 0, 5, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_ADDED, 1, 10, chan_setup_order_ahead_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_REMOVED, 1, 20, chan_setup_order_now_us, NULL}};
    chan_setup_order_run(test, &(chan_setup_order_case){steps, 3, CHAN_SETUP_ORDER_NONE, CHAN_SETUP_ORDER_NONE});
}

static void chan_setup_order_t_clock_set_back(ctest_t *test) {
    const chan_setup_order_step steps[] = {
        {CHAN_SETUP_ORDER_OWNERS, 0, 5, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_ADDED, 1, 10, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_REMOVED, 1, 20, chan_setup_order_back_us, NULL}};
    chan_setup_order_run(test, &(chan_setup_order_case){steps, 3, CHAN_SETUP_ORDER_NONE, CHAN_SETUP_ORDER_NONE});
}

static void chan_setup_order_t_clock_never_set(ctest_t *test) {
    const chan_setup_order_step steps[] = {
        {CHAN_SETUP_ORDER_OWNERS, 0, 5, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_ADDED, 1, 10, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_REMOVED, 1, 20, 0, NULL},
        {CHAN_SETUP_ORDER_ADDED, 2, 30, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_REMOVED, 2, 40, INT64_MIN, NULL}};
    chan_setup_order_run(test, &(chan_setup_order_case){steps, 5, CHAN_SETUP_ORDER_NONE, CHAN_SETUP_ORDER_NONE});
}

static void chan_setup_order_t_moved_email(ctest_t *test) {
    const chan_setup_order_step steps[] = {
        {CHAN_SETUP_ORDER_OWNERS, 0, 5, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_ADDED, 1, 10, chan_setup_order_ahead_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_EMAIL, 1, 20, chan_setup_order_now_us, chan_setup_order_crew}};
    chan_setup_order_run(test, &(chan_setup_order_case){steps, 3, CHAN_SETUP_ORDER_STAFF, CHAN_SETUP_ORDER_NONE});
}

static void chan_setup_order_t_second_owner_list(ctest_t *test) {
    const chan_setup_order_step steps[] = {
        {CHAN_SETUP_ORDER_ADDED, 1, 10, chan_setup_order_now_us, chan_setup_order_crew},
        {CHAN_SETUP_ORDER_ADDED, 2, 11, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_OWNERS, 0, 20, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_OWNERS, 0, 30, INT64_MIN, chan_setup_order_crew}};
    chan_setup_order_run(test, &(chan_setup_order_case){steps, 4, CHAN_SETUP_ORDER_OWNER, CHAN_SETUP_ORDER_STAFF});
}

static void chan_setup_order_t_equal_numbers(ctest_t *test) {
    const chan_setup_order_step steps[] = {
        {CHAN_SETUP_ORDER_OWNERS, 0, 5, chan_setup_order_now_us, chan_setup_order_boss},
        {CHAN_SETUP_ORDER_REMOVED, 1, 20, chan_setup_order_now_us + 1, NULL},
        {CHAN_SETUP_ORDER_ADDED, 1, 20, chan_setup_order_now_us, chan_setup_order_boss}};
    chan_setup_order_run(test, &(chan_setup_order_case){steps, 3, CHAN_SETUP_ORDER_OWNER, CHAN_SETUP_ORDER_NONE});
}

CTEST_SUITE("chan_setup_order",
            {"a_redelivered_add_does_not_undo_a_removal", chan_setup_order_t_redelivered_add},
            {"a_far_future_add_does_not_outlive_a_removal", chan_setup_order_t_far_future_add},
            {"a_removal_holds_after_the_clock_was_set_back", chan_setup_order_t_clock_set_back},
            {"a_removal_written_with_no_clock_holds", chan_setup_order_t_clock_never_set},
            {"a_moved_email_takes_the_old_address_right", chan_setup_order_t_moved_email},
            {"the_second_owner_list_holds_though_its_time_is_older", chan_setup_order_t_second_owner_list},
            {"equal_numbers_go_to_the_later_delivery", chan_setup_order_t_equal_numbers})
