#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/drafting/src/drafting_internal.h"

static drafting_slot find_free_post(const drafting_state *state) {
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++)
        if (state->posts[index].used == 0) return (drafting_slot){index, true};
    return (drafting_slot){0, false};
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
    if (slot.found) drafting_keep_newer_kinds(data, &data->events[slot.index]);
}

void drafting_state_on_cal_set(void *state, const ev_head *head, const calendar_event_set *event) {
    drafting_event *target;
    uint64_t before;
    posting_event_fact fact = {.kind = POSTING_EVENT_CORE};
    if (state == NULL || event == NULL) return;
    fact.event_id = event->event_id;
    fact.end_utc = event->end_utc;
    target = drafting_take_fact(state, head, fact, drafting_valid_core(event));
    if (target == NULL) return;
    before = draft_event_digest(target, POSTING_EVENT_CORE);
    if (!drafting_apply_core(target, event)) drafting_bump_unapplied(state);
    drafting_note_change(state, target, POSTING_EVENT_CORE, before);
}
void drafting_state_on_cal_name(void *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    drafting_event *target;
    uint64_t before;
    if (state == NULL || event == NULL) return;
    target = drafting_take_fact(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_NAME},
                                drafting_valid_short_text(event, tail));
    if (target == NULL) return;
    before = draft_event_digest(target, POSTING_EVENT_NAME);
    if (!drafting_apply_name(target, event, tail)) drafting_bump_unapplied(state);
    drafting_note_change(state, target, POSTING_EVENT_NAME, before);
}
void drafting_state_on_cal_slug(void *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    drafting_event *target;
    uint64_t before;
    if (state == NULL || event == NULL) return;
    target = drafting_take_fact(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_SLUG},
                                drafting_valid_short_text(event, tail));
    if (target == NULL) return;
    before = draft_event_digest(target, POSTING_EVENT_SLUG);
    if (!drafting_apply_slug(target, event, tail)) drafting_bump_unapplied(state);
    drafting_note_change(state, target, POSTING_EVENT_SLUG, before);
}
void drafting_state_on_cal_body(void *state, const ev_head *head, const calendar_event_content_set *event, ev_bytes tail) {
    drafting_event *target;
    uint64_t before;
    drafting_content_parts parts;
    if (state == NULL || event == NULL) return;
    target = drafting_take_fact(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_CONTENT},
                                drafting_valid_content(event, tail, &parts));
    if (target == NULL) return;
    before = draft_event_digest(target, POSTING_EVENT_CONTENT);
    if (!drafting_apply_content(target, event, tail)) drafting_bump_unapplied(state);
    drafting_note_change(state, target, POSTING_EVENT_CONTENT, before);
}
void drafting_state_on_cal_tix(void *state, const ev_head *head, const calendar_event_tickets_set *event, ev_bytes tail) {
    drafting_event *target;
    uint64_t before;
    if (state == NULL || event == NULL) return;
    target = drafting_take_fact(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_TICKETS},
                                drafting_valid_tickets(event, tail));
    if (target == NULL) return;
    before = draft_event_digest(target, POSTING_EVENT_TICKETS);
    if (!drafting_apply_tickets(target, event, tail)) drafting_bump_unapplied(state);
    drafting_note_change(state, target, POSTING_EVENT_TICKETS, before);
}
void drafting_state_on_cal_img(void *state, const ev_head *head, const calendar_event_images_set *event, ev_bytes tail) {
    drafting_event *target;
    uint64_t before;
    if (state == NULL || event == NULL) return;
    target = drafting_take_fact(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_IMAGES},
                                drafting_valid_images(event, tail));
    if (target == NULL) return;
    before = draft_event_digest(target, POSTING_EVENT_IMAGES);
    if (!drafting_apply_images(target, event, tail)) drafting_bump_unapplied(state);
    drafting_note_change(state, target, POSTING_EVENT_IMAGES, before);
}

void drafting_state_on_route(void *state, const ev_head *head, const editorial_route_set *event) {
    drafting_state *data = state; size_t index;
    if (data == NULL || event == NULL) return;
    drafting_record_now(data, head);
    if (!drafting_valid_route_event(event)) { drafting_bump_unapplied(data); return; }
    index = (size_t)event->route_id - 1u;
    if (data->routes[index].used == 0 && data->route_count < DRAFTING_ROUTES_CAP) data->route_count += 1u;
    data->routes[index] = (drafting_route){.lead_s = event->lead_s, .route_id = event->route_id, .channel = event->channel,
        .brand = event->brand, .kind_mask = event->kind_mask, .enabled = event->enabled, .flags = event->flags, .used = 1u};
    memcpy(data->routes[index].lang, event->lang, EDITORIAL_LANG_BYTES);
    if (event->enabled == 0) drafting_mark_off(data);
}
void drafting_state_on_channel(void *state, const ev_head *head, const editorial_channel_set *event, ev_bytes tail) {
    drafting_state *data = state; drafting_channel *slot;
    if (data == NULL || event == NULL) return;
    drafting_record_now(data, head);
    if (!drafting_valid_channel_event(event, tail)) { drafting_bump_unapplied(data); return; }
    slot = &data->channels[event->channel - 1u]; memset(slot, 0, sizeof *slot);
    *slot = (drafting_channel){.channel = event->channel, .mode = event->mode, .enabled = event->enabled,
                               .lang_count = event->lang_count, .name_bytes = event->name_bytes, .used = 1u};
    memcpy(slot->name, tail.bytes, event->name_bytes);
    if (event->enabled == 0) drafting_mark_off(data);
}
void drafting_state_on_window(void *state, const ev_head *head, const editorial_planning_window_set *event) {
    drafting_state *data = state;
    if (data == NULL || event == NULL) return;
    drafting_record_now(data, head);
    if (event->days_before < DRAFTING_WINDOW_MIN_DAYS || event->days_before > DRAFTING_WINDOW_MAX_DAYS ||
        !drafting_is_zero(event->reserved, sizeof event->reserved)) { drafting_bump_unapplied(data); return; }
    data->window_days = event->days_before;
}
static void store_post(drafting_post *post, const editorial_post_drafted *event) {
    *post = (drafting_post){.made_seq = post->made_seq, .event_known = post->event_known, .revision = event->revision,
                            .state = EDITORIAL_POST_DRAFT, .channel = event->channel, .brand = event->brand, .kind = event->kind, .used = 1u};
    memcpy(post->post_id, event->post_id, EDITORIAL_ID_BYTES);
    memcpy(post->event_id, event->event_id, EDITORIAL_ID_BYTES);
    memcpy(post->source_hash, event->source_hash, EDITORIAL_HASH_BYTES);
    memcpy(post->lang, event->lang, EDITORIAL_LANG_BYTES);
    if (event->origin == EDITORIAL_ORIGIN_PERSON) post->touched = DRAFTING_TOUCH_EDITED;
}
static drafting_slot open_post(drafting_state *data) {
    drafting_slot slot = find_free_post(data);
    if (!slot.found || data->post_count >= DRAFTING_POSTS_CAP) return (drafting_slot){0, false};
    data->post_count += 1u;
    data->posts[slot.index].made_seq = data->times.highest_seq;
    return slot;
}
void drafting_state_on_post_draft(void *state, const ev_head *head, const editorial_post_drafted *event, ev_bytes tail) {
    drafting_state *data = state; drafting_slot slot;
    (void)head;
    if (data == NULL || event == NULL) return;
    if (!drafting_valid_drafted(event, tail)) { drafting_bump_unapplied(data); return; }
    slot = drafting_find_post_slot(data, event->post_id);
    if (!slot.found) {
        slot = open_post(data);
        if (!slot.found) { drafting_bump_unapplied(data); return; }
    } else if (event->revision <= data->posts[slot.index].revision) {
        drafting_bump_unapplied(data);
        return;
    }
    if (posting_event_times_holds(&data->times, event->event_id, POSTING_EVENT_CORE)) data->posts[slot.index].event_known = 1u;
    store_post(&data->posts[slot.index], event);
}

bool drafting_fold(drafting_state *state, const ev_head *head, const void *payload) {
    const ev_selector *selector = &drafting_module.selectors[0];
    if (state == NULL || head == NULL || (head->len > 0 && payload == NULL)) return false;
    for (size_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *row = &selector->folds[index];
        if (row->kind != head->kind) continue;
        if (head->len < row->least || (row->entry->tail_max_bytes == 0 && head->len != row->least)) return false;
        row->fold(state, head, payload);
        return true;
    }
    return false;
}
