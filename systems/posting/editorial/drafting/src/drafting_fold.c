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

static drafting_slot find_free_event(const drafting_state *state) {
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++)
        if (state->events[index].used == 0) return (drafting_slot){index, true};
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

static void drafting_release_event(drafting_state *data, drafting_event *target) {
    memset(target, 0, sizeof *target);
    if (data->event_count > 0) data->event_count -= 1u;
}

static drafting_slot claim_event_slot(drafting_state *state, int64_t now_utc) {
    drafting_slot slot = find_free_event(state);
    if (slot.found) return slot;
    slot = drafting_find_oldest_ended(state, now_utc);
    if (slot.found) drafting_release_event(state, &state->events[slot.index]);
    return slot;
}

static drafting_event *ensure_event(drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES], int64_t now_utc) {
    drafting_slot slot = drafting_find_event_slot(state, event_id);
    if (slot.found) return &state->events[slot.index];
    slot = claim_event_slot(state, now_utc);
    if (!slot.found) return NULL;
    memset(&state->events[slot.index], 0, sizeof state->events[slot.index]);
    memcpy(state->events[slot.index].event_id, event_id, CALENDAR_ID_BYTES);
    state->events[slot.index].used = 1u;
    state->event_count += 1u;
    return &state->events[slot.index];
}

static void record_now(drafting_state *state, const ev_head *head) {
    if (state == NULL || head == NULL || head->time_us == 0) return;
    state->last_now_utc = drafting_time_us_to_utc(head->time_us);
    state->has_now = 1u;
}

bool drafting_apply_core(drafting_event *target, const calendar_event_set *event) {
    if (!drafting_valid_core(event)) return false;
    memcpy(target->event_id, event->event_id, CALENDAR_ID_BYTES);
    target->core = *event;
    target->has_core = 1u;
    target->used = 1u;
    return true;
}

static bool apply_short_text(char dst[CALENDAR_TEXT_MAX], uint8_t *dst_len,
                             const calendar_put_name *event, ev_bytes tail) {
    if (!drafting_valid_short_text(event, tail)) return false;
    memset(dst, 0, CALENDAR_TEXT_MAX);
    if (event->text_bytes > 0) memcpy(dst, tail.bytes, event->text_bytes);
    *dst_len = drafting_u8_of(event->text_bytes);
    return true;
}
bool drafting_apply_name(drafting_event *target, const calendar_put_name *event, ev_bytes tail) {
    return apply_short_text(target->name, &target->name_len, event, tail);
}
bool drafting_apply_slug(drafting_event *target, const calendar_put_name *event, ev_bytes tail) {
    return apply_short_text(target->slug, &target->slug_len, event, tail);
}
static void copy_part(char *dst, size_t cap, const char *src, uint16_t len) {
    memset(dst, 0, cap); if (len > 0) memcpy(dst, src, len);
}
static void store_content_lengths(drafting_event *target, const calendar_event_content_set *event) {
    target->djs_bytes = event->djs_bytes;
    target->description_en_bytes = event->description_en_bytes;
    target->description_bg_bytes = event->description_bg_bytes;
    target->short_description_en_bytes = event->short_description_en_bytes;
    target->short_description_bg_bytes = event->short_description_bg_bytes;
    target->dress_code_bytes = event->dress_code_bytes;
    target->dress_code_bg_bytes = event->dress_code_bg_bytes;
    target->cut_fields = event->cut_fields; target->has_content = 1u;
}
bool drafting_apply_content(drafting_event *target, const calendar_event_content_set *event, ev_bytes tail) {
    drafting_content_parts parts;
    if (!drafting_valid_content(event, tail, &parts)) return false;
    copy_part(target->djs, sizeof target->djs, parts.djs, event->djs_bytes);
    copy_part(target->description_en, sizeof target->description_en, parts.description_en, event->description_en_bytes);
    copy_part(target->description_bg, sizeof target->description_bg, parts.description_bg, event->description_bg_bytes);
    copy_part(target->short_description_en, sizeof target->short_description_en, parts.short_description_en, event->short_description_en_bytes);
    copy_part(target->short_description_bg, sizeof target->short_description_bg, parts.short_description_bg, event->short_description_bg_bytes);
    copy_part(target->dress_code, sizeof target->dress_code, parts.dress_code, event->dress_code_bytes);
    copy_part(target->dress_code_bg, sizeof target->dress_code_bg, parts.dress_code_bg, event->dress_code_bg_bytes);
    store_content_lengths(target, event); return true;
}

bool drafting_apply_tickets(drafting_event *target, const calendar_event_tickets_set *event, ev_bytes tail) {
    uint32_t expected = (uint32_t)event->count * CALENDAR_TICKET_ROW_BYTES;
    if (!drafting_valid_tickets(event, tail)) return false;
    memset(target->tickets, 0, sizeof target->tickets);
    if (expected > 0) memcpy(target->tickets, tail.bytes, expected);
    target->tickets_count = event->count;
    target->tickets_cut = event->cut;
    target->has_tickets = 1u;
    return true;
}

bool drafting_apply_images(drafting_event *target, const calendar_event_images_set *event, ev_bytes tail) {
    uint32_t expected = (uint32_t)event->count * CALENDAR_IMAGE_ROW_BYTES;
    if (!drafting_valid_images(event, tail)) return false;
    memset(target->images, 0, sizeof target->images);
    if (expected > 0) memcpy(target->images, tail.bytes, expected);
    target->images_count = event->count;
    target->images_cut = event->cut;
    target->has_images = 1u;
    return true;
}

static drafting_event *prepare_event(drafting_state *data, const ev_head *head,
                                     const uint8_t event_id[CALENDAR_ID_BYTES], bool valid) {
    int64_t now_utc = head != NULL ? drafting_time_us_to_utc(head->time_us) : INT64_MIN;
    drafting_event *target = NULL;
    record_now(data, head);
    if (valid) target = ensure_event(data, event_id, now_utc);
    if (target == NULL) drafting_bump_unapplied(data);
    return target;
}
void drafting_state_on_cal_set(void *state, const ev_head *head, const calendar_event_set *event) {
    drafting_event *target;
    if (state == NULL || event == NULL) return;
    target = prepare_event(state, head, event->event_id, drafting_valid_core(event));
    if (target != NULL && !drafting_apply_core(target, event)) drafting_bump_unapplied(state);
}
void drafting_state_on_cal_name(void *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    drafting_event *target;
    if (state == NULL || event == NULL) return;
    target = prepare_event(state, head, event->event_id, drafting_valid_short_text(event, tail));
    if (target != NULL && !drafting_apply_name(target, event, tail)) drafting_bump_unapplied(state);
}
void drafting_state_on_cal_slug(void *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail) {
    drafting_event *target;
    if (state == NULL || event == NULL) return;
    target = prepare_event(state, head, event->event_id, drafting_valid_short_text(event, tail));
    if (target != NULL && !drafting_apply_slug(target, event, tail)) drafting_bump_unapplied(state);
}
void drafting_state_on_cal_drop(void *state, const ev_head *head, const calendar_drop_event *event) {
    drafting_state *data = state; drafting_slot slot;
    if (data == NULL || event == NULL) return;
    record_now(data, head); slot = drafting_find_event_slot(data, event->event_id);
    if (!slot.found) { drafting_bump_unapplied(data); return; }
    drafting_release_event(data, &data->events[slot.index]);
}
void drafting_state_on_cal_body(void *state, const ev_head *head, const calendar_event_content_set *event, ev_bytes tail) {
    drafting_event *target;
    drafting_content_parts parts;
    if (state == NULL || event == NULL) return;
    target = prepare_event(state, head, event->event_id, drafting_valid_content(event, tail, &parts));
    if (target != NULL && !drafting_apply_content(target, event, tail)) drafting_bump_unapplied(state);
}
void drafting_state_on_cal_tix(void *state, const ev_head *head, const calendar_event_tickets_set *event, ev_bytes tail) {
    drafting_event *target;
    if (state == NULL || event == NULL) return;
    target = prepare_event(state, head, event->event_id, drafting_valid_tickets(event, tail));
    if (target != NULL && !drafting_apply_tickets(target, event, tail)) drafting_bump_unapplied(state);
}
void drafting_state_on_cal_img(void *state, const ev_head *head, const calendar_event_images_set *event, ev_bytes tail) {
    drafting_event *target;
    if (state == NULL || event == NULL) return;
    target = prepare_event(state, head, event->event_id, drafting_valid_images(event, tail));
    if (target != NULL && !drafting_apply_images(target, event, tail)) drafting_bump_unapplied(state);
}

bool drafting_valid_route_event(const editorial_route_set *event) {
    if (event->route_id < 1u || event->route_id > DRAFTING_ROUTES_CAP) return false;
    if (event->channel < 1u || event->channel > DRAFTING_CHANNELS_CAP) return false;
    if (event->brand > EDITORIAL_BRANDS_MAX || event->kind_mask > EDITORIAL_KIND_MASK_MAX) return false;
    if (event->enabled > 1u || event->flags > EDITORIAL_ROUTE_FLAGS_ALL) return false;
    return drafting_valid_lang(event->lang) && drafting_is_zero(event->reserved, sizeof event->reserved);
}

void drafting_state_on_route(void *state, const ev_head *head, const editorial_route_set *event) {
    drafting_state *data = state; size_t index;
    if (data == NULL || event == NULL) return;
    record_now(data, head);
    if (!drafting_valid_route_event(event)) { drafting_bump_unapplied(data); return; }
    index = (size_t)event->route_id - 1u;
    if (data->routes[index].used == 0 && data->route_count < DRAFTING_ROUTES_CAP) data->route_count += 1u;
    data->routes[index] = (drafting_route){.lead_s = event->lead_s, .route_id = event->route_id, .channel = event->channel,
        .brand = event->brand, .kind_mask = event->kind_mask, .enabled = event->enabled, .flags = event->flags, .used = 1u};
    memcpy(data->routes[index].lang, event->lang, EDITORIAL_LANG_BYTES);
}
static bool valid_channel_scalars(const editorial_channel_set *event) {
    if (event->channel < 1u || event->channel > DRAFTING_CHANNELS_CAP) return false;
    if (event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) return false;
    if (event->enabled > 1u || event->lang_count < 1u || event->lang_count > EDITORIAL_LANGS_MAX) return false;
    return event->name_bytes >= 1u && event->name_bytes <= EDITORIAL_CHANNEL_NAME_MAX;
}
bool drafting_valid_channel_event(const editorial_channel_set *event, ev_bytes tail) {
    if (!valid_channel_scalars(event) || !drafting_valid_tail(event->name_bytes, tail)) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}
void drafting_state_on_channel(void *state, const ev_head *head, const editorial_channel_set *event, ev_bytes tail) {
    drafting_state *data = state; drafting_channel *slot;
    if (data == NULL || event == NULL) return;
    record_now(data, head);
    if (!drafting_valid_channel_event(event, tail)) { drafting_bump_unapplied(data); return; }
    slot = &data->channels[event->channel - 1u]; memset(slot, 0, sizeof *slot);
    *slot = (drafting_channel){.channel = event->channel, .mode = event->mode, .enabled = event->enabled,
                               .lang_count = event->lang_count, .name_bytes = event->name_bytes, .used = 1u};
    memcpy(slot->name, tail.bytes, event->name_bytes);
}
void drafting_state_on_window(void *state, const ev_head *head, const editorial_planning_window_set *event) {
    drafting_state *data = state;
    if (data == NULL || event == NULL) return;
    record_now(data, head);
    if (event->days_before < DRAFTING_WINDOW_MIN_DAYS || event->days_before > DRAFTING_WINDOW_MAX_DAYS ||
        !drafting_is_zero(event->reserved, sizeof event->reserved)) { drafting_bump_unapplied(data); return; }
    data->window_days = event->days_before;
}
static void store_post(drafting_post *post, const editorial_post_drafted *event) {
    *post = (drafting_post){.revision = event->revision, .state = EDITORIAL_POST_DRAFT, .channel = event->channel,
                            .brand = event->brand, .kind = event->kind, .used = 1u};
    memcpy(post->post_id, event->post_id, EDITORIAL_ID_BYTES);
    memcpy(post->event_id, event->event_id, EDITORIAL_ID_BYTES);
    memcpy(post->source_hash, event->source_hash, EDITORIAL_HASH_BYTES);
    memcpy(post->lang, event->lang, EDITORIAL_LANG_BYTES);
}
void drafting_state_on_post_draft(void *state, const ev_head *head, const editorial_post_drafted *event, ev_bytes tail) {
    drafting_state *data = state; drafting_slot slot;
    (void)head;
    if (data == NULL || event == NULL) return;
    if (!drafting_valid_drafted(event, tail)) { drafting_bump_unapplied(data); return; }
    slot = drafting_find_post_slot(data, event->post_id);
    if (!slot.found) {
        slot = find_free_post(data);
        if (!slot.found || data->post_count >= DRAFTING_POSTS_CAP) { drafting_bump_unapplied(data); return; }
        data->post_count += 1u;
    } else if (event->revision <= data->posts[slot.index].revision) {
        drafting_bump_unapplied(data);
        return;
    }
    store_post(&data->posts[slot.index], event);
}
