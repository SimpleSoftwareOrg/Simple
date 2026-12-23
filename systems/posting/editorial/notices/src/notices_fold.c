#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/notices/src/notices_internal.h"

void notices_init(notices_state *state) {
    if (state != NULL) memset(state, 0, sizeof *state);
}

static void note_unapplied(notices_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

bool notices_is_quiet(const editorial_notices_set *settings, uint32_t minute) {
    uint32_t from = settings->quiet_from_min;
    uint32_t until = settings->quiet_to_min;
    if (from <= until) return minute >= from && minute < until;
    return minute >= from || minute < until;
}

bool notices_times_valid(const editorial_notices_set *settings) {
    if (settings->daily_min >= EDITORIAL_NOTICES_DAY_MINUTES || settings->quiet_from_min >= EDITORIAL_NOTICES_DAY_MINUTES ||
        settings->quiet_to_min >= EDITORIAL_NOTICES_DAY_MINUTES) return false;
    return !notices_is_quiet(settings, settings->daily_min);
}

editorial_notices_set notices_settings(const notices_state *state) {
    if (state->has_settings != 0) return state->settings;
    return (editorial_notices_set){.daily_min = NOTICES_DAILY_DEFAULT_MIN, .quiet_from_min = NOTICES_QUIET_FROM_DEFAULT_MIN,
                                   .quiet_to_min = NOTICES_QUIET_TO_DEFAULT_MIN};
}

void notices_state_on_notices_set(notices_state *state, const ev_head *head, const editorial_notices_set *event) {
    if (head->len != sizeof *event || event->enabled > 1u || !notices_times_valid(event)) {
        note_unapplied(state);
        return;
    }
    notices_note_set(state, event);
    state->settings = *event;
    state->hold_us = 0;
    state->tries = 0u;
    state->has_settings = 1u;
}

static void note_kind(notices_state *state, int64_t time_us, const editorial_notice_wanted *event) {
    if (event->is_first != 0) {
        state->switched_on_at = event->number + 1u;
        return;
    }
    if (event->is_daily == 0) {
        if (state->today < UINT8_MAX) state->today++;
        return;
    }
    state->last_daily_us = time_us;
    state->last_daily_day = event->local_day;
}

void notices_state_on_notice_wanted(notices_state *state, const ev_head *head, const editorial_notice_wanted *event) {
    if (event->number != state->number + 1u) {
        note_unapplied(state);
        return;
    }
    notices_note_wanted(state, event);
    state->number = event->number;
    state->last_us = head->time_us;
    state->last_day = event->local_day;
    state->last_alerts = event->alerts;
    note_kind(state, head->time_us, event);
}

void notices_state_on_notices_told(notices_state *state, const ev_head *head, const editorial_notices_told *event,
                                   ev_bytes tail) {
    (void)head;
    if (event->number != state->number + 1u || event->count > EDITORIAL_NOTICES_ROWS_MAX ||
        tail.len != event->count * sizeof(editorial_notices_row)) {
        note_unapplied(state);
        return;
    }
    memset(state->told, 0, sizeof state->told);
    memcpy(state->told, tail.bytes, tail.len);
    state->told_count = event->count;
}

void notices_state_on_clock_tick(notices_state *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0u;
}

void notices_state_on_clock_wake(notices_state *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
