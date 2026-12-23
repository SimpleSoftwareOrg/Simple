#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/drafting/src/drafting_internal.h"

drafting_slot drafting_find_event_slot(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    if (state == NULL || event_id == NULL) return (drafting_slot){0, false};
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++) {
        if (state->events[index].used != 0 && memcmp(state->events[index].event_id, event_id, CALENDAR_ID_BYTES) == 0)
            return (drafting_slot){index, true};
    }
    return (drafting_slot){0, false};
}

drafting_slot drafting_find_post_slot(const drafting_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (state == NULL || post_id == NULL) return (drafting_slot){0, false};
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        if (state->posts[index].used != 0 && memcmp(state->posts[index].post_id, post_id, EDITORIAL_ID_BYTES) == 0)
            return (drafting_slot){index, true};
    }
    return (drafting_slot){0, false};
}
static drafting_slot find_free_post(const drafting_state *state) {
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++)
        if (state->posts[index].used == 0) return (drafting_slot){index, true};
    return (drafting_slot){0, false};
}
drafting_slot drafting_find_pub_slot(const drafting_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    if (state == NULL || pub_id == NULL) return (drafting_slot){0, false};
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        if (state->pubs[index].used != 0 && memcmp(state->pubs[index].pub_id, pub_id, EDITORIAL_ID_BYTES) == 0)
            return (drafting_slot){index, true};
    }
    return (drafting_slot){0, false};
}
bool drafting_post_has_live(const drafting_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        const drafting_pub *pub = &state->pubs[index];
        if (pub->used == 0 || pub->state != EDITORIAL_PUB_LIVE_STATE || pub->revision != revision) continue;
        if (memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

void drafting_state_on_cal_set(void *state, const ev_head *head, const calendar_event_set *event) {
    drafting_event *target;
    posting_event_fact fact = {.kind = POSTING_EVENT_CORE};
    if (state == NULL || event == NULL) return;
    fact.event_id = event->event_id;
    fact.end_utc = event->end_utc;
    target = drafting_take_fact(state, head, fact, drafting_valid_core(event));
    if (target != NULL && !drafting_apply_core(target, event)) drafting_bump_unapplied(state);
}
void drafting_state_on_cal_name(void *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    drafting_event *target;
    if (state == NULL || event == NULL) return;
    target = drafting_take_fact(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_NAME},
                                drafting_valid_short_text(event, tail));
    if (target != NULL && !drafting_apply_name(target, event, tail)) drafting_bump_unapplied(state);
}
void drafting_state_on_cal_slug(void *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    drafting_event *target;
    if (state == NULL || event == NULL) return;
    target = drafting_take_fact(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_SLUG},
                                drafting_valid_short_text(event, tail));
    if (target != NULL && !drafting_apply_slug(target, event, tail)) drafting_bump_unapplied(state);
}
void drafting_state_on_cal_body(void *state, const ev_head *head, const calendar_event_content_set *event, ev_bytes tail) {
    drafting_event *target;
    drafting_content_parts parts;
    if (state == NULL || event == NULL) return;
    target = drafting_take_fact(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_CONTENT},
                                drafting_valid_content(event, tail, &parts));
    if (target != NULL && !drafting_apply_content(target, event, tail)) drafting_bump_unapplied(state);
}
void drafting_state_on_cal_tix(void *state, const ev_head *head, const calendar_event_tickets_set *event, ev_bytes tail) {
    drafting_event *target;
    if (state == NULL || event == NULL) return;
    target = drafting_take_fact(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_TICKETS},
                                drafting_valid_tickets(event, tail));
    if (target != NULL && !drafting_apply_tickets(target, event, tail)) drafting_bump_unapplied(state);
}
void drafting_state_on_cal_img(void *state, const ev_head *head, const calendar_event_images_set *event, ev_bytes tail) {
    drafting_event *target;
    if (state == NULL || event == NULL) return;
    target = drafting_take_fact(state, head, (posting_event_fact){.event_id = event->event_id, .kind = POSTING_EVENT_IMAGES},
                                drafting_valid_images(event, tail));
    if (target != NULL && !drafting_apply_images(target, event, tail)) drafting_bump_unapplied(state);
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
