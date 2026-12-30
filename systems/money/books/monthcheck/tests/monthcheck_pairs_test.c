#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/src/monthcheck_glue.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

enum { ACCOUNT_KIND = 4097, DEVICE_KIND = 4098, UNMATCHED_KIND = 4099, OPEN_KIND = 4100, PAIRS_MAX = 64 };

typedef struct raise_pair {
    uint16_t kind;
    uint8_t subject[BOOKS_SUBJECT_BYTES];
} raise_pair;

static const char *const months[] = {"2000-01-01", "2000-02-01", "2002-09-01",
                                     "2026-11-01", "2099-11-01", "2099-12-01"};
static raise_pair pairs[PAIRS_MAX];
static uint32_t pair_count;

static raise_pair numbered(uint16_t kind, uint8_t number, const char *month) {
    raise_pair pair;
    memset(&pair, 0, sizeof pair);
    pair.kind = kind;
    pair.subject[0] = number;
    monthcheck_subject_month(pair.subject, 1, world_day(month));
    return pair;
}

static raise_pair monthly(uint16_t kind, const char *month) {
    raise_pair pair;
    memset(&pair, 0, sizeof pair);
    pair.kind = kind;
    monthcheck_subject_month(pair.subject, 0, world_day(month));
    return pair;
}

static void put_pair(raise_pair pair) {
    if (pair_count < PAIRS_MAX) pairs[pair_count++] = pair;
}

static void list_pairs(void) {
    static const uint8_t accounts[] = {1, 2, 15, 16};
    static const uint8_t devices[] = {1, 2, 7, 8};
    pair_count = 0;
    for (uint32_t month = 0; month < sizeof months / sizeof months[0]; month++) {
        for (uint32_t index = 0; index < sizeof accounts; index++) {
            put_pair(numbered(ACCOUNT_KIND, accounts[index], months[month]));
            put_pair(numbered(DEVICE_KIND, devices[index], months[month]));
        }
        put_pair(monthly(UNMATCHED_KIND, months[month]));
        put_pair(monthly(OPEN_KIND, months[month]));
    }
}

static const monthcheck_raises *book(void) {
    return &world_now()->mine.raises;
}

static bool opened(const raise_pair *pair) {
    notify_opened event;
    memset(&event, 0, sizeof event);
    event.kind = pair->kind;
    memcpy(event.subject, pair->subject, sizeof event.subject);
    return world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_OPENED, &event, sizeof event);
}

static bool raised(const raise_pair *pair) {
    notify_raise event;
    memset(&event, 0, sizeof event);
    event.kind = pair->kind;
    memcpy(event.subject, pair->subject, sizeof event.subject);
    return world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_RAISE, &event, sizeof event);
}

static bool rejected(const raise_pair *pair) {
    notify_rejected event;
    memset(&event, 0, sizeof event);
    event.kind = pair->kind;
    event.reason = NOTIFY_REJECT_BAD_FIELD;
    memcpy(event.subject, pair->subject, sizeof event.subject);
    return world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_REJECTED, &event, sizeof event);
}

static bool is_raised(const raise_pair *pair) {
    return monthcheck_raised(book(), pair->kind, pair->subject);
}

static bool is_waiting(const raise_pair *pair) {
    return monthcheck_waiting(book(), pair->kind, pair->subject);
}

static void t_every_pair_is_remembered_apart(ctest_t *test) {
    list_pairs();
    CHECK_EQ_U64(test, pair_count, 60);
    world_reset();
    for (uint32_t index = 0; index < pair_count; index++) {
        for (uint32_t other = index; other < pair_count; other++) CHECK(test, !is_raised(&pairs[other]));
        CHECK(test, opened(&pairs[index]));
        for (uint32_t other = 0; other <= index; other++) CHECK(test, is_raised(&pairs[other]));
    }
    CHECK_EQ_U64(test, book()->n_ignored, 0);
}

static void check_no_pair(ctest_t *test, const raise_pair *pair) {
    static monthcheck_raises before;
    memcpy(&before, book(), sizeof before);
    CHECK(test, opened(pair));
    CHECK(test, !is_raised(pair));
    CHECK_EQ_MEM(test, book()->raised, sizeof before.raised, before.raised, sizeof before.raised);
}

static void t_a_subject_that_is_no_pair_is_only_counted(ctest_t *test) {
    raise_pair stray;
    world_reset();
    stray = numbered(ACCOUNT_KIND, 0, "2026-11-01");
    check_no_pair(test, &stray);
    stray = numbered(ACCOUNT_KIND, 17, "2026-11-01");
    check_no_pair(test, &stray);
    stray = numbered(DEVICE_KIND, 9, "2026-11-01");
    check_no_pair(test, &stray);
    stray = numbered(DEVICE_KIND, 1, "2026-11-02");
    check_no_pair(test, &stray);
    stray = monthly(OPEN_KIND, "1999-12-01");
    check_no_pair(test, &stray);
    CHECK_EQ_U64(test, book()->n_ignored, 5);
}

static void t_any_other_byte_of_a_subject_must_be_zero(ctest_t *test) {
    uint32_t strays = 0;
    world_reset();
    for (uint32_t index = 4; index < BOOKS_SUBJECT_BYTES; index++) {
        raise_pair stray = monthly(UNMATCHED_KIND, "2026-11-01");
        stray.subject[index] = 1;
        check_no_pair(test, &stray);
        strays++;
    }
    for (uint32_t index = 5; index < BOOKS_SUBJECT_BYTES; index++) {
        raise_pair stray = numbered(ACCOUNT_KIND, 1, "2026-11-01");
        stray.subject[index] = 1;
        check_no_pair(test, &stray);
        strays++;
    }
    CHECK_EQ_U64(test, book()->n_ignored, strays);
}

static void t_a_kind_of_another_module_is_not_even_counted(ctest_t *test) {
    raise_pair before = monthly(4096, "2026-11-01");
    raise_pair after = monthly(4101, "2026-11-01");
    world_reset();
    check_no_pair(test, &before);
    check_no_pair(test, &after);
    CHECK_EQ_U64(test, book()->n_ignored, 0);
    CHECK(test, !monthcheck_raised(NULL, UNMATCHED_KIND, after.subject));
}

static bool thirty_two_waiting(void) {
    list_pairs();
    world_reset();
    for (uint32_t index = 0; index < 32; index++) {
        if (is_waiting(&pairs[index]) || !raised(&pairs[index])) return false;
    }
    return true;
}

static void t_thirty_two_raises_can_wait_and_one_more_is_only_counted(ctest_t *test) {
    CHECK(test, thirty_two_waiting());
    CHECK_EQ_U64(test, book()->n_pending_full, 0);
    CHECK(test, raised(&pairs[31]));
    CHECK_EQ_U64(test, book()->n_pending_full, 0);
    CHECK(test, raised(&pairs[32]));
    CHECK_EQ_U64(test, book()->n_pending_full, 1);
    CHECK(test, !is_waiting(&pairs[32]));
}

static void t_each_waiting_raise_is_released_alone(ctest_t *test) {
    CHECK(test, thirty_two_waiting());
    for (uint32_t index = 32; index-- > 0;) {
        CHECK(test, is_waiting(&pairs[index]));
        CHECK(test, rejected(&pairs[index]));
        CHECK(test, !is_waiting(&pairs[index]) && !is_raised(&pairs[index]));
    }
}

CTEST_SUITE("monthcheck_pairs",
            {"every_pair_is_remembered_apart", t_every_pair_is_remembered_apart},
            {"a_subject_that_is_no_pair_is_only_counted", t_a_subject_that_is_no_pair_is_only_counted},
            {"any_other_byte_of_a_subject_must_be_zero", t_any_other_byte_of_a_subject_must_be_zero},
            {"a_kind_of_another_module_is_not_even_counted", t_a_kind_of_another_module_is_not_even_counted},
            {"thirty_two_raises_can_wait_and_one_more_is_only_counted",
             t_thirty_two_raises_can_wait_and_one_more_is_only_counted},
            {"each_waiting_raise_is_released_alone", t_each_waiting_raise_is_released_alone})
