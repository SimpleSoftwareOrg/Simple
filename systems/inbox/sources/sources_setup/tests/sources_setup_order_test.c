#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/src/sources_setup_internal.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

enum { SOURCES_SETUP_ORDER_ADDED = 1, SOURCES_SETUP_ORDER_REMOVED = 2, SOURCES_SETUP_ORDER_EMAIL = 3, SOURCES_SETUP_ORDER_OWNERS = 4 };

enum { SOURCES_SETUP_ORDER_NONE = 0, SOURCES_SETUP_ORDER_STAFF = 1, SOURCES_SETUP_ORDER_OWNER = 2 };

static const int64_t sources_setup_order_now_us = 1800000000000000;
static const int64_t sources_setup_order_ahead_us = 3376800000000000;
static const int64_t sources_setup_order_back_us = 1799996400000000;

static const char sources_setup_order_boss[] = "boss@example.org";
static const char sources_setup_order_crew[] = "crew@example.org";

typedef struct sources_setup_order_step {
    uint8_t what;
    uint32_t person;
    uint64_t seq;
    int64_t time_us;
    const char *email;
} sources_setup_order_step;

typedef struct sources_setup_order_case {
    const sources_setup_order_step *steps;
    uint32_t count;
    uint8_t first;
    uint8_t second;
} sources_setup_order_case;

static sources_setup_bench sources_setup_order_bench;
static _Alignas(8) unsigned char sources_setup_order_buf[256];

static bool sources_setup_order_open(void) {
    return sources_setup_bench_open(&sources_setup_order_bench);
}

static bool sources_setup_order_fold(uint16_t kind, size_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .payload = sources_setup_order_buf, .time_us = time_us, .stored = true};
    if (length > sizeof sources_setup_order_buf) return false;
    event.len = length & UINT32_MAX;
    return evtest_kit_fold(&sources_setup_order_bench.kit, &event) == EVTEST_OK;
}

static bool sources_setup_order_change(const sources_setup_order_step *step) {
    people_email_set event = {.person = step->person};
    size_t length = strlen(step->email);
    event.email_bytes = length & UINT8_MAX;
    memcpy(sources_setup_order_buf, &event, sizeof event);
    memcpy(sources_setup_order_buf + sizeof event, step->email, event.email_bytes);
    return sources_setup_order_fold(INBOX_FOREIGN_PEOPLE_EMAIL_SET, sizeof event + event.email_bytes, step->time_us);
}

static bool sources_setup_order_take(const sources_setup_order_step *step) {
    evtest_set_source(&sources_setup_order_bench.kit.bench, step->seq);
    sources_setup_order_bench.time_us = step->time_us;
    if (step->what == SOURCES_SETUP_ORDER_ADDED) {
        return sources_setup_bench_add_person(&sources_setup_order_bench, step->person, "Invented Person", step->email);
    }
    if (step->what == SOURCES_SETUP_ORDER_REMOVED) return sources_setup_bench_remove_person(&sources_setup_order_bench, step->person);
    if (step->what == SOURCES_SETUP_ORDER_EMAIL) return sources_setup_order_change(step);
    return sources_setup_bench_seed_owner(&sources_setup_order_bench, step->email);
}

static sources_setup_caller sources_setup_order_caller(const call_ticket *ticket) {
    static sources_setup_roles_book book;
    if (!sources_setup_audit_roles_copy(&sources_setup_order_bench, &book)) return (sources_setup_caller){.role = SOURCES_SETUP_ROLE_NONE};
    return sources_setup_caller_of(&book, ticket);
}

static uint8_t sources_setup_order_role(uint32_t person) {
    call_ticket ticket = {.person = person, .caller = CALL_CALLER_PERSON};
    sources_setup_caller caller = sources_setup_order_caller(&ticket);
    if (caller.role == SOURCES_SETUP_ROLE_OWNER) return SOURCES_SETUP_ORDER_OWNER;
    return caller.role == SOURCES_SETUP_ROLE_STAFF ? SOURCES_SETUP_ORDER_STAFF : SOURCES_SETUP_ORDER_NONE;
}

static void sources_setup_order_run(ctest_t *test, const sources_setup_order_case *given) {
    CHECK(test, sources_setup_order_open());
    for (uint32_t index = 0; index < given->count; index++) {
        CHECK(test, sources_setup_order_take(&given->steps[index]));
    }
    CHECK_EQ_U64(test, sources_setup_order_role(1), given->first);
    CHECK_EQ_U64(test, sources_setup_order_role(2), given->second);
}

static void sources_setup_order_t_redelivered_add(ctest_t *test) {
    const sources_setup_order_step steps[] = {
        {SOURCES_SETUP_ORDER_OWNERS, 0, 5, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_ADDED, 1, 10, sources_setup_order_now_us + 1, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_REMOVED, 1, 20, sources_setup_order_now_us + 2, NULL},
        {SOURCES_SETUP_ORDER_ADDED, 1, 10, sources_setup_order_now_us + 3, sources_setup_order_boss}};
    sources_setup_order_run(test, &(sources_setup_order_case){steps, 4, SOURCES_SETUP_ORDER_NONE, SOURCES_SETUP_ORDER_NONE});
}

static void sources_setup_order_t_far_future_add(ctest_t *test) {
    const sources_setup_order_step steps[] = {
        {SOURCES_SETUP_ORDER_OWNERS, 0, 5, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_ADDED, 1, 10, sources_setup_order_ahead_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_REMOVED, 1, 20, sources_setup_order_now_us, NULL}};
    sources_setup_order_run(test, &(sources_setup_order_case){steps, 3, SOURCES_SETUP_ORDER_NONE, SOURCES_SETUP_ORDER_NONE});
}

static void sources_setup_order_t_clock_set_back(ctest_t *test) {
    const sources_setup_order_step steps[] = {
        {SOURCES_SETUP_ORDER_OWNERS, 0, 5, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_ADDED, 1, 10, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_REMOVED, 1, 20, sources_setup_order_back_us, NULL}};
    sources_setup_order_run(test, &(sources_setup_order_case){steps, 3, SOURCES_SETUP_ORDER_NONE, SOURCES_SETUP_ORDER_NONE});
}

static void sources_setup_order_t_clock_never_set(ctest_t *test) {
    const sources_setup_order_step steps[] = {
        {SOURCES_SETUP_ORDER_OWNERS, 0, 5, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_ADDED, 1, 10, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_REMOVED, 1, 20, 0, NULL},
        {SOURCES_SETUP_ORDER_ADDED, 2, 30, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_REMOVED, 2, 40, INT64_MIN, NULL}};
    sources_setup_order_run(test, &(sources_setup_order_case){steps, 5, SOURCES_SETUP_ORDER_NONE, SOURCES_SETUP_ORDER_NONE});
}

static void sources_setup_order_t_moved_email(ctest_t *test) {
    const sources_setup_order_step steps[] = {
        {SOURCES_SETUP_ORDER_OWNERS, 0, 5, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_ADDED, 1, 10, sources_setup_order_ahead_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_EMAIL, 1, 20, sources_setup_order_now_us, sources_setup_order_crew}};
    sources_setup_order_run(test, &(sources_setup_order_case){steps, 3, SOURCES_SETUP_ORDER_STAFF, SOURCES_SETUP_ORDER_NONE});
}

static void sources_setup_order_t_second_owner_list(ctest_t *test) {
    const sources_setup_order_step steps[] = {
        {SOURCES_SETUP_ORDER_ADDED, 1, 10, sources_setup_order_now_us, sources_setup_order_crew},
        {SOURCES_SETUP_ORDER_ADDED, 2, 11, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_OWNERS, 0, 20, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_OWNERS, 0, 30, INT64_MIN, sources_setup_order_crew}};
    sources_setup_order_run(test, &(sources_setup_order_case){steps, 4, SOURCES_SETUP_ORDER_OWNER, SOURCES_SETUP_ORDER_STAFF});
}

static void sources_setup_order_t_equal_numbers(ctest_t *test) {
    const sources_setup_order_step steps[] = {
        {SOURCES_SETUP_ORDER_OWNERS, 0, 5, sources_setup_order_now_us, sources_setup_order_boss},
        {SOURCES_SETUP_ORDER_REMOVED, 1, 20, sources_setup_order_now_us + 1, NULL},
        {SOURCES_SETUP_ORDER_ADDED, 1, 20, sources_setup_order_now_us, sources_setup_order_boss}};
    sources_setup_order_run(test, &(sources_setup_order_case){steps, 3, SOURCES_SETUP_ORDER_OWNER, SOURCES_SETUP_ORDER_NONE});
}

CTEST_SUITE("sources_setup_order",
            {"a_redelivered_add_does_not_undo_a_removal", sources_setup_order_t_redelivered_add},
            {"a_far_future_add_does_not_outlive_a_removal", sources_setup_order_t_far_future_add},
            {"a_removal_holds_after_the_clock_was_set_back", sources_setup_order_t_clock_set_back},
            {"a_removal_written_with_no_clock_holds", sources_setup_order_t_clock_never_set},
            {"a_moved_email_takes_the_old_address_right", sources_setup_order_t_moved_email},
            {"the_second_owner_list_holds_though_its_time_is_older", sources_setup_order_t_second_owner_list},
            {"equal_numbers_go_to_the_later_delivery", sources_setup_order_t_equal_numbers})
