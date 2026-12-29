#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

static int64_t store_verdict(const channels_store_seen *event) {
    return evcat_values(&channels_store_seen_entry, (const unsigned char *)event, sizeof *event);
}

static void t_the_layout_is_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, CHANNELS_STORE_SEEN, 8231);
    CHECK_EQ_U64(test, sizeof(channels_store_seen), 176);
    CHECK_EQ_U64(test, offsetof(channels_store_seen, state), 8);
    CHECK_EQ_U64(test, offsetof(channels_store_seen, held), 16);
    CHECK_EQ_U64(test, offsetof(channels_store_seen, version), 48);
    CHECK_EQ_U64(test, CHANNELS_STORE_OPEN, 1);
    CHECK_EQ_U64(test, CHANNELS_STORE_LOCKED, 2);
    CHECK_EQ_U64(test, CHANNELS_STORE_AWAY, 3);
    CHECK_EQ_U64(test, CHANNELS_STORE_REFUSES, 4);
}

static void t_keys_are_known_only_while_the_store_is_open(ctest_t *test) {
    for (uint8_t state = 1u; state <= 4u; state++) {
        for (uint8_t held = 0u; held <= 4u; held++) {
            const channels_store_seen event = {.at_utc = 1800000000, .state = state, .held = {[31] = held}};
            CHECK_EQ_I64(test, store_verdict(&event), EVCAT_VALID);
            CHECK(test, channels_store_seen_valid(&event) == (state == 1u || held == 0u));
        }
    }
}

static void t_values_out_of_range_are_refused(ctest_t *test) {
    channels_store_seen event = {.at_utc = 1800000000, .state = 5u};
    CHECK_EQ_I64(test, store_verdict(&event), EVCAT_OUT_OF_RANGE);
    CHECK(test, !channels_store_seen_valid(&event));
    event.state = 0u;
    CHECK(test, !channels_store_seen_valid(&event));
    event = (channels_store_seen){.at_utc = 1800000000, .state = 1u, .held = {5u}};
    CHECK_EQ_I64(test, store_verdict(&event), EVCAT_OUT_OF_RANGE);
    CHECK(test, !channels_store_seen_valid(&event));
    event = (channels_store_seen){.state = 1u};
    CHECK(test, !channels_store_seen_valid(&event));
    event = (channels_store_seen){.at_utc = 1800000000, .state = 1u, .reserved = {[6] = 1u}};
    CHECK(test, !channels_store_seen_valid(&event));
    CHECK(test, !channels_store_seen_valid(NULL));
}

CTEST_SUITE("channels_store",
            {"the_layout_is_fixed", t_the_layout_is_fixed},
            {"keys_are_known_only_while_the_store_is_open", t_keys_are_known_only_while_the_store_is_open},
            {"values_out_of_range_are_refused", t_values_out_of_range_are_refused})
