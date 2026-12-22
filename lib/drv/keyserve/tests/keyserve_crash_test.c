#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

enum { POINTS = 40 };

static const char FIRST[] = "alpha-first-value-0123456789";
static const char SECOND[] = "alpha-second-value-987654321";

typedef struct keyserve_crash {
    bool told;
    bool stored;
    uint32_t events;
} keyserve_crash;

static uint32_t keyserve_crash_put(const char *target, const char *value) {
    keyserve_kit_ask ask = keyserve_kit_put(target, value);
    return keyserve_kit_told(&ask);
}

static bool keyserve_replace_and_stop(void) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/1", SECOND);
    const keyserve_kit_client *client = keyserve_kit_send(&ask);
    (void)keyserve_kit_settle(3);
    return keyserve_kit_status(client) == 200;
}

static void keyserve_check_replays(ctest_t *test, bool stored) {
    uint64_t change = keyserve_kit_change(1);
    CHECK_EQ_U64(test, keyserve_crash_put("/keys/1/0", FIRST), 409);
    CHECK_EQ_U64(test, keyserve_kit_change(1), change);
    CHECK(test, keyserve_kit_holds(1, stored ? SECOND : FIRST));
    CHECK_EQ_U64(test, keyserve_crash_put("/keys/1/1", SECOND), stored ? 409 : 200);
    CHECK(test, keyserve_kit_holds(1, SECOND));
    CHECK_EQ_U64(test, keyserve_kit_change(1), 2);
    CHECK_EQ_U64(test, keyserve_crash_put("/keys/1/0", FIRST), 409);
}

static keyserve_crash keyserve_start_after_crash(ctest_t *test, bool told) {
    keyserve_crash seen = {.told = told, .stored = false, .events = 0};
    CHECK(test, keyserve_kit_restart());
    seen.stored = keyserve_kit_holds(1, SECOND);
    seen.events = keyserve_kit_book.count;
    CHECK(test, seen.stored || keyserve_kit_holds(1, FIRST));
    CHECK(test, seen.stored || !told);
    CHECK_EQ_U64(test, keyserve_kit_change(1), seen.stored ? 2 : 1);
    CHECK_EQ_U64(test, keyserve_kit_book.known[1], seen.stored ? 2 : 1);
    CHECK_EQ_U64(test, seen.events, seen.stored ? 2 : 1);
    CHECK(test, keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_kit_book.count, seen.events);
    keyserve_check_replays(test, seen.stored);
    return seen;
}

static keyserve_crash keyserve_crash_at(ctest_t *test, simfs_fault_kind_t kind, uint64_t point) {
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_crash_put("/keys/1/0", FIRST), 200);
    CHECK(test, keyserve_kit_key_fault(kind, point));
    return keyserve_start_after_crash(test, keyserve_replace_and_stop());
}

static void keyserve_a_dying_key_disk_leaves_the_old_or_the_new_key(ctest_t *test, simfs_fault_kind_t kind, uint32_t least_new) {
    uint32_t kept_old = 0;
    uint32_t kept_new = 0;
    keyserve_crash seen = {.told = false, .stored = false, .events = 0};
    for (uint64_t point = 1; point <= POINTS && !seen.told; point++) {
        seen = keyserve_crash_at(test, kind, point);
        kept_old += seen.stored ? 0u : 1u;
        kept_new += seen.stored && !seen.told ? 1u : 0u;
    }
    CHECK(test, seen.told);
    CHECK(test, kept_old >= 1 && kept_new >= least_new);
}

static void keyserve_a_dead_key_disk_never_leaves_half_a_key(ctest_t *test) {
    keyserve_a_dying_key_disk_leaves_the_old_or_the_new_key(test, SIMFS_FAULT_DIE, 1);
}

static void keyserve_a_crash_at_any_step_never_leaves_half_a_key(ctest_t *test) {
    keyserve_a_dying_key_disk_leaves_the_old_or_the_new_key(test, SIMFS_FAULT_CRASH, 0);
}

static void keyserve_a_dead_log_never_loses_the_news(ctest_t *test) {
    uint32_t found = 0;
    bool logged = false;
    for (uint64_t point = 1; point <= POINTS && !logged; point++) {
        keyserve_crash seen;
        CHECK(test, keyserve_kit_start());
        CHECK_EQ_U64(test, keyserve_crash_put("/keys/1/0", FIRST), 200);
        CHECK(test, keyserve_kit_log_fault(SIMFS_FAULT_DIE, point));
        seen = keyserve_start_after_crash(test, keyserve_replace_and_stop());
        CHECK(test, seen.told && seen.stored);
        logged = keyserve_kit_book.seen[1].action == KEYSERVE_ACTION_SET;
        found += keyserve_kit_book.seen[1].action == KEYSERVE_ACTION_FOUND_AT_START ? 1u : 0u;
    }
    CHECK(test, logged && found >= 1);
}

static void keyserve_a_stop_between_book_and_event_is_found_once(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/1", SECOND);
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_crash_put("/keys/1/0", FIRST), 200);
    client = keyserve_kit_send(&ask);
    keyserve_kit_turn();
    CHECK_EQ_U64(test, keyserve_kit_status(client), 200);
    CHECK_EQ_U64(test, keyserve_kit_book.count, 1);
    CHECK(test, keyserve_start_after_crash(test, true).stored);
    CHECK_EQ_U64(test, keyserve_kit_book.seen[1].action, KEYSERVE_ACTION_FOUND_AT_START);
}

CTEST_SUITE("keyserve_crash", {"a_dead_key_disk_never_leaves_half_a_key", keyserve_a_dead_key_disk_never_leaves_half_a_key},
            {"a_crash_at_any_step_never_leaves_half_a_key", keyserve_a_crash_at_any_step_never_leaves_half_a_key},
            {"a_dead_log_never_loses_the_news", keyserve_a_dead_log_never_loses_the_news},
            {"a_stop_between_book_and_event_is_found_once", keyserve_a_stop_between_book_and_event_is_found_once})
