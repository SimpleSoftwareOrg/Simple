#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

static channels_key_changed channels_keys_fitting(uint8_t action) {
    channels_key_changed event = {.at_utc = 1800000000, .change = 4u, .person = 1u, .fingerprint = {1u, 2u},
                                  .key = 1u, .action = action, .is_set = 1u, .has_previous = 1u};
    if (action == 3u || action == 6u) {
        memset(event.fingerprint, 0, sizeof event.fingerprint);
        event.is_set = 0u;
        event.has_previous = 0u;
    }
    if (action == 4u || action == 6u) event.person = 0u;
    if (action == 6u) event.change = 0u;
    return event;
}

static void t_channels_keys_layout_is_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, CHANNELS_KEY_CHANGED, 8225);
    CHECK_EQ_U64(test, CHANNELS_KEY_PAGE, 8226);
    CHECK_EQ_U64(test, sizeof(channels_key_changed), 32);
    CHECK_EQ_U64(test, offsetof(channels_key_changed, change), 8);
    CHECK_EQ_U64(test, offsetof(channels_key_changed, person), 12);
    CHECK_EQ_U64(test, offsetof(channels_key_changed, fingerprint), 16);
    CHECK_EQ_U64(test, offsetof(channels_key_changed, key), 24);
    CHECK_EQ_U64(test, offsetof(channels_key_changed, action), 25);
    CHECK_EQ_U64(test, offsetof(channels_key_changed, is_set), 26);
    CHECK_EQ_U64(test, offsetof(channels_key_changed, has_previous), 27);
    CHECK_EQ_U64(test, sizeof(channels_key_page), 8);
    CHECK_EQ_U64(test, channels_key_page_entry.tail_max_bytes, 256);
}

static void t_channels_keys_the_six_actions_are_numbered(ctest_t *test) {
    CHECK_EQ_U64(test, CHANNELS_KEY_SET, 1);
    CHECK_EQ_U64(test, CHANNELS_KEY_BACK, 2);
    CHECK_EQ_U64(test, CHANNELS_KEY_REMOVED, 3);
    CHECK_EQ_U64(test, CHANNELS_KEY_RENEWED, 4);
    CHECK_EQ_U64(test, CHANNELS_KEY_FOUND_AT_START, 5);
    CHECK_EQ_U64(test, CHANNELS_KEY_MISSING_AT_START, 6);
    for (uint8_t action = 1u; action <= 6u; action++) {
        channels_key_changed event = channels_keys_fitting(action);
        CHECK(test, channels_key_changed_valid(&event));
    }
}

static void t_channels_keys_set_and_previous_must_fit_the_action(ctest_t *test) {
    for (uint8_t action = 1u; action <= 6u; action++) {
        channels_key_changed event = channels_keys_fitting(action);
        if (action == 5u) continue;
        event.is_set ^= 1u;
        event.has_previous = 0u;
        event.fingerprint[0] = event.is_set;
        event.fingerprint[1] = 0u;
        CHECK(test, !channels_key_changed_valid(&event));
    }
    for (uint8_t action = 1u; action <= 6u; action++) {
        channels_key_changed event = channels_keys_fitting(action);
        event.fingerprint[0] ^= 1u;
        event.fingerprint[1] = 0u;
        CHECK(test, !channels_key_changed_valid(&event));
    }
}

static void t_channels_keys_a_key_found_removed_is_told_from_a_key_found_set(ctest_t *test) {
    channels_key_changed event = channels_keys_fitting(3u);
    event.action = 5u;
    CHECK(test, channels_key_changed_valid(&event));
    event.person = 0u;
    CHECK(test, channels_key_changed_valid(&event));
    event.has_previous = 1u;
    CHECK(test, !channels_key_changed_valid(&event));
    event = channels_keys_fitting(2u);
    event.has_previous = 0u;
    CHECK(test, !channels_key_changed_valid(&event));
}

static void t_channels_keys_person_and_number_must_fit_the_action(ctest_t *test) {
    for (uint8_t action = 1u; action <= 6u; action++) {
        channels_key_changed event = channels_keys_fitting(action);
        event.person = event.person == 0u ? 1u : 0u;
        CHECK(test, channels_key_changed_valid(&event) == (action == 5u));
        event = channels_keys_fitting(action);
        event.change = event.change == 0u ? 1u : 0u;
        CHECK(test, !channels_key_changed_valid(&event));
    }
}

static void t_channels_keys_values_out_of_range_are_refused(ctest_t *test) {
    channels_key_changed event = channels_keys_fitting(1u);
    event.key = 33u;
    CHECK(test, !channels_key_changed_valid(&event));
    CHECK_EQ_I64(test, evcat_values(&channels_key_changed_entry, (const unsigned char *)&event, sizeof event),
                 EVCAT_OUT_OF_RANGE);
    event = channels_keys_fitting(1u);
    event.key = 0u;
    CHECK(test, !channels_key_changed_valid(&event));
    event = channels_keys_fitting(1u);
    event.at_utc = 0;
    CHECK(test, !channels_key_changed_valid(&event));
    event = channels_keys_fitting(1u);
    event.action = 7u;
    CHECK(test, !channels_key_changed_valid(&event));
    event = channels_keys_fitting(1u);
    event.reserved[3] = 1u;
    CHECK(test, !channels_key_changed_valid(&event));
    CHECK(test, !channels_key_changed_valid(NULL));
}

static void t_channels_keys_page_takes_visible_bytes_up_to_its_limit(ctest_t *test) {
    char address[257];
    memset(address, 'a', sizeof address);
    CHECK(test, channels_key_page_valid(address, 256u));
    CHECK(test, !channels_key_page_valid(address, 257u));
    CHECK(test, channels_key_page_valid(NULL, 0u));
    CHECK(test, !channels_key_page_valid(NULL, 1u));
    address[5] = '!';
    address[6] = '~';
    CHECK(test, channels_key_page_valid(address, 10u));
    address[5] = ' ';
    CHECK(test, !channels_key_page_valid(address, 10u));
    address[5] = 0x7F;
    CHECK(test, !channels_key_page_valid(address, 10u));
}

CTEST_SUITE("channels_keys",
            {"layout_is_fixed", t_channels_keys_layout_is_fixed},
            {"the_six_actions_are_numbered", t_channels_keys_the_six_actions_are_numbered},
            {"set_and_previous_must_fit_the_action", t_channels_keys_set_and_previous_must_fit_the_action},
            {"a_key_found_removed_is_told_from_a_key_found_set",
             t_channels_keys_a_key_found_removed_is_told_from_a_key_found_set},
            {"person_and_number_must_fit_the_action", t_channels_keys_person_and_number_must_fit_the_action},
            {"values_out_of_range_are_refused", t_channels_keys_values_out_of_range_are_refused},
            {"page_takes_visible_bytes_up_to_its_limit", t_channels_keys_page_takes_visible_bytes_up_to_its_limit})
