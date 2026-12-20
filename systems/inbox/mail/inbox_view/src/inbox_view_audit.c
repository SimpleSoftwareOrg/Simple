#include <string.h>

#include "systems/inbox/mail/inbox_view/src/inbox_view_internal.h"

static const int64_t inbox_view_us_per_day = 86400000000LL;

int32_t inbox_view_audit_day(int64_t time_us) {
    int64_t days = time_us / inbox_view_us_per_day;
    int64_t rem = time_us % inbox_view_us_per_day;
    int32_t out = 0;
    if (rem < 0) days -= 1;
    if (days > INT32_MAX) return INT32_MAX;
    if (days < INT32_MIN) return INT32_MIN;
    memcpy(&out, &days, sizeof out);
    return out;
}

uint32_t inbox_view_audit_held(const inbox_view_audit_book *audit, bool refused) {
    uint64_t cap = refused ? INBOX_VIEW_AUDIT_REFUSED_CAP : INBOX_VIEW_AUDIT_ALLOWED_CAP;
    uint64_t total;
    uint32_t held = 0;
    if (audit == NULL) return 0U;
    total = refused ? audit->refused_total : audit->allowed_total;
    if (total > cap) total = cap;
    memcpy(&held, &total, sizeof held);
    return held;
}

const inbox_view_audit_row *inbox_view_audit_newest(const inbox_view_audit_book *audit, bool refused,
                                                    uint32_t back) {
    uint32_t held = inbox_view_audit_held(audit, refused);
    uint32_t cap = refused ? INBOX_VIEW_AUDIT_REFUSED_CAP : INBOX_VIEW_AUDIT_ALLOWED_CAP;
    uint32_t next;
    uint32_t pos;
    if (audit == NULL || back >= held) return NULL;
    next = refused ? audit->refused_next : audit->allowed_next;
    if (next >= cap) next %= cap;
    pos = (next + cap - 1U - back) % cap;
    return refused ? &audit->refused_rows[pos] : &audit->allowed_rows[pos];
}

static bool inbox_view_audit_same_day(const inbox_view_audit_row *kept, const inbox_view_audit_row *row) {
    return kept->person == row->person && kept->caller == row->caller && kept->day == row->day;
}

static inbox_view_audit_row *inbox_view_audit_rest(inbox_view_audit_book *state,
                                                   const inbox_view_audit_row *row, uint32_t *singles) {
    uint32_t held = inbox_view_audit_held(state, true);
    uint32_t next = state->refused_next % INBOX_VIEW_AUDIT_REFUSED_CAP;
    for (uint32_t back = 0; back < held; back++) {
        uint32_t pos = (next + INBOX_VIEW_AUDIT_REFUSED_CAP - 1U - back) % INBOX_VIEW_AUDIT_REFUSED_CAP;
        inbox_view_audit_row *kept = &state->refused_rows[pos];
        if (!inbox_view_audit_same_day(kept, row)) continue;
        if (kept->rest == INBOX_VIEW_AUDIT_REST) return kept;
        *singles += 1U;
    }
    return NULL;
}

static void inbox_view_audit_fold_rest(inbox_view_audit_row *row) {
    memset(row->thread_id, 0, MAIL_ID_BYTES);
    row->items = 0U;
    row->action = 0U;
    row->rest = INBOX_VIEW_AUDIT_REST;
}

static void inbox_view_audit_put_refused(inbox_view_audit_book *state, inbox_view_audit_row row) {
    uint32_t singles = 0;
    inbox_view_audit_row *rest = inbox_view_audit_rest(state, &row, &singles);
    uint32_t pos = state->refused_next % INBOX_VIEW_AUDIT_REFUSED_CAP;
    inbox_view_audit_row *place = &state->refused_rows[pos];
    if (rest != NULL) {
        rest->time_us = row.time_us;
        if (rest->calls < UINT32_MAX) rest->calls += 1U;
        return;
    }
    if (singles >= INBOX_VIEW_AUDIT_SINGLE_ROWS) inbox_view_audit_fold_rest(&row);
    if (state->refused_total >= INBOX_VIEW_AUDIT_REFUSED_CAP && state->refused_older <= UINT64_MAX - place->calls) {
        state->refused_older += place->calls;
    }
    *place = row;
    state->refused_next = (pos + 1U) % INBOX_VIEW_AUDIT_REFUSED_CAP;
    if (state->refused_total < UINT64_MAX) state->refused_total += 1U;
}

static void inbox_view_audit_put_allowed(inbox_view_audit_book *state, const inbox_view_audit_row *row) {
    uint32_t pos = state->allowed_next % INBOX_VIEW_AUDIT_ALLOWED_CAP;
    if (state->allowed_total >= INBOX_VIEW_AUDIT_ALLOWED_CAP && state->allowed_older < UINT64_MAX) {
        state->allowed_older += 1U;
    }
    state->allowed_rows[pos] = *row;
    state->allowed_next = (pos + 1U) % INBOX_VIEW_AUDIT_ALLOWED_CAP;
    if (state->allowed_total < UINT64_MAX) state->allowed_total += 1U;
}

static bool inbox_view_audit_event_ok(const mail_inbox_viewed *event) {
    if (event->outcome < MAIL_INBOX_AUDIT_ALLOWED || event->outcome > MAIL_INBOX_AUDIT_INVALID) return false;
    if (event->action > MAIL_INBOX_ACTION_AUDIT) return false;
    if (event->caller < CALL_CALLER_PERSON || event->caller > CALL_CALLER_LOGGED) return false;
    return inbox_view_all_zero(event->reserved, sizeof event->reserved);
}

void inbox_view_audit_book_on_viewed(inbox_view_audit_book *state, const ev_head *head,
                                     const mail_inbox_viewed *event) {
    inbox_view_audit_row row;
    if (!inbox_view_audit_event_ok(event)) return;
    memset(&row, 0, sizeof row);
    row.time_us = head->time_us;
    row.first_us = head->time_us;
    memcpy(row.thread_id, event->thread_id, MAIL_ID_BYTES);
    row.person = event->person;
    row.calls = 1U;
    row.day = inbox_view_audit_day(head->time_us);
    row.items = event->items;
    row.action = event->action;
    row.outcome = event->outcome;
    row.caller = event->caller;
    if (row.outcome == MAIL_INBOX_AUDIT_ALLOWED) inbox_view_audit_put_allowed(state, &row);
    else inbox_view_audit_put_refused(state, row);
}

static bool inbox_view_audit_match_scope(const inbox_view_audit_row *row,
                                         const inbox_view_audit_filter *filter) {
    if (filter->action != 0U && row->rest == 0U && row->action != filter->action) return false;
    if (inbox_view_all_zero(filter->thread_id, MAIL_ID_BYTES) || row->rest != 0U) return true;
    return memcmp(row->thread_id, filter->thread_id, MAIL_ID_BYTES) == 0;
}

bool inbox_view_audit_matches(const inbox_view_audit_row *row, const inbox_view_audit_filter *filter) {
    if (row == NULL || filter == NULL) return false;
    if ((filter->flags & MAIL_INBOX_FILTER_PERSON) != 0U && row->person != filter->person) return false;
    if ((filter->flags & MAIL_INBOX_FILTER_FROM_DAY) != 0U && row->day < filter->from_day) return false;
    if ((filter->flags & MAIL_INBOX_FILTER_TO_DAY) != 0U && row->day > filter->to_day) return false;
    return inbox_view_audit_match_scope(row, filter);
}
