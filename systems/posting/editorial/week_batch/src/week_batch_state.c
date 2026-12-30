#include <string.h>

#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

void week_batch_init(week_batch_state *state) {
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof *state);
}

void week_batch_note_unapplied(week_batch_state *state) {
    if (state != NULL && state->unapplied < UINT32_MAX) {
        state->unapplied += 1u;
    }
}

uint32_t week_batch_count(const week_batch_state *state) {
    if (state == NULL) {
        return 0u;
    }
    return state->count > WEEK_BATCH_CAP ? WEEK_BATCH_CAP : state->count;
}

uint32_t week_batch_unapplied(const week_batch_state *state) {
    return state == NULL ? 0u : state->unapplied;
}

static bool record_key_matches(const week_batch_record *record, uint8_t channel, int32_t week_day) {
    if (record->released == 0u) {
        return false;
    }
    return record->channel == channel && record->week_day == week_day;
}

static uint32_t find_record_slot(const week_batch_state *state, uint8_t channel, int32_t week_day) {
    uint32_t count = week_batch_count(state);
    if (state == NULL) {
        return WEEK_BATCH_NO_RECORD;
    }
    for (uint32_t index = 0u; index < count; index++) {
        if (record_key_matches(&state->records[index], channel, week_day)) {
            return index;
        }
    }
    return WEEK_BATCH_NO_RECORD;
}

const week_batch_record *week_batch_find_record(const week_batch_state *state, uint8_t channel, int32_t week_day) {
    uint32_t slot = find_record_slot(state, channel, week_day);
    if (slot == WEEK_BATCH_NO_RECORD) {
        return NULL;
    }
    return &state->records[slot];
}

bool week_batch_is_released(const week_batch_state *state, uint8_t channel, int32_t week_day) {
    return find_record_slot(state, channel, week_day) != WEEK_BATCH_NO_RECORD;
}

static bool released_values_valid(const editorial_week_batch_released *event) {
    if (event->channel < 1u || event->channel > EDITORIAL_CHANNELS_MAX) {
        return false;
    }
    if (event->week_day < 0 || event->week_day > EDITORIAL_RULE_DAY_MAX) {
        return false;
    }
    if (event->total < 1u || event->total > WEEK_BATCH_CAP || event->left_out > event->total) {
        return false;
    }
    static const uint8_t zeros[sizeof event->reserved] = {0u};
    return memcmp(event->reserved, zeros, sizeof zeros) == 0;
}

static bool released_event_valid(const ev_head *head, const editorial_week_batch_released *event) {
    if (head->len != sizeof *event || event == NULL) {
        return false;
    }
    return released_values_valid(event);
}

static bool store_released(week_batch_state *state, const editorial_week_batch_released *event) {
    uint32_t slot = find_record_slot(state, event->channel, event->week_day);
    week_batch_record record;
    memset(&record, 0, sizeof record);
    record.week_day = event->week_day;
    record.channel = event->channel;
    record.incomplete = event->left_out > 0u ? 1u : 0u;
    record.released = 1u;
    if (slot == WEEK_BATCH_NO_RECORD) {
        uint32_t count = week_batch_count(state);
        if (state->count >= WEEK_BATCH_CAP || count >= WEEK_BATCH_CAP) {
            return false;
        }
        slot = state->count;
        state->count = slot + 1u;
    }
    state->records[slot] = record;
    return true;
}

static bool apply_released(week_batch_state *state, const ev_head *head,
                           const editorial_week_batch_released *event) {
    if (state == NULL || head == NULL || event == NULL || !released_event_valid(head, event)) {
        return false;
    }
    return store_released(state, event);
}

void week_batch_state_on_released(void *raw_state, const ev_head *head,
                                  const editorial_week_batch_released *event) {
    week_batch_state *state = raw_state;
    if (!apply_released(state, head, event)) {
        week_batch_note_unapplied(state);
    }
}

static bool apply_wake(week_batch_state *state, const ev_head *head, const clock_wake *wake) {
    if (state == NULL || head == NULL || wake == NULL || head->len != sizeof *wake) {
        return false;
    }
    state->wake_s = clockwake_fold(state->wake_s, wake);
    return true;
}

void week_batch_state_on_clock_wake(void *raw_state, const ev_head *head, const clock_wake *event) {
    week_batch_state *state = raw_state;
    if (!apply_wake(state, head, event)) {
        week_batch_note_unapplied(state);
    }
}

static bool apply_tick(week_batch_state *state, const ev_head *head, const clock_tick *tick) {
    (void)tick;
    if (state == NULL || head == NULL || head->len != sizeof(clock_tick)) {
        return false;
    }
    state->wake_s = 0u;
    return true;
}

void week_batch_state_on_clock_tick(void *raw_state, const ev_head *head, const clock_tick *event) {
    week_batch_state *state = raw_state;
    if (!apply_tick(state, head, event)) {
        week_batch_note_unapplied(state);
    }
}

static bool fold_released_bytes(week_batch_state *state, const ev_head *head, const unsigned char *bytes) {
    editorial_week_batch_released event;
    if (head->len < sizeof event) return false;
    memcpy(&event, bytes, sizeof event);
    return apply_released(state, head, &event);
}

static bool fold_wake_bytes(week_batch_state *state, const ev_head *head, const unsigned char *bytes) {
    clock_wake wake;
    if (head->len < sizeof wake) return false;
    memcpy(&wake, bytes, sizeof wake);
    return apply_wake(state, head, &wake);
}

static bool fold_tick_bytes(week_batch_state *state, const ev_head *head, const unsigned char *bytes) {
    clock_tick tick;
    if (head->len < sizeof tick) return false;
    memcpy(&tick, bytes, sizeof tick);
    return apply_tick(state, head, &tick);
}

static bool fold_bytes(week_batch_state *state, const ev_head *head, const unsigned char *bytes) {
    if (head->kind == EDITORIAL_WEEK_BATCH_RELEASED) return fold_released_bytes(state, head, bytes);
    if (head->kind == EDITORIAL_CLOCK_WAKE) return fold_wake_bytes(state, head, bytes);
    if (head->kind == EDITORIAL_CLOCK_TICK) return fold_tick_bytes(state, head, bytes);
    return false;
}

bool week_batch_fold(week_batch_state *state, const ev_head *head, const void *payload) {
    const unsigned char *bytes = payload;
    bool handled;
    if (state == NULL || head == NULL || (head->len > 0u && payload == NULL)) return false;
    handled = fold_bytes(state, head, bytes);
    if (!handled) week_batch_note_unapplied(state);
    return handled;
}
