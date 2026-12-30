#include <string.h>

#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

enum { LAST_HOUR = 23, LAST_MINUTE = 59 };

void rules_state_init(rules_state *state) {
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof *state);
}

void rules_store_zone(rules_state *state, const rules_zone_set *zone) {
    state->zone = *zone;
    state->zone_set = 1u;
}

uint8_t rules_apply_zone(rules_state *state, const rules_zone_set *zone) {
    if (state == NULL || zone == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    if (!rules_zone_valid(zone)) {
        return RULES_REFUSE_BAD_RULE;
    }
    rules_store_zone(state, zone);
    return RULES_OK;
}

static bool cadence_valid(const rules_cadence_set *cadence) {
    if (cadence->channel < 1 || cadence->channel > RULES_CHANNELS_MAX) {
        return false;
    }
    if (cadence->pref_hour > LAST_HOUR || cadence->pref_minute > LAST_MINUTE) {
        return false;
    }
    if ((cadence->quiet_weekdays & ~RULES_WEEKDAYS_MASK) != 0) {
        return false;
    }
    if (cadence->forbid_prices > 1u || cadence->order_rank > RULES_CHANNELS_MAX) {
        return false;
    }
    return true;
}

uint8_t rules_apply_cadence(rules_state *state, const rules_cadence_set *cadence) {
    if (state == NULL || cadence == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    if (cadence->channel < 1 || cadence->channel > RULES_CHANNELS_MAX) {
        return RULES_REFUSE_BAD_CHANNEL;
    }
    if (!cadence_valid(cadence)) {
        return RULES_REFUSE_BAD_RULE;
    }
    state->channels[cadence->channel - 1u] = *cadence;
    return RULES_OK;
}

bool rules_quiet_date_find(const rules_state *state, int32_t local_day, uint32_t *out_index) {
    uint32_t count = state->quiet_count;
    if (count > RULES_QUIET_DATES_MAX) {
        count = RULES_QUIET_DATES_MAX;
    }
    for (uint32_t index = 0; index < count; index++) {
        if (state->quiet_dates[index] == local_day) {
            *out_index = index;
            return true;
        }
    }
    return false;
}

void rules_quiet_date_erase(rules_state *state, uint32_t found) {
    uint32_t last = state->quiet_count - 1u;
    state->quiet_dates[found] = state->quiet_dates[last];
    state->quiet_dates[last] = 0;
    state->date_quiet_at[found] = state->date_quiet_at[last];
    state->date_quiet_at[last] = 0;
    state->quiet_count = last;
}

uint8_t rules_apply_quiet_date_add(rules_state *state, const rules_quiet_date_set *date) {
    uint32_t found = 0;
    if (state == NULL || date == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    if (date->local_day < RULES_FIRST_DAY || date->local_day > RULES_LAST_DAY) {
        return RULES_REFUSE_BAD_DATE;
    }
    if (rules_quiet_date_find(state, date->local_day, &found)) {
        return RULES_REFUSE_DUPLICATE;
    }
    if (state->quiet_count >= RULES_QUIET_DATES_MAX) {
        return RULES_REFUSE_FULL;
    }
    state->quiet_dates[state->quiet_count] = date->local_day;
    state->quiet_count += 1u;
    return RULES_OK;
}

uint8_t rules_apply_quiet_date_remove(rules_state *state, const rules_quiet_date_set *date) {
    uint32_t found = 0;
    if (state == NULL || date == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    if (!rules_quiet_date_find(state, date->local_day, &found)) {
        return RULES_REFUSE_NOT_FOUND;
    }
    rules_quiet_date_erase(state, found);
    return RULES_OK;
}

static uint8_t term_check_input(const uint8_t *bytes, size_t length) {
    size_t bad_offset = 0;
    if (length == 0 || bytes == NULL) {
        return RULES_REFUSE_BAD_TERM;
    }
    if (length > RULES_TERM_BYTES_MAX) {
        return RULES_REFUSE_TERM_TOO_LONG;
    }
    for (size_t index = 0; index < length; index++) {
        if (bytes[index] == 0) {
            return RULES_REFUSE_BAD_TERM;
        }
    }
    if (!text_rules_utf8_validate((text_rules_span){bytes, length}, &bad_offset)) {
        return RULES_REFUSE_INVALID_UTF8;
    }
    return RULES_OK;
}

static bool find_term_slot(const rules_state *state, rules_span term, uint32_t *out_index) {
    text_rules_span wanted = {term.bytes, term.length};
    for (uint32_t index = 0; index < RULES_TERMS_MAX; index++) {
        const rules_term_entry *entry = &state->terms[index];
        text_rules_span stored = {entry->bytes, entry->length};
        if (entry->used == 1u && entry->length <= RULES_TERM_BYTES_MAX && text_rules_terms_equal(stored, wanted)) {
            *out_index = index;
            return true;
        }
    }
    return false;
}

static bool find_free_term_slot(const rules_state *state, uint32_t *out_index) {
    for (uint32_t index = 0; index < RULES_TERMS_MAX; index++) {
        if (state->terms[index].used == 0u) {
            *out_index = index;
            return true;
        }
    }
    return false;
}

void rules_store_term_at(rules_state *state, uint32_t slot, rules_span term) {
    memset(&state->terms[slot], 0, sizeof state->terms[slot]);
    memcpy(state->terms[slot].bytes, term.bytes, term.length);
    state->terms[slot].length = rules_size_to_u8(term.length);
    state->terms[slot].used = 1u;
    state->term_count += 1u;
}

uint8_t rules_term_add_check(const rules_state *state, rules_span term, uint32_t *out_slot) {
    uint8_t problem = 0;
    if (state == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    problem = term_check_input(term.bytes, term.length);
    if (problem != RULES_OK) {
        return problem;
    }
    if (find_term_slot(state, term, out_slot)) {
        return RULES_REFUSE_DUPLICATE;
    }
    if (state->term_count >= RULES_TERMS_MAX || !find_free_term_slot(state, out_slot)) {
        return RULES_REFUSE_FULL;
    }
    return RULES_OK;
}

uint8_t rules_apply_term_add(rules_state *state, const uint8_t *bytes, size_t length) {
    uint32_t slot = 0;
    rules_span term = {.bytes = bytes, .length = length};
    uint8_t problem = rules_term_add_check(state, term, &slot);
    if (problem != RULES_OK) {
        return problem;
    }
    rules_store_term_at(state, slot, term);
    return RULES_OK;
}

void rules_clear_term_at(rules_state *state, uint32_t slot) {
    memset(&state->terms[slot], 0, sizeof state->terms[slot]);
    if (state->term_count > 0) {
        state->term_count -= 1u;
    }
}

uint8_t rules_term_remove_check(const rules_state *state, rules_span term, uint32_t *out_slot) {
    uint8_t problem = 0;
    if (state == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    problem = term_check_input(term.bytes, term.length);
    if (problem != RULES_OK) {
        return problem;
    }
    if (!find_term_slot(state, term, out_slot)) {
        return RULES_REFUSE_NOT_FOUND;
    }
    return RULES_OK;
}

uint8_t rules_apply_term_remove(rules_state *state, const uint8_t *bytes, size_t length) {
    uint32_t slot = 0;
    rules_span term = {.bytes = bytes, .length = length};
    uint8_t problem = rules_term_remove_check(state, term, &slot);
    if (problem != RULES_OK) {
        return problem;
    }
    rules_clear_term_at(state, slot);
    return RULES_OK;
}

static bool find_scheduled_slot(const rules_state *state, const uint8_t event_id[RULES_ID_BYTES], uint8_t channel,
                                uint32_t *out_index) {
    for (uint32_t index = 0; index < RULES_SCHEDULED_MAX; index++) {
        const rules_slot_record *rec = &state->scheduled[index];
        if (rec->used == 1u && rec->channel == channel && memcmp(rec->event_id, event_id, RULES_ID_BYTES) == 0) {
            *out_index = index;
            return true;
        }
    }
    return false;
}

static bool find_free_scheduled_slot(const rules_state *state, uint32_t *out_index) {
    for (uint32_t index = 0; index < RULES_SCHEDULED_MAX; index++) {
        if (state->scheduled[index].used == 0u) {
            *out_index = index;
            return true;
        }
    }
    return false;
}

static uint8_t check_slot_input(const rules_state *state, const rules_slot_set *slot) {
    if (state == NULL || slot == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    if (state->zone_set != 1u || !rules_zone_valid(&state->zone)) {
        return RULES_REFUSE_NO_ZONE;
    }
    if (slot->channel < 1 || slot->channel > RULES_CHANNELS_MAX) {
        return RULES_REFUSE_BAD_CHANNEL;
    }
    return rules_all_zero(slot->reserved, sizeof slot->reserved) ? RULES_OK : RULES_REFUSE_BAD_RULE;
}

uint8_t rules_slot_set_check(const rules_state *state, const rules_slot_set *slot, uint32_t *out_index, bool *out_exists) {
    uint8_t problem = check_slot_input(state, slot);
    if (problem != RULES_OK) {
        return problem;
    }
    *out_exists = find_scheduled_slot(state, slot->event_id, slot->channel, out_index);
    if (!*out_exists && (state->scheduled_count >= RULES_SCHEDULED_MAX || !find_free_scheduled_slot(state, out_index))) {
        return RULES_REFUSE_FULL;
    }
    return RULES_OK;
}

void rules_store_slot_at(rules_state *state, uint32_t index, bool exists, const rules_slot_set *slot) {
    memcpy(state->scheduled[index].event_id, slot->event_id, RULES_ID_BYTES);
    state->scheduled[index].due_utc = slot->due_utc;
    state->scheduled[index].local_day = rules_local_day(&state->zone, slot->due_utc);
    state->scheduled[index].channel = slot->channel;
    state->scheduled[index].used = 1u;
    state->scheduled_count += exists ? 0u : 1u;
}

uint8_t rules_apply_slot_set(rules_state *state, const rules_slot_set *slot) {
    uint32_t index = 0;
    bool exists = false;
    uint8_t problem = rules_slot_set_check(state, slot, &index, &exists);
    if (problem != RULES_OK) {
        return problem;
    }
    rules_store_slot_at(state, index, exists, slot);
    return RULES_OK;
}

void rules_free_slot(rules_state *state, const uint8_t event_id[RULES_ID_BYTES], uint8_t channel) {
    uint32_t index = 0;
    if (!find_scheduled_slot(state, event_id, channel, &index)) return;
    memset(&state->scheduled[index], 0, sizeof state->scheduled[index]);
    if (state->scheduled_count > 0) state->scheduled_count -= 1u;
}

uint8_t rules_apply_slot_remove(rules_state *state, const uint8_t event_id[RULES_ID_BYTES], uint8_t channel) {
    uint32_t index = 0;
    if (state == NULL || event_id == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    if (channel < 1 || channel > RULES_CHANNELS_MAX) {
        return RULES_REFUSE_BAD_CHANNEL;
    }
    if (!find_scheduled_slot(state, event_id, channel, &index)) {
        return RULES_REFUSE_NOT_FOUND;
    }
    rules_free_slot(state, event_id, channel);
    return RULES_OK;
}

uint8_t rules_week_batch_check(const rules_state *state, uint8_t channel, uint8_t enabled) {
    if (state == NULL) {
        return RULES_REFUSE_BAD_INPUT;
    }
    if (channel < 1 || channel > RULES_CHANNELS_MAX) {
        return RULES_REFUSE_BAD_CHANNEL;
    }
    if (enabled > 1u) {
        return RULES_REFUSE_BAD_RULE;
    }
    if (enabled == 1u && (state->zone_set != 1u || !rules_zone_valid(&state->zone))) {
        return RULES_REFUSE_NO_ZONE;
    }
    return RULES_OK;
}

void rules_store_week_batch(rules_state *state, uint8_t channel, uint8_t enabled) {
    state->week_batch[channel - 1u] = enabled;
}

uint8_t rules_apply_week_batch(rules_state *state, uint8_t channel, uint8_t enabled) {
    uint8_t problem = rules_week_batch_check(state, channel, enabled);
    if (problem != RULES_OK) {
        return problem;
    }
    rules_store_week_batch(state, channel, enabled);
    return RULES_OK;
}

bool rules_week_batch_enabled(const rules_state *state, uint8_t channel) {
    if (state == NULL || channel < 1 || channel > RULES_CHANNELS_MAX) {
        return false;
    }
    return state->week_batch[channel - 1u] != 0;
}

bool rules_week_day(const rules_state *state, int64_t utc, int32_t *out_week_day) {
    int32_t local_day = 0;
    uint8_t weekday = 0;
    if (state == NULL || out_week_day == NULL || state->zone_set != 1u || !rules_zone_valid(&state->zone)) {
        return false;
    }
    local_day = rules_local_day(&state->zone, utc);
    weekday = rules_weekday(local_day);
    if (local_day < (int32_t)weekday) {
        return false;
    }
    *out_week_day = local_day - (int32_t)weekday;
    return true;
}

uint32_t rules_channel_lead_s(const rules_state *state, uint8_t channel) {
    const rules_cadence_set *cadence = rules_channel_of(state, channel);
    return cadence != NULL ? cadence->lead_s : 0u;
}

const rules_cadence_set *rules_channel_of(const rules_state *state, uint8_t channel) {
    const rules_cadence_set *entry = NULL;
    if (state == NULL || channel < 1 || channel > RULES_CHANNELS_MAX) {
        return NULL;
    }
    entry = &state->channels[channel - 1u];
    return entry->channel == channel ? entry : NULL;
}

bool rules_quiet_date_has(const rules_state *state, int32_t local_day) {
    uint32_t found = 0;
    if (state == NULL) {
        return false;
    }
    return rules_quiet_date_find(state, local_day, &found);
}

uint32_t rules_day_post_count(const rules_state *state, uint8_t channel, int32_t local_day) {
    uint32_t count = 0;
    if (state == NULL || channel < 1 || channel > RULES_CHANNELS_MAX) {
        return 0;
    }
    for (uint32_t index = 0; index < RULES_SCHEDULED_MAX; index++) {
        const rules_slot_record *rec = &state->scheduled[index];
        if (rec->used == 1u && rec->channel == channel && rec->local_day == local_day) {
            count += 1u;
        }
    }
    return count;
}

uint8_t rules_post_reject_reason(uint8_t reason) {
    if (reason == RULES_REFUSE_QUIET_DAY) {
        return EDITORIAL_POST_REJECT_QUIET_DAY;
    }
    if (reason == RULES_REFUSE_RESTRICTED_TERM) {
        return EDITORIAL_POST_REJECT_RESTRICTED_TERM;
    }
    if (reason == RULES_REFUSE_CADENCE_LIMIT) {
        return EDITORIAL_POST_REJECT_CADENCE_LIMIT;
    }
    return 0;
}
