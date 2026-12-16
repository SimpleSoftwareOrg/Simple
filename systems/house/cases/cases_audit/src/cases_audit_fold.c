#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/house/cases/cases_audit/src/cases_audit_glue.h"
#include "systems/house/shared/house_access/house_access.h"

static cases_audit_row row_of(const ev_head *head, const cases_viewed *event) {
    return (cases_audit_row){.time_us = head->time_us, .first_us = head->time_us, .person = event->person, .case_id = event->case_id,
                             .profile = event->profile, .calls = 1, .day = cases_audit_day(head->time_us), .items = event->items,
                             .action = event->action, .outcome = event->outcome, .caller = event->caller};
}

static bool same_day(const cases_audit_row *kept, const cases_audit_row *row) {
    return kept->person == row->person && kept->caller == row->caller && kept->day == row->day;
}

static cases_audit_row *rest_of(cases_audit_book *state, const cases_audit_row *row, uint32_t *singles) {
    uint32_t held = cases_audit_held(state, true);
    for (uint32_t index = 0; index < held; index++) {
        cases_audit_row *kept = &state->refused_ring[index];
        if (!same_day(kept, row)) continue;
        if (kept->rest == CASES_AUDIT_REST) return kept;
        *singles += 1u;
    }
    return NULL;
}

static void put_refused(cases_audit_book *state, cases_audit_row row) {
    uint32_t singles = 0;
    cases_audit_row *place = NULL;
    cases_audit_row *rest = rest_of(state, &row, &singles);
    if (rest != NULL) {
        rest->time_us = row.time_us;
        if (rest->calls < UINT32_MAX) rest->calls++;
        return;
    }
    if (singles >= CASES_AUDIT_SINGLE_ROWS) {
        row = (cases_audit_row){.time_us = row.time_us, .first_us = row.first_us, .person = row.person, .calls = 1, .day = row.day,
                                .caller = row.caller, .outcome = row.outcome, .rest = CASES_AUDIT_REST};
    }
    place = &state->refused_ring[state->refused_rows % CASES_AUDIT_REFUSED_ROWS];
    if (state->refused_rows >= CASES_AUDIT_REFUSED_ROWS) state->refused_older += place->calls;
    *place = row;
    state->refused_rows++;
    if (state->refused_rows >= 2u * CASES_AUDIT_REFUSED_ROWS) state->refused_rows -= CASES_AUDIT_REFUSED_ROWS;
}

static void count_older(cases_audit_book *state, uint32_t case_id) {
    uint32_t count = state->older_count < CASES_AUDIT_CASES ? state->older_count : CASES_AUDIT_CASES;
    uint32_t index = 0;
    if (case_id == 0u) return;
    while (index < count && state->older[index].case_id != case_id) index++;
    if (index >= CASES_AUDIT_CASES) return;
    if (index == count) {
        state->older[index] = (cases_audit_older){.case_id = case_id};
        state->older_count = count + 1u;
    }
    if (state->older[index].calls < UINT32_MAX) state->older[index].calls++;
}

static void keep_row(cases_audit_book *state, const cases_audit_row *row) {
    cases_audit_row *place = NULL;
    if (row->outcome != CASES_SEEN_ALLOWED) {
        state->refused++;
        put_refused(state, *row);
        return;
    }
    place = &state->allowed_rows[state->allowed % CASES_AUDIT_ALLOWED_ROWS];
    if (state->allowed >= CASES_AUDIT_ALLOWED_ROWS) count_older(state, place->case_id);
    *place = *row;
    state->allowed++;
}

void cases_audit_book_on_viewed(cases_audit_book *state, const ev_head *head, const cases_viewed *event) {
    cases_audit_row row = row_of(head, event);
    keep_row(state, &row);
}

static uint8_t media_outcome_of(uint8_t why) {
    if (why == CASES_WHY_ALLOWED) return CASES_SEEN_ALLOWED;
    if (why == CASES_WHY_NO_FILE) return CASES_SEEN_NOT_FOUND;
    return why == CASES_WHY_INVALID || why == CASES_WHY_FAILED ? CASES_SEEN_INVALID : CASES_SEEN_REFUSED;
}

static uint8_t media_action_of(uint8_t act) {
    if (act == CASES_MEDIA_GET) return HOUSE_CASE_MEDIA_GET;
    if (act == CASES_MEDIA_ORIGINAL) return HOUSE_CASE_MEDIA_ORIGINAL;
    return act == CASES_MEDIA_EXPORT ? HOUSE_CASE_EXPORT : HOUSE_CASE_MEDIA_ATTACH;
}

void cases_audit_book_on_media_seen(cases_audit_book *state, const ev_head *head, const cases_media_seen *event) {
    cases_audit_row row = {.time_us = head->time_us, .first_us = head->time_us, .person = event->person, .calls = 1,
                           .day = cases_audit_day(head->time_us), .items = 1, .action = media_action_of(event->act),
                           .outcome = media_outcome_of(event->why), .caller = CALL_CALLER_PERSON, .why = event->why,
                           .media = event->media};
    if (event->owner_kind == CASES_OWNER_ARTICLE && event->act == CASES_MEDIA_GET && event->why == CASES_WHY_ALLOWED) return;
    if (event->owner_kind == CASES_OWNER_CASE) row.case_id = event->owner;
    keep_row(state, &row);
}

void cases_audit_book_on_step_refused(cases_audit_book *state, const ev_head *head, const ev_step_refused *event) {
    (void)head;
    (void)event;
    if (state->steps_refused < UINT32_MAX) state->steps_refused++;
}
