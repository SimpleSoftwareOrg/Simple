#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcontract/evsource.h"
#include "systems/posting/editorial/drafting/src/drafting_internal.h"

static drafting_slot find_free_event(const drafting_state *state) {
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++) {
        if (state->events[index].used == 0) return (drafting_slot){index, true};
    }
    return (drafting_slot){0, false};
}

static void release_event(drafting_state *data, drafting_event *target) {
    memset(target, 0, sizeof *target);
    if (data->event_count > 0) data->event_count -= 1u;
}

static drafting_slot claim_event_slot(drafting_state *state, const posting_event_fact *fact) {
    drafting_slot slot = find_free_event(state);
    if (slot.found) return slot;
    slot = drafting_find_slot_to_free(state, fact);
    if (slot.found) release_event(state, &state->events[slot.index]);
    return slot;
}

static bool ends_without_slot(const drafting_state *state, const posting_event_fact *fact) {
    if (fact->kind == POSTING_EVENT_CORE) return false;
    return posting_event_times_phase(&state->times, fact->event_id) == POSTING_EVENT_ENDED;
}

static drafting_event *ensure_event(drafting_state *state, const posting_event_fact *fact) {
    drafting_slot slot = drafting_find_event_slot(state, fact->event_id);
    if (slot.found) return &state->events[slot.index];
    if (ends_without_slot(state, fact)) return NULL;
    slot = claim_event_slot(state, fact);
    if (!slot.found) return NULL;
    memset(&state->events[slot.index], 0, sizeof state->events[slot.index]);
    memcpy(state->events[slot.index].event_id, fact->event_id, CALENDAR_ID_BYTES);
    state->events[slot.index].used = 1u;
    state->event_count += 1u;
    return &state->events[slot.index];
}

void drafting_record_now(drafting_state *state, const ev_head *head) {
    if (state == NULL || head == NULL || head->time_us == 0) return;
    posting_event_times_see(&state->times, head->time_us);
    state->last_now_utc = drafting_time_us_to_utc(head->time_us);
    state->has_now = 1u;
}

posting_event_fact drafting_stamp_fact(const ev_head *head, posting_event_fact fact) {
    fact.source_seq = head != NULL ? ev_source_seq(head) : 0;
    fact.time_us = head != NULL ? head->time_us : INT64_MIN;
    return fact;
}

drafting_event *drafting_take_fact(drafting_state *data, const ev_head *head, posting_event_fact fact, bool valid) {
    drafting_event *target;
    bool late;
    fact = drafting_stamp_fact(head, fact);
    late = posting_event_times_is_late(&data->times, fact.time_us);
    if (!late) drafting_record_now(data, head);
    if (!valid) {
        drafting_bump_unapplied(data);
        return NULL;
    }
    if (!posting_event_times_take(&data->times, &fact)) return NULL;
    target = ensure_event(data, &fact);
    if (target == NULL && !late) drafting_bump_unapplied(data);
    return target;
}

static void forget_content(drafting_event *event) {
    static const calendar_event_content_set nothing = {.djs_bytes = 0};
    ev_bytes empty = {.bytes = NULL, .len = 0};
    if (drafting_apply_content(event, &nothing, empty)) event->has_content = 0;
}

static void forget_rows(drafting_event *event, posting_event_fact_kind kind) {
    static const calendar_event_tickets_set no_tickets = {.count = 0};
    static const calendar_event_images_set no_images = {.count = 0};
    ev_bytes empty = {.bytes = NULL, .len = 0};
    if (kind == POSTING_EVENT_TICKETS && drafting_apply_tickets(event, &no_tickets, empty)) event->has_tickets = 0;
    if (kind == POSTING_EVENT_IMAGES && drafting_apply_images(event, &no_images, empty)) event->has_images = 0;
}

static void forget_names(drafting_event *event, posting_event_fact_kind kind) {
    static const calendar_put_name nothing = {.text_bytes = 0};
    ev_bytes empty = {.bytes = NULL, .len = 0};
    if (kind == POSTING_EVENT_NAME) (void)drafting_apply_name(event, &nothing, empty);
    if (kind == POSTING_EVENT_SLUG) (void)drafting_apply_slug(event, &nothing, empty);
}

static void forget_kind(drafting_event *event, posting_event_fact_kind kind) {
    if (kind == POSTING_EVENT_CORE) {
        memset(&event->core, 0, sizeof event->core);
        event->has_core = 0;
    }
    if (kind == POSTING_EVENT_CONTENT) forget_content(event);
    forget_names(event, kind);
    forget_rows(event, kind);
}

static void keep_newer_kinds(drafting_state *data, drafting_event *event) {
    static const posting_event_fact_kind kinds[POSTING_EVENT_TIMES_KINDS] = {
        POSTING_EVENT_CORE, POSTING_EVENT_NAME, POSTING_EVENT_SLUG,
        POSTING_EVENT_CONTENT, POSTING_EVENT_TICKETS, POSTING_EVENT_IMAGES};
    bool any = false;
    for (uint32_t index = 0; index < POSTING_EVENT_TIMES_KINDS; index++) {
        if (posting_event_times_holds(&data->times, event->event_id, kinds[index])) any = true;
        else forget_kind(event, kinds[index]);
    }
    if (!any) release_event(data, event);
}

void drafting_state_on_cal_drop(void *state, const ev_head *head, const calendar_drop_event *event) {
    drafting_state *data = state;
    posting_event_fact fact = {.kind = POSTING_EVENT_REMOVED};
    drafting_slot slot;
    bool late;
    if (data == NULL || event == NULL) return;
    fact.event_id = event->event_id;
    fact = drafting_stamp_fact(head, fact);
    late = posting_event_times_is_late(&data->times, fact.time_us);
    if (!late) drafting_record_now(data, head);
    slot = drafting_find_event_slot(data, event->event_id);
    if (!slot.found && !late) drafting_bump_unapplied(data);
    if (!posting_event_times_take(&data->times, &fact)) return;
    if (slot.found) keep_newer_kinds(data, &data->events[slot.index]);
}
