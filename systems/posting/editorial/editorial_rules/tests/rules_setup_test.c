#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

enum { SETUP_CHANNEL = 2, SETUP_DAY = 20619 };

typedef struct setup_change {
    const char *what;
    void (*make)(rules_state *state, rules_setup_ask *ask);
} setup_change;

static const uint8_t SETUP_EVENT[RULES_ID_BYTES] = {7};
static const uint8_t SETUP_OTHER[RULES_ID_BYTES] = {8};
static rules_state setup_state;

static rules_setup_ask setup_open(ctest_t *test) {
    const rules_zone_set zone = {.std_offset_s = 0};
    const rules_cadence_set rhythm = {.lead_s = 3600u, .max_per_day = 2u, .channel = SETUP_CHANNEL, .pref_hour = 9u};
    rules_state_init(&setup_state);
    CHECK_EQ_U64(test, rules_apply_zone(&setup_state, &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(&setup_state, &rhythm), RULES_OK);
    return (rules_setup_ask){.event_id = SETUP_EVENT, .window_days = 14u, .late_limit_s = 7200u, .channel = SETUP_CHANNEL};
}

static bool setup_moves(ctest_t *test, void (*make)(rules_state *state, rules_setup_ask *ask)) {
    uint8_t before[RULES_SETUP_SUM_BYTES];
    uint8_t after[RULES_SETUP_SUM_BYTES];
    rules_setup_ask ask = setup_open(test);
    rules_setup_sum(&setup_state, &ask, before);
    make(&setup_state, &ask);
    rules_setup_sum(&setup_state, &ask, after);
    return memcmp(before, after, sizeof before) != 0;
}

static void setup_rhythm(rules_state *state, rules_cadence_set rhythm) { (void)rules_apply_cadence(state, &rhythm); }

static void setup_hour(rules_state *state, rules_setup_ask *ask) {
    setup_rhythm(state, (rules_cadence_set){.lead_s = 3600u, .max_per_day = 2u, .channel = ask->channel, .pref_hour = 10u});
}

static void setup_lead(rules_state *state, rules_setup_ask *ask) {
    setup_rhythm(state, (rules_cadence_set){.lead_s = 7200u, .max_per_day = 2u, .channel = ask->channel, .pref_hour = 9u});
}

static void setup_limit(rules_state *state, rules_setup_ask *ask) {
    setup_rhythm(state, (rules_cadence_set){.lead_s = 3600u, .max_per_day = 1u, .channel = ask->channel, .pref_hour = 9u});
}

static void setup_quiet(rules_state *state, rules_setup_ask *ask) {
    const rules_quiet_date_set date = {.local_day = SETUP_DAY};
    (void)ask;
    (void)rules_apply_quiet_date_add(state, &date);
}

static void setup_batch(rules_state *state, rules_setup_ask *ask) { (void)rules_apply_week_batch(state, ask->channel, 1u); }

static void setup_slot(rules_state *state, const uint8_t *event_id, uint8_t channel) {
    rules_slot_set slot = {.due_utc = ((int64_t)SETUP_DAY + 3) * 86400, .channel = channel};
    memcpy(slot.event_id, event_id, RULES_ID_BYTES);
    (void)rules_apply_slot_set(state, &slot);
}

static void setup_own_time(rules_state *state, rules_setup_ask *ask) { setup_slot(state, SETUP_EVENT, ask->channel); }

static void setup_window(rules_state *state, rules_setup_ask *ask) {
    (void)state;
    ask->window_days = 7u;
}

static void setup_late(rules_state *state, rules_setup_ask *ask) {
    (void)state;
    ask->late_limit_s = 3600u;
}

static void setup_other_event(rules_state *state, rules_setup_ask *ask) { setup_slot(state, SETUP_OTHER, ask->channel); }

static void setup_other_channel(rules_state *state, rules_setup_ask *ask) {
    (void)ask;
    setup_rhythm(state, (rules_cadence_set){.lead_s = 60u, .max_per_day = 1u, .channel = SETUP_CHANNEL + 1, .pref_hour = 20u});
    (void)rules_apply_week_batch(state, SETUP_CHANNEL + 1, 1u);
    setup_slot(state, SETUP_EVENT, SETUP_CHANNEL + 1);
}

static void t_every_rule_a_person_sets_moves_the_sum(ctest_t *test) {
    static const setup_change rows[] = {{"hour", setup_hour},     {"lead", setup_lead},   {"limit of a day", setup_limit},
                                        {"quiet day", setup_quiet}, {"batch", setup_batch}, {"own time", setup_own_time},
                                        {"window", setup_window}, {"late limit", setup_late}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK_EQ_STR(test, setup_moves(test, rows[index].make) ? rows[index].what : "holds", rows[index].what);
    }
}

static void t_what_another_event_or_channel_has_does_not(ctest_t *test) {
    CHECK(test, !setup_moves(test, setup_other_event));
    CHECK(test, !setup_moves(test, setup_other_channel));
}

static void setup_quiet_days(rules_state *state, const int32_t *days, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const rules_quiet_date_set date = {.local_day = days[index]};
        (void)rules_apply_quiet_date_add(state, &date);
    }
}

static void t_the_order_of_the_quiet_days_does_not_matter(ctest_t *test) {
    static const int32_t rising[] = {SETUP_DAY, SETUP_DAY + 1, SETUP_DAY + 2};
    static const int32_t mixed[] = {SETUP_DAY + 2, SETUP_DAY, SETUP_DAY + 1};
    uint8_t first[RULES_SETUP_SUM_BYTES];
    uint8_t second[RULES_SETUP_SUM_BYTES];
    rules_setup_ask ask = setup_open(test);
    setup_quiet_days(&setup_state, rising, 3u);
    rules_setup_sum(&setup_state, &ask, first);
    ask = setup_open(test);
    setup_quiet_days(&setup_state, mixed, 3u);
    rules_setup_sum(&setup_state, &ask, second);
    CHECK_EQ_MEM(test, first, sizeof first, second, sizeof second);
}

static void t_a_channel_that_cannot_be_has_no_sum(ctest_t *test) {
    static const uint8_t none[RULES_SETUP_SUM_BYTES] = {0};
    uint8_t sum[RULES_SETUP_SUM_BYTES];
    rules_setup_ask ask = setup_open(test);
    rules_setup_sum(&setup_state, &ask, sum);
    CHECK(test, memcmp(sum, none, sizeof sum) != 0);
    ask.channel = 0u;
    rules_setup_sum(&setup_state, &ask, sum);
    CHECK_EQ_MEM(test, sum, sizeof sum, none, sizeof none);
    ask.channel = RULES_CHANNELS_MAX + 1;
    rules_setup_sum(&setup_state, &ask, sum);
    CHECK_EQ_MEM(test, sum, sizeof sum, none, sizeof none);
}

CTEST_SUITE("rules_setup",
            {"every_rule_a_person_sets_moves_the_sum", t_every_rule_a_person_sets_moves_the_sum},
            {"what_another_event_or_channel_has_does_not", t_what_another_event_or_channel_has_does_not},
            {"the_order_of_the_quiet_days_does_not_matter", t_the_order_of_the_quiet_days_does_not_matter},
            {"a_channel_that_cannot_be_has_no_sum", t_a_channel_that_cannot_be_has_no_sum})
