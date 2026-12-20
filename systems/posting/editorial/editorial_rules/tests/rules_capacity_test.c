#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

static rules_state state;

static void t_limits_and_struct_sizes_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, RULES_CHANNELS_MAX, 16);
    CHECK_EQ_U64(test, RULES_QUIET_DATES_MAX, 64);
    CHECK_EQ_U64(test, RULES_TERMS_MAX, 128);
    CHECK_EQ_U64(test, RULES_TERM_BYTES_MAX, 64);
    CHECK_EQ_U64(test, RULES_SCHEDULED_MAX, 256);
    CHECK_EQ_U64(test, sizeof(rules_zone_set), 16);
    CHECK_EQ_U64(test, sizeof(rules_cadence_set), 16);
    CHECK_EQ_U64(test, sizeof(rules_quiet_date_set), 4);
    CHECK_EQ_U64(test, sizeof(rules_term_entry), 68);
    CHECK_EQ_U64(test, sizeof(rules_slot_set), 32);
    CHECK_EQ_U64(test, sizeof(rules_slot_record), 32);
    CHECK_EQ_U64(test, sizeof(rules_local_time), 20);
    CHECK_EQ_U64(test, sizeof(rules_utc_match), 24);
    CHECK_EQ_U64(test, sizeof(rules_post_req), 40);
    CHECK_EQ_U64(test, sizeof(rules_schedule_answer), 16);
    CHECK_EQ_U64(test, sizeof(rules_text_answer), 76);
}

static void t_channels_accept_1_to_16_and_refuse_others(ctest_t *test) {
    rules_cadence_set cadence = {.max_per_day = 1, .channel = 0};
    rules_state_init(&state);
    CHECK_EQ_U64(test, rules_apply_cadence(&state, &cadence), RULES_REFUSE_BAD_CHANNEL);
    for (uint8_t channel = 1; channel <= 16; channel++) {
        cadence.channel = channel;
        CHECK_EQ_U64(test, rules_apply_cadence(&state, &cadence), RULES_OK);
    }
    cadence.channel = 17;
    CHECK_EQ_U64(test, rules_apply_cadence(&state, &cadence), RULES_REFUSE_BAD_CHANNEL);
}

static void t_quiet_dates_cap_at_64(ctest_t *test) {
    rules_quiet_date_set quiet_date;
    rules_state_init(&state);
    for (int32_t index = 0; index < 64; index++) {
        quiet_date.local_day = 20000 + index;
        CHECK_EQ_U64(test, rules_apply_quiet_date_add(&state, &quiet_date), RULES_OK);
    }
    quiet_date.local_day = 20064;
    CHECK_EQ_U64(test, rules_apply_quiet_date_add(&state, &quiet_date), RULES_REFUSE_FULL);
}

static void t_terms_cap_at_128_and_64_bytes(ctest_t *test) {
    uint8_t word[65];
    rules_state_init(&state);
    memset(word, 'a', sizeof word);
    CHECK_EQ_U64(test, rules_apply_term_add(&state, word, 65), RULES_REFUSE_TERM_TOO_LONG);
    CHECK_EQ_U64(test, rules_apply_term_add(&state, word, 64), RULES_OK);
    for (uint32_t index = 1; index < 128; index++) {
        uint8_t item[4] = {(uint8_t)('a' + (index % 26u)), (uint8_t)('a' + ((index / 26u) % 26u)), 'x', 'z'};
        CHECK_EQ_U64(test, rules_apply_term_add(&state, item, 4), RULES_OK);
    }
    CHECK_EQ_U64(test, rules_apply_term_add(&state, (const uint8_t *)"over", 4), RULES_REFUSE_FULL);
}

static void t_scheduled_slots_cap_at_256(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_slot_set slot;
    rules_state_init(&state);
    CHECK_EQ_U64(test, rules_apply_zone(&state, &zone), RULES_OK);
    for (uint32_t index = 0; index < 256; index++) {
        memset(&slot, 0, sizeof slot);
        slot.event_id[0] = (uint8_t)(index & 0xFFu);
        slot.event_id[1] = (uint8_t)((index >> 8u) & 0xFFu);
        slot.channel = 1;
        CHECK_EQ_U64(test, rules_apply_slot_set(&state, &slot), RULES_OK);
    }
    memset(&slot, 0, sizeof slot);
    slot.event_id[2] = 1;
    slot.channel = 1;
    CHECK_EQ_U64(test, rules_apply_slot_set(&state, &slot), RULES_REFUSE_FULL);
}

CTEST_SUITE("rules_capacity",
            {"limits_and_struct_sizes_are_pinned", t_limits_and_struct_sizes_are_pinned},
            {"channels_accept_1_to_16_and_refuse_others", t_channels_accept_1_to_16_and_refuse_others},
            {"quiet_dates_cap_at_64", t_quiet_dates_cap_at_64},
            {"terms_cap_at_128_and_64_bytes", t_terms_cap_at_128_and_64_bytes},
            {"scheduled_slots_cap_at_256", t_scheduled_slots_cap_at_256})
