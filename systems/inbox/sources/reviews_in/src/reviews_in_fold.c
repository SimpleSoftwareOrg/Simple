#include <string.h>

#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

bool reviews_in_all_zero(const uint8_t *bytes, size_t count) {
    if (bytes == NULL) return true;
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

uint32_t reviews_in_effective_period(const reviews_in_poll *poll) {
    if (poll == NULL) return REVIEWS_IN_DEFAULT_PERIOD_S;
    if (poll->period_s < SOURCES_REVIEWS_PERIOD_MIN_S || poll->period_s > SOURCES_REVIEWS_PERIOD_MAX_S) {
        return REVIEWS_IN_DEFAULT_PERIOD_S;
    }
    return poll->period_s;
}

uint16_t reviews_in_effective_cold_days(const reviews_in_poll *poll) {
    if (poll == NULL) return REVIEWS_IN_DEFAULT_COLD_DAYS;
    if (poll->cold_start_days > SOURCES_REVIEWS_COLD_MAX_DAYS) return REVIEWS_IN_DEFAULT_COLD_DAYS;
    if (poll->period_s == 0 && poll->cold_start_days == 0) return REVIEWS_IN_DEFAULT_COLD_DAYS;
    return poll->cold_start_days;
}

uint32_t reviews_in_next_call(uint32_t current_call) {
    return current_call == UINT32_MAX ? 1U : current_call + 1U;
}

uint32_t reviews_in_clamp_retry(uint32_t retry_s, uint32_t fallback_s) {
    uint32_t chosen = retry_s == 0 ? fallback_s : retry_s;
    if (chosen == 0) chosen = REVIEWS_IN_RETRY_FALLBACK_S;
    return chosen > SOURCES_RETRY_AFTER_MAX_S ? (uint32_t)SOURCES_RETRY_AFTER_MAX_S : chosen;
}

static void reset_poll_counts(reviews_in_poll *poll) {
    poll->poll_reviews = 0;
    poll->poll_accepted = 0;
    poll->poll_dropped = 0;
    poll->poll_no_text = 0;
    poll->refreshed = 0;
    poll->refresh_pending = 0;
    poll->retry_after_refresh = 0;
}

static void begin_poll_from_want(reviews_in_poll *poll, uint32_t call) {
    poll->poll_active = 1;
    poll->call = call;
    poll->page_index = 1;
    poll->page_token_bytes = 0;
    poll->has_pending_newest = 0;
    poll->poll_base_set = poll->has_mark;
    poll->poll_base_utc = poll->mark_utc;
    poll->poll_base_nanos = poll->mark_nanos;
    poll->left_s = reviews_in_effective_period(poll);
    reset_poll_counts(poll);
}

static void close_poll_state(reviews_in_poll *poll, const outcall_result *event) {
    reviews_in_done_arg done_arg;
    memcpy(&done_arg, event->done_arg, sizeof done_arg);
    poll->poll_active = 0;
    poll->page_index = 0;
    poll->page_token_bytes = 0;
    poll->refresh_pending = 0;
    poll->retry_after_refresh = 0;
    poll->last_reviews = done_arg.reviews;
    poll->last_accepted = done_arg.accepted;
    poll->last_dropped = done_arg.dropped;
    poll->last_no_text = done_arg.no_text;
    if (event->outcome == OUTCALL_OUTCOME_LIMITED) {
        poll->left_s = reviews_in_clamp_retry(event->retry_after_s, reviews_in_effective_period(poll));
    }
}

void reviews_in_poll_on_settings(void *state, const ev_head *head, const sources_reviews_settings *event) {
    reviews_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->channel != SOURCES_CHANNEL_REVIEWS) return;
    if (event->period_s < SOURCES_REVIEWS_PERIOD_MIN_S || event->period_s > SOURCES_REVIEWS_PERIOD_MAX_S) return;
    if (event->cold_start_days > SOURCES_REVIEWS_COLD_MAX_DAYS) return;
    poll->period_s = event->period_s;
    poll->cold_start_days = event->cold_start_days;
    if (poll->left_s > event->period_s) poll->left_s = event->period_s;
}

void reviews_in_poll_on_enabled_set(void *state, const ev_head *head, const sources_source_enabled_set *event) {
    reviews_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->channel != SOURCES_CHANNEL_REVIEWS) return;
    if (event->enabled > 1U || !reviews_in_all_zero(event->reserved, sizeof event->reserved)) return;
    if (event->enabled == 0U) {
        poll->tick_seen |= REVIEWS_IN_SWITCHED_OFF;
        return;
    }
    poll->tick_seen &= REVIEWS_IN_SWITCHED_ON_MASK;
    if (poll->stopped_reason == SOURCES_STOP_NONE) return;
    poll->stopped_reason = SOURCES_STOP_NONE;
    poll->left_s = 0;
}

void reviews_in_poll_on_stopped(void *state, const ev_head *head, const sources_reviews_stopped *event) {
    reviews_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->channel != SOURCES_CHANNEL_REVIEWS) return;
    if (event->reason < SOURCES_STOP_CONFLICT || event->reason > SOURCES_REVIEWS_STOP_NOT_FOUND) return;
    if (poll->stopped_reason == SOURCES_STOP_NONE) poll->stopped_reason = event->reason;
    poll->in_flight = 0;
    poll->poll_active = 0;
    poll->go_active = 0;
    poll->go_seq = 0;
    poll->refresh_pending = 0;
    poll->retry_after_refresh = 0;
    poll->wake_s = 0;
}

void reviews_in_poll_on_summary(void *state, const ev_head *head, const sources_reviews_summary *event) {
    reviews_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->channel != SOURCES_CHANNEL_REVIEWS) return;
    if (event->has_rating != 0 && event->average_milli <= SOURCES_REVIEWS_RATING_MILLI_MAX) {
        poll->average_milli = event->average_milli;
        poll->has_rating = 1;
    }
    if (event->has_total != 0) {
        poll->total_count = event->total_count;
        poll->has_total = 1;
    }
}

static void copy_page_counts(reviews_in_poll *poll, const sources_reviews_page *event) {
    poll->poll_reviews = event->reviews_so_far;
    poll->poll_accepted = event->accepted_so_far;
    poll->poll_dropped = event->dropped_so_far;
    poll->poll_no_text = event->no_text_so_far;
    if (event->has_newest != 0 && event->newest_nanos <= SOURCES_REVIEWS_NANOS_MAX) {
        poll->pending_newest_utc = event->newest_utc;
        poll->pending_newest_nanos = event->newest_nanos;
        poll->has_pending_newest = 1;
    }
}

static bool page_event_valid(const sources_reviews_page *event, uint32_t tail_len) {
    if (event->channel != SOURCES_CHANNEL_REVIEWS) return false;
    if (event->page_index < 1 || event->page_index > SOURCES_REVIEWS_PAGES_MAX) return false;
    return event->token_bytes <= SOURCES_REVIEWS_TOKEN_BYTES_MAX && event->token_bytes <= tail_len;
}

void reviews_in_poll_on_page(void *state, const ev_head *head, const sources_reviews_page *event, ev_bytes tail) {
    reviews_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || !page_event_valid(event, tail.len)) return;
    memset(poll->page_token, 0, sizeof poll->page_token);
    if (event->token_bytes > 0 && tail.bytes != NULL) memcpy(poll->page_token, tail.bytes, event->token_bytes);
    poll->page_token_bytes = event->token_bytes;
    poll->page_index = event->page_index;
    copy_page_counts(poll, event);
}

static bool target_number_ok(const uint8_t *digits, uint8_t bytes) {
    char number[SOURCES_REVIEWS_TARGET_MAX_BYTES];
    if (bytes > sizeof number) return false;
    memcpy(number, digits, bytes);
    return reviews_shared_number_ok((core_str_t){number, bytes});
}

void reviews_in_poll_on_target(void *state, const ev_head *head, const sources_reviews_target *event) {
    reviews_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL) return;
    if (!target_number_ok(event->account, event->account_bytes)) return;
    if (!target_number_ok(event->location, event->location_bytes)) return;
    if (!reviews_in_all_zero(event->reserved, sizeof event->reserved)) return;
    memset(poll->account, 0, sizeof poll->account);
    memset(poll->location, 0, sizeof poll->location);
    memcpy(poll->account, event->account, event->account_bytes);
    memcpy(poll->location, event->location, event->location_bytes);
    poll->account_bytes = event->account_bytes;
    poll->location_bytes = event->location_bytes;
    poll->has_target = 1U;
}

void reviews_in_poll_on_mark(void *state, const ev_head *head, const sources_reviews_mark *event) {
    reviews_in_poll *poll = state;
    reviews_answer_stamp incoming;
    reviews_answer_stamp current;
    (void)head;
    if (poll == NULL || event == NULL || event->channel != SOURCES_CHANNEL_REVIEWS) return;
    if (event->mark_utc < 0 || event->mark_nanos > SOURCES_REVIEWS_NANOS_MAX) return;
    incoming = (reviews_answer_stamp){.utc = event->mark_utc, .nanos = event->mark_nanos};
    current = (reviews_answer_stamp){.utc = poll->mark_utc, .nanos = poll->mark_nanos};
    if (poll->has_mark == 0 || reviews_answer_stamp_cmp(&incoming, &current) > 0) {
        poll->mark_utc = event->mark_utc;
        poll->mark_nanos = event->mark_nanos;
        poll->has_mark = 1;
    }
}

void reviews_in_poll_on_clock_tick(void *state, const ev_head *head, const clock_tick *event) {
    reviews_in_poll *poll = state;
    uint32_t delta = 0;
    (void)head;
    if (poll == NULL || event == NULL) return;
    if ((poll->tick_seen & REVIEWS_IN_TICK_SEEN) == 0U) {
        poll->tick_seen |= REVIEWS_IN_TICK_SEEN;
        poll->last_tick_s = event->at_s;
        poll->left_s = 0;
        return;
    }
    if (event->at_s >= poll->last_tick_s) delta = event->at_s - poll->last_tick_s;
    poll->last_tick_s = event->at_s;
    poll->left_s = delta >= poll->left_s ? 0U : poll->left_s - delta;
}

void reviews_in_poll_on_clock_wake(void *state, const ev_head *head, const clock_wake *event) {
    reviews_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL) return;
    poll->wake_s = event->after_s;
}

void reviews_in_poll_on_outcall_want(void *state, const ev_head *head, const outcall_want *event) {
    reviews_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->service != SOURCES_SERVICE_REVIEWS) return;
    if (event->operation == SOURCES_OP_LIST_REVIEWS && poll->poll_active == 0) {
        begin_poll_from_want(poll, event->call);
    }
    poll->in_flight = 1;
    if (event->operation == SOURCES_OP_REFRESH_TOKEN) {
        poll->refresh_pending = 1;
        poll->refreshed = 1;
        poll->retry_after_refresh = 1;
    }
}

void reviews_in_poll_on_outcall_go(void *state, const ev_head *head, const outcall_go *event) {
    reviews_in_poll *poll = state;
    if (poll == NULL || head == NULL || event == NULL) return;
    if (event->service != SOURCES_SERVICE_REVIEWS) return;
    poll->in_flight = 1;
    poll->go_seq = head->seq;
    poll->go_active = 1;
    poll->refresh_pending = event->operation == SOURCES_OP_REFRESH_TOKEN ? 1U : 0U;
    if (event->operation == SOURCES_OP_LIST_REVIEWS) poll->retry_after_refresh = 0;
}

void reviews_in_poll_on_outcall_result(void *state, const ev_head *head, const outcall_result *event) {
    reviews_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL) return;
    if (poll->go_active == 0 || event->go_seq != poll->go_seq) return;
    if (event->commands != 0) return;
    close_poll_state(poll, event);
}

void reviews_in_poll_on_outcall_done(void *state, const ev_head *head, const outcall_done *event) {
    reviews_in_poll *poll = state;
    (void)head;
    if (poll == NULL || event == NULL || event->service != SOURCES_SERVICE_REVIEWS) return;
    poll->go_active = 0;
    poll->go_seq = 0;
    if (event->operation == SOURCES_OP_REFRESH_TOKEN) poll->refresh_pending = 0;
    if (event->outcome == OUTCALL_OUTCOME_LOST || event->outcome == OUTCALL_OUTCOME_UNKNOWN) {
        poll->poll_active = 0;
    }
    if (poll->poll_active == 0) {
        poll->in_flight = 0;
        poll->left_s = event->outcome == OUTCALL_OUTCOME_LIMITED
                           ? reviews_in_clamp_retry(event->retry_after_s, reviews_in_effective_period(poll))
                           : reviews_in_effective_period(poll);
    }
}

bool reviews_in_mark(const reviews_in_poll *poll, int64_t *out_utc, uint32_t *out_nanos) {
    if (poll == NULL || poll->has_mark == 0) return false;
    if (out_utc != NULL) *out_utc = poll->mark_utc;
    if (out_nanos != NULL) *out_nanos = poll->mark_nanos;
    return true;
}

reviews_in_counts reviews_in_last_counts(const reviews_in_poll *poll) {
    reviews_in_counts empty = {0, 0, 0, 0};
    if (poll == NULL) return empty;
    return (reviews_in_counts){.reviews = poll->last_reviews, .accepted = poll->last_accepted,
                               .dropped = poll->last_dropped, .no_text = poll->last_no_text};
}

bool reviews_in_stopped(const reviews_in_poll *poll, uint8_t *out_reason) {
    uint8_t reason = SOURCES_STOP_NONE;
    if (poll != NULL && poll->stopped_reason >= SOURCES_STOP_CONFLICT &&
        poll->stopped_reason <= SOURCES_REVIEWS_STOP_NOT_FOUND) {
        reason = poll->stopped_reason;
    }
    if (out_reason != NULL) *out_reason = reason;
    return reason != SOURCES_STOP_NONE;
}

reviews_in_rating_summary reviews_in_summary(const reviews_in_poll *poll) {
    reviews_in_rating_summary empty = {0, 0, 0, 0};
    if (poll == NULL) return empty;
    return (reviews_in_rating_summary){.total_count = poll->total_count, .average_milli = poll->average_milli,
                                       .has_rating = poll->has_rating, .has_total = poll->has_total};
}

bool reviews_in_in_flight(const reviews_in_poll *poll) {
    return poll != NULL && poll->in_flight != 0;
}

bool reviews_in_target(const reviews_in_poll *poll, reviews_shared_target *out_target) {
    if (poll == NULL || out_target == NULL || poll->has_target == 0) return false;
    out_target->account = (core_str_t){poll->account, poll->account_bytes};
    out_target->location = (core_str_t){poll->location, poll->location_bytes};
    return true;
}

bool reviews_in_poll_settings(const reviews_in_poll *poll, sources_reviews_settings *out_settings) {
    if (poll == NULL || out_settings == NULL) return false;
    out_settings->period_s = reviews_in_effective_period(poll);
    out_settings->cold_start_days = reviews_in_effective_cold_days(poll);
    out_settings->channel = SOURCES_CHANNEL_REVIEWS;
    out_settings->reserved[0] = 0;
    return true;
}
