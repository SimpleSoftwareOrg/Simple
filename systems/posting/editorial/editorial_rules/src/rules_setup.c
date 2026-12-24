#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

typedef struct setup_facts {
    int32_t quiet_dates[RULES_QUIET_DATES_MAX];
    rules_cadence_set rhythm;
    int64_t own_time_utc;
    uint32_t window_days;
    uint32_t late_limit_s;
    uint8_t week_batch;
    uint8_t reserved[7];
} setup_facts;

static int64_t own_time(const rules_state *state, const rules_setup_ask *ask) {
    for (uint32_t index = 0; index < RULES_SCHEDULED_MAX; index++) {
        const rules_slot_record *slot = &state->scheduled[index];
        if (slot->used != 0 && slot->channel == ask->channel && memcmp(slot->event_id, ask->event_id, RULES_ID_BYTES) == 0) return slot->due_utc;
    }
    return 0;
}

static void order_dates(int32_t *dates, uint32_t count) {
    for (uint32_t index = 1; index < count; index++) {
        const int32_t date = dates[index];
        uint32_t place = index;
        for (; place > 0 && dates[place - 1u] > date; place--) dates[place] = dates[place - 1u];
        dates[place] = date;
    }
}

void rules_setup_sum(const rules_state *state, const rules_setup_ask *ask, uint8_t out[RULES_SETUP_SUM_BYTES]) {
    const uint32_t count = state->quiet_count > RULES_QUIET_DATES_MAX ? RULES_QUIET_DATES_MAX : state->quiet_count;
    uint8_t sum[SHA256_BYTES];
    setup_facts facts;
    memset(&facts, 0, sizeof facts);
    memset(out, 0, RULES_SETUP_SUM_BYTES);
    if (ask->channel < 1u || ask->channel > RULES_CHANNELS_MAX) return;
    memcpy(facts.quiet_dates, state->quiet_dates, count * sizeof facts.quiet_dates[0]);
    order_dates(facts.quiet_dates, count);
    facts.rhythm = state->channels[ask->channel - 1u];
    facts.own_time_utc = own_time(state, ask);
    facts.window_days = ask->window_days;
    facts.late_limit_s = ask->late_limit_s;
    facts.week_batch = state->week_batch[ask->channel - 1u];
    if (!sha256_of(&facts, sizeof facts, sum)) return;
    memcpy(out, sum, RULES_SETUP_SUM_BYTES);
    out[0] |= 1u;
}
