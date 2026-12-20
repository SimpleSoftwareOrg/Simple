#include <string.h>

#include "systems/inbox/sources/sources_setup/src/sources_setup_internal.h"

static const int64_t sources_setup_us_per_day = 86400000000LL;

static int32_t sources_setup_audit_day(int64_t time_us) {
    int64_t days = time_us / sources_setup_us_per_day;
    int64_t rem = time_us % sources_setup_us_per_day;
    int32_t result = 0;
    if (rem < 0) days -= 1;
    if (days > INT32_MAX) return INT32_MAX;
    if (days < INT32_MIN) return INT32_MIN;
    memcpy(&result, &days, sizeof result);
    return result;
}

uint32_t sources_setup_audit_held(const sources_setup_audit_book *audit, bool refused) {
    uint64_t cap = refused ? SOURCES_SETUP_AUDIT_REFUSED_CAP : SOURCES_SETUP_AUDIT_ALLOWED_CAP;
    uint64_t total;
    uint32_t held = 0;
    if (audit == NULL) return 0U;
    total = refused ? audit->refused_total : audit->allowed_total;
    if (total > cap) total = cap;
    memcpy(&held, &total, sizeof held);
    return held;
}

const sources_setup_audit_row *sources_setup_audit_newest(const sources_setup_audit_book *audit, bool refused,
                                                          uint32_t back) {
    uint32_t held = sources_setup_audit_held(audit, refused);
    uint32_t cap = refused ? SOURCES_SETUP_AUDIT_REFUSED_CAP : SOURCES_SETUP_AUDIT_ALLOWED_CAP;
    uint32_t next;
    uint32_t pos;
    if (audit == NULL || back >= held) return NULL;
    next = refused ? audit->refused_next : audit->allowed_next;
    if (next >= cap) next %= cap;
    pos = (next + cap - 1U - back) % cap;
    return refused ? &audit->refused_rows[pos] : &audit->allowed_rows[pos];
}

static bool sources_setup_same_day(const sources_setup_audit_row *kept, const sources_setup_audit_row *row) {
    return kept->person == row->person && kept->caller == row->caller && kept->day == row->day;
}

static sources_setup_audit_row *sources_setup_find_rest(sources_setup_audit_book *audit,
                                                        const sources_setup_audit_row *row, uint32_t *singles) {
    uint32_t held = sources_setup_audit_held(audit, true);
    uint32_t next = audit->refused_next % SOURCES_SETUP_AUDIT_REFUSED_CAP;
    for (uint32_t back = 0; back < held; back++) {
        uint32_t pos = (next + SOURCES_SETUP_AUDIT_REFUSED_CAP - 1U - back) % SOURCES_SETUP_AUDIT_REFUSED_CAP;
        sources_setup_audit_row *kept = &audit->refused_rows[pos];
        if (!sources_setup_same_day(kept, row)) continue;
        if (kept->rest == SOURCES_SETUP_AUDIT_REST) return kept;
        *singles += 1U;
    }
    return NULL;
}

static void sources_setup_fold_rest(sources_setup_audit_row *row) {
    memset(row->subject, 0, sizeof row->subject);
    row->items = 0U;
    row->action = 0U;
    row->rest = SOURCES_SETUP_AUDIT_REST;
}

static void sources_setup_put_refused(sources_setup_audit_book *audit, sources_setup_audit_row row) {
    uint32_t singles = 0;
    sources_setup_audit_row *rest = sources_setup_find_rest(audit, &row, &singles);
    uint32_t pos = audit->refused_next % SOURCES_SETUP_AUDIT_REFUSED_CAP;
    sources_setup_audit_row *place = &audit->refused_rows[pos];
    if (rest != NULL) {
        rest->time_us = row.time_us;
        if (rest->calls < UINT32_MAX) rest->calls += 1U;
        return;
    }
    if (singles >= SOURCES_SETUP_AUDIT_SINGLE_ROWS) sources_setup_fold_rest(&row);
    if (audit->refused_total >= SOURCES_SETUP_AUDIT_REFUSED_CAP &&
        audit->refused_older <= UINT64_MAX - place->calls) {
        audit->refused_older += place->calls;
    }
    *place = row;
    audit->refused_next = (pos + 1U) % SOURCES_SETUP_AUDIT_REFUSED_CAP;
    if (audit->refused_total < UINT64_MAX) audit->refused_total += 1U;
}

static void sources_setup_put_allowed(sources_setup_audit_book *audit, const sources_setup_audit_row *row) {
    uint32_t pos = audit->allowed_next % SOURCES_SETUP_AUDIT_ALLOWED_CAP;
    if (audit->allowed_total >= SOURCES_SETUP_AUDIT_ALLOWED_CAP && audit->allowed_older < UINT64_MAX) {
        audit->allowed_older += 1U;
    }
    audit->allowed_rows[pos] = *row;
    audit->allowed_next = (pos + 1U) % SOURCES_SETUP_AUDIT_ALLOWED_CAP;
    if (audit->allowed_total < UINT64_MAX) audit->allowed_total += 1U;
}

static bool sources_setup_viewed_ok(const sources_setup_viewed *event) {
    if (event->outcome < SOURCES_SETUP_AUDIT_ALLOWED || event->outcome > SOURCES_SETUP_AUDIT_INVALID) return false;
    if (event->action > SOURCES_SETUP_ACTION_CALLER_REMOVE) return false;
    if (event->caller < CALL_CALLER_PERSON || event->caller > CALL_CALLER_LOGGED) return false;
    return sources_setup_all_zero(event->reserved, sizeof event->reserved);
}

void sources_setup_audit_on_viewed(void *state, const ev_head *head, const sources_setup_viewed *event) {
    sources_setup_audit_book *audit = state;
    sources_setup_audit_row row;
    if (audit == NULL || head == NULL || event == NULL || !sources_setup_viewed_ok(event)) return;
    memset(&row, 0, sizeof row);
    row.time_us = head->time_us;
    row.first_us = head->time_us;
    memcpy(row.subject, event->subject, sizeof row.subject);
    row.person = event->person;
    row.calls = 1U;
    row.day = sources_setup_audit_day(head->time_us);
    row.items = event->items;
    row.action = event->action;
    row.outcome = event->outcome;
    row.caller = event->caller;
    if (row.outcome == SOURCES_SETUP_AUDIT_ALLOWED) sources_setup_put_allowed(audit, &row);
    else sources_setup_put_refused(audit, row);
}
