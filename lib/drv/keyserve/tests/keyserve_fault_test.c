#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const char OLD[] = "alpha-first-value-0123456789";
static const char NEW[] = "alpha-second-value-987654321";

static uint32_t keyserve_try_put(const char *target, const char *value) {
    keyserve_kit_ask ask = keyserve_kit_put(target, value);
    return keyserve_kit_told(&ask);
}

static bool keyserve_begin_with_a_key(void) {
    return keyserve_kit_start() && keyserve_try_put("/keys/1/0", OLD) == 200;
}

static void keyserve_check_old(ctest_t *test) {
    CHECK(test, keyserve_kit_holds(1, OLD));
    CHECK_EQ_U64(test, keyserve_kit_change(1), 1);
    CHECK_EQ_U64(test, keyserve_kit_book.count, 1);
    CHECK_EQ_U64(test, keyserve_kit_leaks(NEW), 0);
    CHECK(test, keyserve_kit_slots_clean());
}

static void keyserve_fill_inbox(ctest_t *test) {
    for (uint32_t round = 0; round < KEYSERVE_KIT_INBOX; round++) CHECK(test, keyserve_kit_push_page());
}

static void keyserve_a_failing_key_disk_keeps_the_old_key(ctest_t *test) {
    static const simfs_fault_kind_t kinds[] = {SIMFS_FAULT_NO_SPACE, SIMFS_FAULT_FSYNC_IO, SIMFS_FAULT_RENAME_IO};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        CHECK(test, keyserve_begin_with_a_key());
        CHECK(test, keyserve_kit_key_fault(kinds[index], 1));
        CHECK_EQ_U64(test, keyserve_try_put("/keys/1/1", NEW), 503);
        keyserve_check_old(test);
        CHECK(test, strstr(keyserve_kit_lines(), "E keyserve: ALPHA_TOKEN_TEST: not changed: the key store cannot be written\n") != NULL);
        CHECK(test, keyserve_kit_key_fault(SIMFS_FAULT_NONE, 0));
        CHECK_EQ_U64(test, keyserve_try_put("/keys/1/1", NEW), 200);
    }
}

static void keyserve_an_unknown_time_or_stale_sign_in_keys_change_nothing(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys/list");
    CHECK(test, keyserve_begin_with_a_key());
    keyserve_kit_wall_known = false;
    CHECK_EQ_U64(test, keyserve_try_put("/keys/1/1", NEW), 503);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 503);
    keyserve_kit_wall_known = true;
    keyserve_kit_keys()->age_s = 86400;
    CHECK_EQ_U64(test, keyserve_try_put("/keys/1/1", NEW), 401);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 401);
    keyserve_kit_keys()->age_s = 0;
    keyserve_check_old(test);
}

static void keyserve_low_space_changes_nothing(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/1", NEW);
    const keyserve_kit_client *client;
    CHECK(test, keyserve_begin_with_a_key());
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL);
    keyserve_kit_turn_as(true, 0);
    CHECK_EQ_U64(test, keyserve_kit_status(client), 503);
    CHECK(test, keyserve_kit_says(client, "Retry-After: 2\r\n"));
    keyserve_check_old(test);
}

static void keyserve_what_changes_while_a_body_arrives_is_checked_again(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/1", NULL);
    keyserve_kit_client *client;
    ask.length = "28";
    CHECK(test, keyserve_begin_with_a_key());
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    keyserve_kit_ana_is_owner = false;
    CHECK(test, keyserve_kit_feed(client, NEW, sizeof NEW - 1u) && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 403);
    keyserve_kit_ana_is_owner = true;
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    keyserve_kit_wall_known = false;
    CHECK(test, keyserve_kit_feed(client, NEW, sizeof NEW - 1u) && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 503);
    keyserve_check_old(test);
}

static void keyserve_a_full_inbox_holds_one_event_and_stops_the_next_change(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/1", NEW);
    const keyserve_kit_client *client;
    CHECK(test, keyserve_begin_with_a_key());
    keyserve_fill_inbox(test);
    client = keyserve_kit_send(&ask);
    keyserve_kit_turn();
    CHECK_EQ_U64(test, keyserve_kit_status(client), 200);
    CHECK(test, drv_inlet_holding(&keyserve_kit_driver.inlet));
    ask = keyserve_kit_put("/keys/1/2", OLD);
    client = keyserve_kit_send(&ask);
    keyserve_kit_turn();
    CHECK_EQ_U64(test, keyserve_kit_status(client), 503);
    CHECK(test, keyserve_kit_holds(1, NEW));
    CHECK(test, keyserve_kit_run() && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_book.count, 2);
    CHECK_EQ_U64(test, keyserve_kit_book.known[1], 2);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
}

static void keyserve_an_event_that_waits_stops_an_open_change(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/2/0", NULL);
    keyserve_kit_client *open;
    ask.length = "28";
    CHECK(test, keyserve_begin_with_a_key());
    open = keyserve_kit_send(&ask);
    CHECK(test, open != NULL && keyserve_kit_settle(1));
    keyserve_fill_inbox(test);
    ask = keyserve_kit_put("/keys/1/1", NEW);
    CHECK(test, keyserve_kit_send(&ask) != NULL);
    keyserve_kit_turn();
    CHECK(test, drv_inlet_holding(&keyserve_kit_driver.inlet));
    CHECK(test, keyserve_kit_feed(open, NEW, sizeof NEW - 1u));
    keyserve_kit_turn();
    CHECK_EQ_U64(test, keyserve_kit_status(open), 503);
    CHECK_EQ_U64(test, keyserve_kit_change(2), 0);
    CHECK(test, keyserve_kit_run() && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_book.known[1], 2);
}

static void keyserve_an_event_that_is_not_valid_stops_the_change_before_the_write(ctest_t *test) {
    bool *const flags[] = {&keyserve_kit_events_fit, &keyserve_kit_event_bent};
    for (size_t index = 0; index < 2; index++) {
        uint64_t steps;
        CHECK(test, keyserve_begin_with_a_key());
        steps = simfs_steps(&keyserve_kit_key_disk);
        *flags[index] = !*flags[index];
        CHECK_EQ_U64(test, keyserve_try_put("/keys/1/1", NEW), 503);
        CHECK_EQ_U64(test, simfs_steps(&keyserve_kit_key_disk), steps);
        keyserve_check_old(test);
        CHECK(test, strstr(keyserve_kit_lines(), "E keyserve: ALPHA_TOKEN_TEST: not changed: the event is not valid\n") != NULL);
        *flags[index] = !*flags[index];
        CHECK_EQ_U64(test, keyserve_try_put("/keys/1/1", NEW), 200);
        CHECK_EQ_U64(test, keyserve_kit_book.count, 2);
    }
}

static void keyserve_a_damaged_book_stops_everything_but_the_page(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_get("/keys/list");
    CHECK(test, keyserve_begin_with_a_key());
    CHECK(test, keyserve_kit_damage_book());
    keyserve_kit_lines_reset();
    CHECK(test, keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_kit_book.count, 1);
    CHECK(test, strcmp(keyserve_kit_lines(), "E keyserve: no key was compared: the key store cannot be read\n") == 0);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 503);
    CHECK_EQ_U64(test, keyserve_try_put("/keys/1/0", NEW), 503);
    CHECK_EQ_U64(test, keyserve_try_put("/keys/1/1", NEW), 503);
    ask = keyserve_kit_get("/keys");
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
}

CTEST_SUITE("keyserve_fault", {"a_failing_key_disk_keeps_the_old_key", keyserve_a_failing_key_disk_keeps_the_old_key},
            {"an_unknown_time_or_stale_sign_in_keys_change_nothing", keyserve_an_unknown_time_or_stale_sign_in_keys_change_nothing},
            {"low_space_changes_nothing", keyserve_low_space_changes_nothing},
            {"what_changes_while_a_body_arrives_is_checked_again", keyserve_what_changes_while_a_body_arrives_is_checked_again},
            {"a_full_inbox_holds_one_event_and_stops_the_next_change",
             keyserve_a_full_inbox_holds_one_event_and_stops_the_next_change},
            {"an_event_that_waits_stops_an_open_change", keyserve_an_event_that_waits_stops_an_open_change},
            {"an_event_that_is_not_valid_stops_the_change_before_the_write",
             keyserve_an_event_that_is_not_valid_stops_the_change_before_the_write},
            {"a_damaged_book_stops_everything_but_the_page", keyserve_a_damaged_book_stops_everything_but_the_page})
