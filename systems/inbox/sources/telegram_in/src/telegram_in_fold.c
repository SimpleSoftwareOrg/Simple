#include <string.h>

#include "systems/inbox/sources/telegram_in/src/telegram_in_internal.h"

bool telegram_in_all_zero(const uint8_t *bytes, size_t count) {
    if (bytes == NULL) return true;
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

uint32_t telegram_in_effective_period(const telegram_in_poll *poll) {
    if (poll == NULL) return TELEGRAM_IN_DEFAULT_PERIOD_S;
    if (poll->period_s < SOURCES_PERIOD_MIN_S || poll->period_s > SOURCES_PERIOD_MAX_S) {
        return TELEGRAM_IN_DEFAULT_PERIOD_S;
    }
    return poll->period_s;
}

uint8_t telegram_in_effective_limit(const telegram_in_poll *poll) {
    if (poll == NULL) return TELEGRAM_IN_DEFAULT_LIMIT;
    if (poll->limit < SOURCES_LIMIT_MIN || poll->limit > SOURCES_LIMIT_MAX) {
        return TELEGRAM_IN_DEFAULT_LIMIT;
    }
    return poll->limit;
}

uint8_t telegram_in_effective_timeout(const telegram_in_poll *poll) {
    uint16_t raw;
    uint8_t out = 0;
    if (poll == NULL || poll->timeout_s > SOURCES_TIMEOUT_MAX_S) return TELEGRAM_IN_DEFAULT_TIMEOUT_S;
    raw = poll->timeout_s;
    memcpy(&out, &raw, sizeof out);
    return out;
}

uint32_t telegram_in_next_call(uint32_t current_call) {
    return current_call == UINT32_MAX ? 1U : current_call + 1U;
}

uint32_t telegram_in_clamp_retry(uint32_t retry_s, uint32_t fallback_s) {
    uint32_t chosen = retry_s == 0 ? fallback_s : retry_s;
    if (chosen == 0) chosen = TELEGRAM_IN_RETRY_FALLBACK_S;
    return chosen > SOURCES_RETRY_AFTER_MAX_S ? (uint32_t)SOURCES_RETRY_AFTER_MAX_S : chosen;
}

static uint32_t find_allow_slot(const telegram_in_poll *poll, const uint8_t chat_hash[SOURCES_HASH_BYTES]) {
    uint32_t bound = poll->allow_count <= SOURCES_ALLOW_CAP ? poll->allow_count : (uint32_t)SOURCES_ALLOW_CAP;
    for (uint32_t index = 0; index < bound; index++) {
        if (memcmp(poll->allow[index], chat_hash, SOURCES_HASH_BYTES) == 0) return index;
    }
    return SOURCES_ALLOW_CAP;
}

void telegram_in_poll_on_outcall_want(void *state, const ev_head *head, const outcall_want *event) {
    telegram_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->service != SOURCES_SERVICE_TELEGRAM) return;
    poll->in_flight = 1;
    poll->call = event->call;
    poll->left_s = telegram_in_effective_period(poll);
}

void telegram_in_poll_on_outcall_go(void *state, const ev_head *head, const outcall_go *event) {
    telegram_in_poll *poll = state;
    if (poll == NULL || head == NULL || event == NULL) return;
    if (event->service != SOURCES_SERVICE_TELEGRAM) return;
    poll->in_flight = 1;
    poll->go_seq = head->seq;
    poll->go_active = 1;
}

void telegram_in_poll_on_outcall_result(void *state, const ev_head *head, const outcall_result *event) {
    telegram_in_poll *poll = state;
    telegram_in_done_arg done_arg;
    (void)head;
    if (poll == NULL || event == NULL) return;
    if (poll->go_active == 0 || event->go_seq != poll->go_seq) return;
    memcpy(&done_arg, event->done_arg, sizeof done_arg);
    poll->last_updates = done_arg.updates;
    poll->last_accepted = done_arg.accepted;
    poll->last_dropped = done_arg.dropped;
    poll->last_no_text = done_arg.no_text;
    if (event->outcome == OUTCALL_OUTCOME_LIMITED) {
        poll->left_s = telegram_in_clamp_retry(event->retry_after_s, telegram_in_effective_period(poll));
    }
}

void telegram_in_poll_on_offset_advanced(void *state, const ev_head *head, const sources_offset_advanced *event) {
    telegram_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->offset < 0) return;
    if (poll->next_offset < 0 || event->offset > poll->next_offset) {
        poll->next_offset = event->offset;
    }
}

void telegram_in_poll_on_chat_added(void *state, const ev_head *head, const sources_chat_change *event) {
    telegram_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->channel != SOURCES_CHANNEL_TELEGRAM) return;
    if (telegram_in_all_zero(event->chat_hash, SOURCES_HASH_BYTES)) return;
    if (poll->allow_count > SOURCES_ALLOW_CAP) poll->allow_count = SOURCES_ALLOW_CAP;
    if (find_allow_slot(poll, event->chat_hash) < SOURCES_ALLOW_CAP) return;
    if (poll->allow_count >= SOURCES_ALLOW_CAP) return;
    memcpy(poll->allow[poll->allow_count], event->chat_hash, SOURCES_HASH_BYTES);
    poll->allow_count += 1U;
}

void telegram_in_poll_on_chat_removed(void *state, const ev_head *head, const sources_chat_change *event) {
    telegram_in_poll *poll = state;
    uint32_t slot;
    uint32_t last;
    (void)head;
    if (poll == NULL || event == NULL || event->channel != SOURCES_CHANNEL_TELEGRAM) return;
    if (poll->allow_count > SOURCES_ALLOW_CAP) poll->allow_count = SOURCES_ALLOW_CAP;
    slot = find_allow_slot(poll, event->chat_hash);
    if (slot >= poll->allow_count) return;
    last = poll->allow_count - 1U;
    if (slot != last) memcpy(poll->allow[slot], poll->allow[last], SOURCES_HASH_BYTES);
    memset(poll->allow[last], 0, SOURCES_HASH_BYTES);
    poll->allow_count = last;
}

void telegram_in_poll_on_settings_set(void *state, const ev_head *head, const sources_settings_set *event) {
    telegram_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->channel != SOURCES_CHANNEL_TELEGRAM) return;
    if (event->period_s < SOURCES_PERIOD_MIN_S || event->period_s > SOURCES_PERIOD_MAX_S) return;
    if (event->timeout_s > SOURCES_TIMEOUT_MAX_S) return;
    if (event->limit < SOURCES_LIMIT_MIN || event->limit > SOURCES_LIMIT_MAX) return;
    poll->period_s = event->period_s;
    poll->timeout_s = event->timeout_s;
    poll->limit = event->limit;
    if (poll->left_s > event->period_s) poll->left_s = event->period_s;
}

void telegram_in_poll_on_enabled_set(void *state, const ev_head *head, const sources_source_enabled_set *event) {
    telegram_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->channel != SOURCES_CHANNEL_TELEGRAM) return;
    if (event->enabled > 1U || !telegram_in_all_zero(event->reserved, sizeof event->reserved)) return;
    poll->disabled = event->enabled == 0U ? 1U : 0U;
}

void telegram_in_poll_on_stopped(void *state, const ev_head *head, const sources_stopped *event) {
    telegram_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->channel != SOURCES_CHANNEL_TELEGRAM) return;
    if (event->reason != SOURCES_STOP_CONFLICT && event->reason != SOURCES_STOP_UNAUTHORIZED) return;
    if (poll->stopped_reason == SOURCES_STOP_NONE) poll->stopped_reason = event->reason;
    poll->in_flight = 0;
    poll->go_active = 0;
    poll->go_seq = 0;
    poll->wake_s = TELEGRAM_IN_DEFAULT_WAKE_S;
}

void telegram_in_poll_on_clock_tick(void *state, const ev_head *head, const clock_tick *event) {
    telegram_in_poll *poll = state;
    uint32_t delta = 0;
    (void)head;
    if (poll == NULL || event == NULL) return;
    if (poll->tick_seen == 0) {
        poll->tick_seen = 1;
        poll->last_tick_s = event->at_s;
        poll->left_s = 0;
        return;
    }
    if (event->at_s >= poll->last_tick_s) delta = event->at_s - poll->last_tick_s;
    poll->last_tick_s = event->at_s;
    poll->left_s = delta >= poll->left_s ? 0U : poll->left_s - delta;
}

void telegram_in_poll_on_clock_wake(void *state, const ev_head *head, const clock_wake *event) {
    telegram_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL) return;
    poll->wake_s = event->after_s;
}

void telegram_in_poll_on_outcall_done(void *state, const ev_head *head, const outcall_done *event) {
    telegram_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL) return;
    if (event->service != SOURCES_SERVICE_TELEGRAM) return;
    poll->in_flight = 0;
    poll->go_active = 0;
    poll->go_seq = 0;
    if (event->outcome == OUTCALL_OUTCOME_LIMITED) {
        poll->left_s = telegram_in_clamp_retry(event->retry_after_s, telegram_in_effective_period(poll));
    } else {
        poll->left_s = telegram_in_effective_period(poll);
    }
}

int64_t telegram_in_offset(const telegram_in_poll *poll) {
    if (poll == NULL || poll->next_offset < 0) return 0;
    return poll->next_offset;
}

uint32_t telegram_in_allow_count(const telegram_in_poll *poll) {
    if (poll == NULL) return 0;
    return poll->allow_count <= SOURCES_ALLOW_CAP ? poll->allow_count : (uint32_t)SOURCES_ALLOW_CAP;
}

bool telegram_in_chat_allowed(const telegram_in_poll *poll, const uint8_t chat_hash[SOURCES_HASH_BYTES]) {
    if (poll == NULL || chat_hash == NULL || telegram_in_all_zero(chat_hash, SOURCES_HASH_BYTES)) return false;
    return find_allow_slot(poll, chat_hash) < SOURCES_ALLOW_CAP;
}

telegram_in_counts telegram_in_last_counts(const telegram_in_poll *poll) {
    telegram_in_counts empty = {0, 0, 0, 0};
    if (poll == NULL) return empty;
    return (telegram_in_counts){.updates = poll->last_updates, .accepted = poll->last_accepted,
                                .dropped = poll->last_dropped, .no_text = poll->last_no_text};
}

bool telegram_in_stopped(const telegram_in_poll *poll, uint8_t *out_reason) {
    uint8_t reason = SOURCES_STOP_NONE;
    if (poll != NULL && (poll->stopped_reason == SOURCES_STOP_CONFLICT ||
                         poll->stopped_reason == SOURCES_STOP_UNAUTHORIZED)) {
        reason = poll->stopped_reason;
    }
    if (out_reason != NULL) *out_reason = reason;
    return reason != SOURCES_STOP_NONE;
}

bool telegram_in_in_flight(const telegram_in_poll *poll) {
    return poll != NULL && poll->in_flight != 0;
}

bool telegram_in_poll_settings(const telegram_in_poll *poll, sources_settings_set *out_settings) {
    if (poll == NULL || out_settings == NULL) return false;
    out_settings->period_s = telegram_in_effective_period(poll);
    out_settings->timeout_s = telegram_in_effective_timeout(poll);
    out_settings->limit = telegram_in_effective_limit(poll);
    out_settings->channel = SOURCES_CHANNEL_TELEGRAM;
    return true;
}
