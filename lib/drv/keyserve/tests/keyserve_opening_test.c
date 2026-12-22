#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const char VALUE[] = "alpha-first-value-0123456789";
static const char OTHER[] = "alpha-second-value-987654321";

static uint32_t keyserve_open_put(const char *target, const char *value) {
    keyserve_kit_ask ask = keyserve_kit_put(target, value);
    return keyserve_kit_told(&ask);
}

static void keyserve_check_seen(ctest_t *test, uint32_t index, const keyserve_kit_changed *wanted) {
    const keyserve_kit_changed *seen = &keyserve_kit_book.seen[index];
    CHECK(test, index < keyserve_kit_book.count);
    CHECK_EQ_U64(test, seen->action, wanted->action);
    CHECK_EQ_U64(test, seen->number, wanted->number);
    CHECK_EQ_U64(test, seen->change, wanted->change);
    CHECK_EQ_U64(test, seen->person, wanted->person);
    CHECK_EQ_U64(test, seen->is_set, wanted->is_set);
}

static void keyserve_the_pages_address_is_told_once(ctest_t *test) {
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_kit_book.pages, 1);
    CHECK_EQ_U64(test, keyserve_kit_book.count, 0);
    CHECK(test, core_str_eq((core_str_t){.ptr = keyserve_kit_book.page, .len = keyserve_kit_book.page_len},
                            core_str_from_cstr("https://keys.example.com/keys")));
    CHECK(test, keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_kit_book.pages, 1);
}

static void keyserve_a_change_the_log_missed_is_found_once(ctest_t *test) {
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_open_put("/keys/1/0", VALUE), 200);
    CHECK_EQ_U64(test, keyserve_open_put("/keys/5/0", "a-hook-secret"), 200);
    keyserve_kit_wait(5000);
    CHECK(test, keyserve_kit_lose_log() && keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_kit_book.count, 2);
    keyserve_check_seen(test, 0, &(keyserve_kit_changed){.action = 5, .number = 1, .change = 1, .person = 6, .is_set = 1});
    keyserve_check_seen(test, 1, &(keyserve_kit_changed){.action = 5, .number = 5, .change = 2, .person = 6, .is_set = 1});
    CHECK_EQ_U64(test, (uint64_t)keyserve_kit_book.seen[0].at_utc, KEYSERVE_KIT_NOW);
    CHECK(test, keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_kit_book.count, 2);
}

static void keyserve_a_removed_key_is_found_as_removed(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_post("/keys/1/1/remove");
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_open_put("/keys/1/0", VALUE), 200);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
    CHECK(test, keyserve_kit_lose_log() && keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_kit_book.count, 1);
    keyserve_check_seen(test, 0, &(keyserve_kit_changed){.action = 5, .number = 1, .change = 2, .person = 6});
}

static void keyserve_a_lost_book_is_missed_once(ctest_t *test) {
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_open_put("/keys/2/0", VALUE), 200);
    CHECK(test, keyserve_kit_lose_book() && keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_kit_book.count, 2);
    keyserve_check_seen(test, 1, &(keyserve_kit_changed){.action = 6, .number = 2});
    CHECK_EQ_U64(test, keyserve_kit_book.known[2], 0);
    CHECK(test, keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_kit_book.count, 2);
    CHECK_EQ_U64(test, keyserve_open_put("/keys/2/1", OTHER), 409);
    CHECK_EQ_U64(test, keyserve_open_put("/keys/2/0", OTHER), 200);
}

static void keyserve_an_older_book_is_missed_and_then_found(ctest_t *test) {
    secrets_change change = {.kind = SECRETS_KEY_SET, .number = 1, .value = {.ptr = OTHER, .len = sizeof OTHER - 1u}, .person = 9,
                             .seconds = KEYSERVE_KIT_NOW};
    keybook_fact facts;
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_open_put("/keys/1/0", VALUE), 200);
    CHECK_EQ_U64(test, keyserve_open_put("/keys/1/1", OTHER), 200);
    CHECK(test, keyserve_kit_lose_book() && keyserve_kit_reboot());
    CHECK_EQ_U64(test, secrets_key_change(&keyserve_kit_store, &change, &facts), SECRETS_KEY_OK);
    CHECK_EQ_U64(test, facts.change, 1);
    CHECK(test, keyserve_kit_settle(8) && keyserve_kit_driver.opening.settled);
    CHECK_EQ_U64(test, keyserve_kit_book.count, 4);
    keyserve_check_seen(test, 2, &(keyserve_kit_changed){.action = 6, .number = 1});
    keyserve_check_seen(test, 3, &(keyserve_kit_changed){.action = 5, .number = 1, .change = 1, .person = 9, .is_set = 1});
    CHECK(test, keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_kit_book.count, 4);
}

static void keyserve_one_event_goes_out_a_turn_and_changes_wait_for_the_last(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/1", OTHER);
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_open_put("/keys/1/0", VALUE), 200);
    CHECK_EQ_U64(test, keyserve_open_put("/keys/2/0", VALUE), 200);
    CHECK(test, keyserve_kit_lose_log() && keyserve_kit_reboot());
    client = keyserve_kit_send(&ask);
    CHECK(test, keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_book.count, 1);
    CHECK_EQ_U64(test, keyserve_kit_status(client), 503);
    CHECK(test, keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_book.count, 2);
    CHECK(test, keyserve_kit_settle(2) && keyserve_kit_driver.opening.settled);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
}

static void keyserve_a_missing_key_waits_for_the_time(ctest_t *test) {
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_open_put("/keys/1/0", VALUE), 200);
    keyserve_kit_wall_known = false;
    CHECK(test, keyserve_kit_lose_book() && keyserve_kit_reboot() && keyserve_kit_settle(8));
    CHECK(test, !keyserve_kit_driver.opening.settled);
    CHECK_EQ_U64(test, keyserve_kit_book.count, 1);
    keyserve_kit_wall_known = true;
    CHECK(test, keyserve_kit_settle(4) && keyserve_kit_driver.opening.settled);
    CHECK_EQ_U64(test, keyserve_kit_book.count, 2);
}

CTEST_SUITE("keyserve_opening", {"the_pages_address_is_told_once", keyserve_the_pages_address_is_told_once},
            {"a_change_the_log_missed_is_found_once", keyserve_a_change_the_log_missed_is_found_once},
            {"a_removed_key_is_found_as_removed", keyserve_a_removed_key_is_found_as_removed},
            {"a_lost_book_is_missed_once", keyserve_a_lost_book_is_missed_once},
            {"an_older_book_is_missed_and_then_found", keyserve_an_older_book_is_missed_and_then_found},
            {"one_event_goes_out_a_turn_and_changes_wait_for_the_last",
             keyserve_one_event_goes_out_a_turn_and_changes_wait_for_the_last},
            {"a_missing_key_waits_for_the_time", keyserve_a_missing_key_waits_for_the_time})
