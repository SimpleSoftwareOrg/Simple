#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_keep/src/cases_keep_glue.h"

void cases_keep_book_unapplied(cases_book *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied++;
}

static cases_keep_case *case_of(cases_book *state, uint32_t case_id) {
    uint32_t count = cases_keep_count(state);
    for (uint32_t index = 0; index < count; index++) {
        if (state->cases[index].case_id == case_id) return &state->cases[index];
    }
    return NULL;
}

static cases_keep_case *slot_for(cases_book *state, uint32_t case_id) {
    uint32_t count = cases_keep_count(state);
    cases_keep_case *found = case_of(state, case_id);
    if (found != NULL) return found;
    if (count >= CASES_KEEP_CASES) return NULL;
    memset(&state->cases[count], 0, sizeof state->cases[count]);
    return &state->cases[count];
}

static bool case_changes(const cases_keep_case *found, const cases_case_set *event) {
    if (found->case_id == 0u) return true;
    return found->erased == 0u && found->number == event->number;
}

static void open_case(cases_book *state, cases_keep_case *found, const ev_head *head, const cases_case_set *event) {
    found->case_id = event->case_id;
    found->number = event->number;
    found->opener = event->editor;
    found->opened_us = head->time_us;
    state->count = cases_keep_count(state) + 1u;
}

static void change_case(cases_keep_case *found, const ev_head *head, const cases_case_set *event) {
    found->editor = event->editor;
    found->assignee = event->assignee;
    found->night = event->night;
    found->status = event->status;
    found->place = event->place;
    found->reason = event->reason;
    found->changed_us = head->time_us;
    memcpy(found->event, event->event, sizeof found->event);
}

void cases_keep_book_on_case_set(cases_book *state, const ev_head *head, const cases_case_set *event, ev_bytes tail) {
    cases_keep_case *found = NULL;
    if (!cases_keep_accepts(event, tail.len) || (tail.bytes == NULL && tail.len != 0u)) {
        cases_keep_book_unapplied(state);
        return;
    }
    found = slot_for(state, event->case_id);
    if (found == NULL || !case_changes(found, event)) {
        cases_keep_book_unapplied(state);
        return;
    }
    if (found->case_id == 0u) open_case(state, found, head, event);
    change_case(found, head, event);
    state->seed = cases_keep_mix(state->seed ^ head->seq);
}

static void drop_grant(cases_book *state, uint32_t index) {
    uint32_t count = cases_keep_grant_count(state);
    if (index >= count) return;
    memmove(&state->grants[index], &state->grants[index + 1u], (count - index - 1u) * sizeof state->grants[0]);
    memset(&state->grants[count - 1u], 0, sizeof state->grants[0]);
    state->grant_count = count - 1u;
}

static uint32_t grant_place(const cases_book *state, uint32_t case_id, uint32_t person) {
    uint32_t count = cases_keep_grant_count(state);
    for (uint32_t index = 0; index < count; index++) {
        if (state->grants[index].case_id == case_id && state->grants[index].person == person) return index;
    }
    return count;
}

static bool grant_holds(const cases_access_set *event) {
    if (event->case_id == 0u || event->person == 0u || event->editor == 0u || event->level > CASES_LEVEL_CONTRIBUTE) return false;
    return event->end_day == 0 || (event->end_day >= CASES_DAY_MIN && event->end_day <= CASES_DAY_MAX);
}

static bool grant_room(const cases_book *state, uint32_t case_id) {
    return cases_keep_grant_count(state) < CASES_KEEP_GRANTS && cases_keep_case_grants(state, case_id) < CASES_KEEP_CASE_GRANTS;
}

static bool put_grant(cases_book *state, const cases_access_set *event) {
    uint32_t place = grant_place(state, event->case_id, event->person);
    if (place == cases_keep_grant_count(state)) {
        if (!grant_room(state, event->case_id)) return false;
        state->grant_count = place + 1u;
    }
    state->grants[place] = (cases_keep_grant){.case_id = event->case_id, .person = event->person, .end_day = event->end_day,
                                              .level = event->level};
    return true;
}

static bool revoke_grant(cases_book *state, const cases_access_set *event) {
    uint32_t place = grant_place(state, event->case_id, event->person);
    if (place == cases_keep_grant_count(state)) return false;
    drop_grant(state, place);
    return true;
}

void cases_keep_book_on_access_set(cases_book *state, const ev_head *head, const cases_access_set *event) {
    const cases_keep_case *found = NULL;
    bool applied = false;
    (void)head;
    if (grant_holds(event)) found = cases_keep_find(state, event->case_id);
    if (found != NULL && found->erased == 0u) {
        applied = event->level == CASES_LEVEL_REVOKED ? revoke_grant(state, event) : put_grant(state, event);
    }
    if (!applied) cases_keep_book_unapplied(state);
}

static void drop_case_grants(cases_book *state, uint32_t case_id) {
    uint32_t index = 0;
    while (index < cases_keep_grant_count(state)) {
        if (state->grants[index].case_id == case_id) {
            drop_grant(state, index);
            continue;
        }
        index++;
    }
}

void cases_keep_book_drop_person(cases_book *state, uint32_t person) {
    uint32_t index = 0;
    while (index < cases_keep_grant_count(state)) {
        if (state->grants[index].person == person) {
            drop_grant(state, index);
            continue;
        }
        index++;
    }
}

void cases_keep_book_on_erased(cases_book *state, const ev_head *head, const cases_erased *event, ev_bytes tail) {
    cases_keep_case *found = NULL;
    (void)head;
    if (event->target_kind != CASES_TARGET_CASE) return;
    if (event->editor != 0u && tail.len == event->reason_bytes) found = case_of(state, event->target);
    if (found == NULL || found->erased != 0u || event->reason_bytes == 0u) {
        cases_keep_book_unapplied(state);
        return;
    }
    found->erased = 1;
    drop_case_grants(state, found->case_id);
}

void cases_keep_book_on_started(cases_book *state, const ev_head *head, const ev_started *event) {
    (void)event;
    state->seed = cases_keep_mix(state->seed ^ head->seq);
}

void cases_keep_book_on_email_set(cases_book *state, const ev_head *head, const people_email_set *event) {
    (void)head;
    if (event->person != 0u) cases_keep_book_drop_person(state, event->person);
}

void cases_keep_book_on_removed(cases_book *state, const ev_head *head, const people_removed *event) {
    (void)head;
    if (event->person != 0u) cases_keep_book_drop_person(state, event->person);
}
