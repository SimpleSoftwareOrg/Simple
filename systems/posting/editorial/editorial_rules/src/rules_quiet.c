#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

static bool has_weekday(uint8_t days, uint32_t weekday) {
    return ((days >> weekday) & 1u) != 0;
}

void rules_note_weekdays(rules_state *state, uint8_t channel, uint8_t before, uint64_t log_pos) {
    const uint8_t now = state->channels[channel - 1u].quiet_weekdays;
    uint64_t *quiet_at = state->weekday_quiet_at[channel - 1u];
    for (uint32_t weekday = 0; weekday < RULES_WEEKDAYS; weekday++) {
        if (!has_weekday(now, weekday)) quiet_at[weekday] = 0;
        else if (!has_weekday(before, weekday)) quiet_at[weekday] = log_pos;
    }
}

void rules_note_date(rules_state *state, uint64_t log_pos) {
    state->date_quiet_at[state->quiet_count - 1u] = log_pos;
}

static uint64_t date_quiet_at(const rules_state *state, int32_t local_day) {
    for (uint32_t index = 0; index < state->quiet_count && index < RULES_QUIET_DATES_MAX; index++) {
        if (state->quiet_dates[index] == local_day) return state->date_quiet_at[index];
    }
    return 0;
}

uint64_t rules_quiet_at(const rules_state *state, uint8_t channel, int32_t local_day) {
    const rules_cadence_set *rhythm = rules_channel_of(state, channel);
    uint64_t by_date;
    uint64_t by_weekday;
    if (state == NULL || local_day < RULES_FIRST_DAY || local_day > RULES_LAST_DAY) return 0;
    by_date = date_quiet_at(state, local_day);
    by_weekday = rhythm == NULL ? 0 : state->weekday_quiet_at[channel - 1u][rules_weekday(local_day)];
    return by_date > by_weekday ? by_date : by_weekday;
}
