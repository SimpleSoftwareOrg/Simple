#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const char FIRST[] = "alpha-first-value-0123456789";
static const char SECOND[] = "alpha-second-value-987654321";

static uint32_t keyserve_outcome_put(const char *target, const char *value) {
    keyserve_kit_ask ask = keyserve_kit_put(target, value);
    return keyserve_kit_told(&ask);
}

static uint32_t keyserve_outcome_post(const char *target) {
    keyserve_kit_ask ask = keyserve_kit_post(target);
    return keyserve_kit_told(&ask);
}

static bool keyserve_begin_with_two_values(void) {
    return keyserve_kit_start() && keyserve_outcome_put("/keys/1/0", FIRST) == 200 && keyserve_outcome_put("/keys/1/1", SECOND) == 200;
}

static void keyserve_check_log_after_restart(ctest_t *test, uint32_t count, keyserve_action last) {
    CHECK(test, keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_kit_book.count, count);
    CHECK_EQ_U64(test, keyserve_kit_book.seen[count - 1u].action, last);
    CHECK_EQ_U64(test, keyserve_kit_book.known[1], count);
}

static void keyserve_back_is_not_undone_by_a_refused_event(ctest_t *test) {
    CHECK(test, keyserve_begin_with_two_values());
    keyserve_kit_event_bent = true;
    CHECK_EQ_U64(test, keyserve_outcome_post("/keys/1/2/back"), 503);
    CHECK(test, keyserve_kit_holds(1, SECOND) && keyserve_kit_change(1) == 2);
    CHECK_EQ_U64(test, keyserve_outcome_post("/keys/1/3/back"), 409);
    CHECK_EQ_U64(test, keyserve_outcome_post("/keys/1/2/remove"), 503);
    CHECK(test, keyserve_kit_holds(1, SECOND) && keyserve_kit_change(1) == 2);
    keyserve_kit_event_bent = false;
    CHECK_EQ_U64(test, keyserve_outcome_post("/keys/1/2/back"), 200);
    CHECK(test, keyserve_kit_holds(1, FIRST) && keyserve_kit_change(1) == 3);
}

static void keyserve_a_change_the_log_did_not_take_says_so(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_post("/keys/1/2/back");
    const keyserve_kit_client *client;
    CHECK(test, keyserve_begin_with_two_values());
    keyserve_kit_host_stops = true;
    client = keyserve_kit_send(&ask);
    keyserve_kit_turn();
    CHECK_EQ_U64(test, keyserve_kit_status(client), 200);
    CHECK(test, keyserve_kit_says(client, "\"change\":3,") && keyserve_kit_says(client, "\"has_previous\":true,\"logged\":false}"));
    CHECK(test, keyserve_kit_holds(1, FIRST));
    CHECK(test, strstr(keyserve_kit_lines(), "E keyserve: ALPHA_TOKEN_TEST: changed, but the log did not take the event\n") != NULL);
    keyserve_kit_host_stops = false;
    keyserve_check_log_after_restart(test, 3, KEYSERVE_ACTION_FOUND_AT_START);
}

static void keyserve_a_logged_change_says_so(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", FIRST);
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    client = keyserve_kit_send(&ask);
    CHECK(test, keyserve_kit_settle(2));
    CHECK(test, keyserve_kit_says(client, "\"has_previous\":false,\"logged\":true}"));
}

static void keyserve_a_removal_the_disk_reports_late_is_in_force_at_once(ctest_t *test) {
    CHECK(test, keyserve_begin_with_two_values());
    CHECK(test, keyserve_kit_key_fault(SIMFS_FAULT_CRASH, 4));
    CHECK_EQ_U64(test, keyserve_outcome_post("/keys/1/2/remove"), 200);
    CHECK_EQ_U64(test, keyserve_kit_value(1).len, 0);
    CHECK(test, keyserve_kit_stored(FIRST) == 0 && keyserve_kit_stored(SECOND) == 0);
    CHECK_EQ_U64(test, keyserve_kit_book.known[1], 3);
    CHECK_EQ_U64(test, keyserve_outcome_put("/keys/1/3", SECOND), 200);
    keyserve_check_log_after_restart(test, 4, KEYSERVE_ACTION_SET);
    CHECK(test, keyserve_kit_holds(1, SECOND));
}

static void keyserve_check_everything_waits(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys/list");
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 503);
    CHECK_EQ_U64(test, keyserve_outcome_post("/keys/1/2/remove"), 503);
    CHECK_EQ_U64(test, keyserve_outcome_put("/keys/2/0", SECOND), 503);
    CHECK_EQ_U64(test, keyserve_kit_value(1).len, 0);
    CHECK_EQ_U64(test, keyserve_kit_value(2).len, 0);
}

static void keyserve_an_unknown_outcome_takes_the_key_out_of_use_and_says_so(ctest_t *test) {
    static const char line[] = "E keyserve: ALPHA_TOKEN_TEST: not known whether it was written: out of use until the next start\n";
    keyserve_kit_ask ask = keyserve_kit_post("/keys/1/2/remove");
    const keyserve_kit_client *client;
    CHECK(test, keyserve_begin_with_two_values());
    CHECK(test, keyserve_kit_key_fault(SIMFS_FAULT_DIE, 4));
    client = keyserve_kit_send(&ask);
    CHECK(test, keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 503);
    CHECK(test, core_str_eq(keyserve_kit_body(client), core_str_from_cstr("{\"unknown\":true}")));
    CHECK(test, strstr(keyserve_kit_lines(), line) != NULL);
    CHECK(test, keyserve_kit_stored(FIRST) == 0 && keyserve_kit_stored(SECOND) == 0);
    CHECK(test, simfs_revive(&keyserve_kit_key_disk));
    keyserve_check_everything_waits(test);
    CHECK_EQ_U64(test, keyserve_kit_book.count, 2);
    keyserve_check_log_after_restart(test, 3, KEYSERVE_ACTION_FOUND_AT_START);
    CHECK_EQ_U64(test, keyserve_kit_value(1).len, 0);
}

CTEST_SUITE("keyserve_outcome", {"back_is_not_undone_by_a_refused_event", keyserve_back_is_not_undone_by_a_refused_event},
            {"a_change_the_log_did_not_take_says_so", keyserve_a_change_the_log_did_not_take_says_so},
            {"a_logged_change_says_so", keyserve_a_logged_change_says_so},
            {"a_removal_the_disk_reports_late_is_in_force_at_once", keyserve_a_removal_the_disk_reports_late_is_in_force_at_once},
            {"an_unknown_outcome_takes_the_key_out_of_use_and_says_so",
             keyserve_an_unknown_outcome_takes_the_key_out_of_use_and_says_so})
