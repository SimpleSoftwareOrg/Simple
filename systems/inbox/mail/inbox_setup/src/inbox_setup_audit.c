#include <string.h>

#include "systems/inbox/mail/inbox_setup/src/inbox_setup_internal.h"

static const int64_t inbox_setup_us_per_day = 86400000000LL;

static int32_t inbox_setup_audit_day(int64_t time_us) {
    int64_t days = time_us / inbox_setup_us_per_day;
    int64_t rem = time_us % inbox_setup_us_per_day;
    int32_t result = 0;
    if (rem < 0) days -= 1;
    if (days > INT32_MAX) return INT32_MAX;
    if (days < INT32_MIN) return INT32_MIN;
    memcpy(&result, &days, sizeof result);
    return result;
}

uint32_t inbox_setup_audit_held(const inbox_setup_audit_book *audit, bool refused) {
    uint64_t cap = refused ? INBOX_SETUP_AUDIT_REFUSED_CAP : INBOX_SETUP_AUDIT_ALLOWED_CAP;
    uint64_t total;
    uint32_t held = 0;
    if (audit == NULL) return 0U;
    total = refused ? audit->refused_total : audit->allowed_total;
    if (total > cap) total = cap;
    memcpy(&held, &total, sizeof held);
    return held;
}

const inbox_setup_audit_row *inbox_setup_audit_newest(const inbox_setup_audit_book *audit, bool refused,
                                                      uint32_t back) {
    uint32_t held = inbox_setup_audit_held(audit, refused);
    uint32_t cap = refused ? INBOX_SETUP_AUDIT_REFUSED_CAP : INBOX_SETUP_AUDIT_ALLOWED_CAP;
    uint32_t next;
    uint32_t pos;
    if (audit == NULL || back >= held) return NULL;
    next = refused ? audit->refused_next : audit->allowed_next;
    if (next >= cap) next %= cap;
    pos = (next + cap - 1U - back) % cap;
    return refused ? &audit->refused_rows[pos] : &audit->allowed_rows[pos];
}

static bool inbox_setup_same_day(const inbox_setup_audit_row *kept, const inbox_setup_audit_row *row) {
    return kept->person == row->person && kept->caller == row->caller && kept->day == row->day;
}

static inbox_setup_audit_row *inbox_setup_find_rest(inbox_setup_audit_book *audit,
                                                    const inbox_setup_audit_row *row, uint32_t *singles) {
    uint32_t held = inbox_setup_audit_held(audit, true);
    uint32_t next = audit->refused_next % INBOX_SETUP_AUDIT_REFUSED_CAP;
    for (uint32_t back = 0; back < held; back++) {
        uint32_t pos = (next + INBOX_SETUP_AUDIT_REFUSED_CAP - 1U - back) % INBOX_SETUP_AUDIT_REFUSED_CAP;
        inbox_setup_audit_row *kept = &audit->refused_rows[pos];
        if (!inbox_setup_same_day(kept, row)) continue;
        if (kept->rest == INBOX_SETUP_AUDIT_REST) return kept;
        *singles += 1U;
    }
    return NULL;
}

static void inbox_setup_fold_rest(inbox_setup_audit_row *row) {
    memset(row->thread_id, 0, MAIL_ID_BYTES);
    row->items = 0U;
    row->action = 0U;
    row->rest = INBOX_SETUP_AUDIT_REST;
}

static void inbox_setup_put_refused(inbox_setup_audit_book *audit, inbox_setup_audit_row row) {
    uint32_t singles = 0;
    inbox_setup_audit_row *rest = inbox_setup_find_rest(audit, &row, &singles);
    uint32_t pos = audit->refused_next % INBOX_SETUP_AUDIT_REFUSED_CAP;
    inbox_setup_audit_row *place = &audit->refused_rows[pos];
    if (rest != NULL) {
        rest->time_us = row.time_us;
        if (rest->calls < UINT32_MAX) rest->calls += 1U;
        return;
    }
    if (singles >= INBOX_SETUP_AUDIT_SINGLE_ROWS) inbox_setup_fold_rest(&row);
    if (audit->refused_total >= INBOX_SETUP_AUDIT_REFUSED_CAP &&
        audit->refused_older <= UINT64_MAX - place->calls) {
        audit->refused_older += place->calls;
    }
    *place = row;
    audit->refused_next = (pos + 1U) % INBOX_SETUP_AUDIT_REFUSED_CAP;
    if (audit->refused_total < UINT64_MAX) audit->refused_total += 1U;
}

static void inbox_setup_put_allowed(inbox_setup_audit_book *audit, const inbox_setup_audit_row *row) {
    uint32_t pos = audit->allowed_next % INBOX_SETUP_AUDIT_ALLOWED_CAP;
    if (audit->allowed_total >= INBOX_SETUP_AUDIT_ALLOWED_CAP && audit->allowed_older < UINT64_MAX) {
        audit->allowed_older += 1U;
    }
    audit->allowed_rows[pos] = *row;
    audit->allowed_next = (pos + 1U) % INBOX_SETUP_AUDIT_ALLOWED_CAP;
    if (audit->allowed_total < UINT64_MAX) audit->allowed_total += 1U;
}

static bool inbox_setup_viewed_ok(const mail_setup_viewed *event) {
    if (event->outcome < MAIL_INBOX_AUDIT_ALLOWED || event->outcome > MAIL_INBOX_AUDIT_INVALID) return false;
    if (event->action > MAIL_SETUP_ACTION_ERASE_THREAD) return false;
    if (event->caller < CALL_CALLER_PERSON || event->caller > CALL_CALLER_LOGGED) return false;
    return inbox_setup_all_zero(event->reserved, sizeof event->reserved);
}

void inbox_setup_audit_on_viewed(void *state, const ev_head *head, const mail_setup_viewed *event) {
    inbox_setup_audit_book *audit = state;
    inbox_setup_audit_row row;
    if (audit == NULL || head == NULL || event == NULL || !inbox_setup_viewed_ok(event)) return;
    memset(&row, 0, sizeof row);
    row.time_us = head->time_us;
    row.first_us = head->time_us;
    memcpy(row.thread_id, event->thread_id, MAIL_ID_BYTES);
    row.person = event->person;
    row.calls = 1U;
    row.day = inbox_setup_audit_day(head->time_us);
    row.items = event->items;
    row.action = event->action;
    row.outcome = event->outcome;
    row.caller = event->caller;
    if (row.outcome == MAIL_INBOX_AUDIT_ALLOWED) inbox_setup_put_allowed(audit, &row);
    else inbox_setup_put_refused(audit, row);
}
