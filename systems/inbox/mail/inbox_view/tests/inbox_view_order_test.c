#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"

enum { INBOX_VIEW_ORDER_ADDED = 1, INBOX_VIEW_ORDER_REMOVED = 2, INBOX_VIEW_ORDER_EMAIL = 3, INBOX_VIEW_ORDER_OWNERS = 4 };

enum { INBOX_VIEW_ORDER_NONE = 0, INBOX_VIEW_ORDER_STAFF = 1, INBOX_VIEW_ORDER_OWNER = 2 };

static const int64_t inbox_view_order_now_us = 1800000000000000;
static const int64_t inbox_view_order_ahead_us = 3376800000000000;
static const int64_t inbox_view_order_back_us = 1799996400000000;

static const char inbox_view_order_boss[] = "boss@example.org";
static const char inbox_view_order_crew[] = "crew@example.org";

typedef struct inbox_view_order_step {
    uint8_t what;
    uint32_t person;
    uint64_t seq;
    int64_t time_us;
    const char *email;
} inbox_view_order_step;

typedef struct inbox_view_order_case {
    const inbox_view_order_step *steps;
    uint32_t count;
    uint8_t first;
    uint8_t second;
} inbox_view_order_case;

static inbox_view_bench inbox_view_order_bench;
static _Alignas(8) unsigned char inbox_view_order_buf[256];

static bool inbox_view_order_open(void) {
    return inbox_view_bench_open(&inbox_view_order_bench);
}

static bool inbox_view_order_fold(uint16_t kind, size_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .payload = inbox_view_order_buf, .time_us = time_us, .stored = true};
    if (length > sizeof inbox_view_order_buf) return false;
    event.len = length & UINT32_MAX;
    return evtest_kit_fold(&inbox_view_order_bench.kit, &event) == EVTEST_OK;
}

static bool inbox_view_order_change(const inbox_view_order_step *step) {
    people_email_set event = {.person = step->person};
    size_t length = strlen(step->email);
    event.email_bytes = length & UINT8_MAX;
    memcpy(inbox_view_order_buf, &event, sizeof event);
    memcpy(inbox_view_order_buf + sizeof event, step->email, event.email_bytes);
    return inbox_view_order_fold(INBOX_FOREIGN_PEOPLE_EMAIL_SET, sizeof event + event.email_bytes, step->time_us);
}

static bool inbox_view_order_take(const inbox_view_order_step *step) {
    evtest_set_source(&inbox_view_order_bench.kit.bench, step->seq);
    inbox_view_order_bench.time_us = step->time_us;
    if (step->what == INBOX_VIEW_ORDER_ADDED) return inbox_view_bench_add_person(&inbox_view_order_bench, step->person, "Invented Person", step->email);
    if (step->what == INBOX_VIEW_ORDER_REMOVED) return inbox_view_bench_remove_person(&inbox_view_order_bench, step->person);
    if (step->what == INBOX_VIEW_ORDER_EMAIL) return inbox_view_order_change(step);
    return inbox_view_bench_seed_owner(&inbox_view_order_bench, step->email);
}

static uint8_t inbox_view_order_role(uint32_t person) {
    call_ticket ticket = {.person = person, .caller = CALL_CALLER_PERSON};
    inbox_view_caller caller = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_order_bench), &ticket);
    if (caller.role == INBOX_VIEW_ROLE_OWNER) return INBOX_VIEW_ORDER_OWNER;
    return caller.role == INBOX_VIEW_ROLE_STAFF ? INBOX_VIEW_ORDER_STAFF : INBOX_VIEW_ORDER_NONE;
}

static void inbox_view_order_run(ctest_t *test, const inbox_view_order_case *given) {
    CHECK(test, inbox_view_order_open());
    for (uint32_t index = 0; index < given->count; index++) {
        CHECK(test, inbox_view_order_take(&given->steps[index]));
    }
    CHECK_EQ_U64(test, inbox_view_order_role(1), given->first);
    CHECK_EQ_U64(test, inbox_view_order_role(2), given->second);
}

static void inbox_view_order_t_redelivered_add(ctest_t *test) {
    const inbox_view_order_step steps[] = {
        {INBOX_VIEW_ORDER_OWNERS, 0, 5, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_ADDED, 1, 10, inbox_view_order_now_us + 1, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_REMOVED, 1, 20, inbox_view_order_now_us + 2, NULL},
        {INBOX_VIEW_ORDER_ADDED, 1, 10, inbox_view_order_now_us + 3, inbox_view_order_boss}};
    inbox_view_order_run(test, &(inbox_view_order_case){steps, 4, INBOX_VIEW_ORDER_NONE, INBOX_VIEW_ORDER_NONE});
}

static void inbox_view_order_t_far_future_add(ctest_t *test) {
    const inbox_view_order_step steps[] = {
        {INBOX_VIEW_ORDER_OWNERS, 0, 5, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_ADDED, 1, 10, inbox_view_order_ahead_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_REMOVED, 1, 20, inbox_view_order_now_us, NULL}};
    inbox_view_order_run(test, &(inbox_view_order_case){steps, 3, INBOX_VIEW_ORDER_NONE, INBOX_VIEW_ORDER_NONE});
}

static void inbox_view_order_t_clock_set_back(ctest_t *test) {
    const inbox_view_order_step steps[] = {
        {INBOX_VIEW_ORDER_OWNERS, 0, 5, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_ADDED, 1, 10, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_REMOVED, 1, 20, inbox_view_order_back_us, NULL}};
    inbox_view_order_run(test, &(inbox_view_order_case){steps, 3, INBOX_VIEW_ORDER_NONE, INBOX_VIEW_ORDER_NONE});
}

static void inbox_view_order_t_clock_never_set(ctest_t *test) {
    const inbox_view_order_step steps[] = {
        {INBOX_VIEW_ORDER_OWNERS, 0, 5, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_ADDED, 1, 10, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_REMOVED, 1, 20, 0, NULL},
        {INBOX_VIEW_ORDER_ADDED, 2, 30, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_REMOVED, 2, 40, INT64_MIN, NULL}};
    inbox_view_order_run(test, &(inbox_view_order_case){steps, 5, INBOX_VIEW_ORDER_NONE, INBOX_VIEW_ORDER_NONE});
}

static void inbox_view_order_t_moved_email(ctest_t *test) {
    const inbox_view_order_step steps[] = {
        {INBOX_VIEW_ORDER_OWNERS, 0, 5, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_ADDED, 1, 10, inbox_view_order_ahead_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_EMAIL, 1, 20, inbox_view_order_now_us, inbox_view_order_crew}};
    inbox_view_order_run(test, &(inbox_view_order_case){steps, 3, INBOX_VIEW_ORDER_STAFF, INBOX_VIEW_ORDER_NONE});
}

static void inbox_view_order_t_second_owner_list(ctest_t *test) {
    const inbox_view_order_step steps[] = {
        {INBOX_VIEW_ORDER_ADDED, 1, 10, inbox_view_order_now_us, inbox_view_order_crew},
        {INBOX_VIEW_ORDER_ADDED, 2, 11, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_OWNERS, 0, 20, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_OWNERS, 0, 30, INT64_MIN, inbox_view_order_crew}};
    inbox_view_order_run(test, &(inbox_view_order_case){steps, 4, INBOX_VIEW_ORDER_OWNER, INBOX_VIEW_ORDER_STAFF});
}

static void inbox_view_order_t_equal_numbers(ctest_t *test) {
    const inbox_view_order_step steps[] = {
        {INBOX_VIEW_ORDER_OWNERS, 0, 5, inbox_view_order_now_us, inbox_view_order_boss},
        {INBOX_VIEW_ORDER_REMOVED, 1, 20, inbox_view_order_now_us + 1, NULL},
        {INBOX_VIEW_ORDER_ADDED, 1, 20, inbox_view_order_now_us, inbox_view_order_boss}};
    inbox_view_order_run(test, &(inbox_view_order_case){steps, 3, INBOX_VIEW_ORDER_OWNER, INBOX_VIEW_ORDER_NONE});
}

CTEST_SUITE("inbox_view_order",
            {"a_redelivered_add_does_not_undo_a_removal", inbox_view_order_t_redelivered_add},
            {"a_far_future_add_does_not_outlive_a_removal", inbox_view_order_t_far_future_add},
            {"a_removal_holds_after_the_clock_was_set_back", inbox_view_order_t_clock_set_back},
            {"a_removal_written_with_no_clock_holds", inbox_view_order_t_clock_never_set},
            {"a_moved_email_takes_the_old_address_right", inbox_view_order_t_moved_email},
            {"the_second_owner_list_holds_though_its_time_is_older", inbox_view_order_t_second_owner_list},
            {"equal_numbers_go_to_the_later_delivery", inbox_view_order_t_equal_numbers})
