#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/drafting/src/drafting_internal.h"
#include "systems/posting/foreign/posting_foreign.h"

static const uint8_t ATTENTION_BITS[5] = {0u, 1u, 2u, 4u, 8u};

static void update_post_state(drafting_state *data, const uint8_t post_id[EDITORIAL_ID_BYTES],
                              uint32_t revision, uint8_t next_state) {
    drafting_slot slot = drafting_find_post_slot(data, post_id);
    if (!slot.found || data->posts[slot.index].revision != revision) { drafting_bump_unapplied(data); return; }
    data->posts[slot.index].state = next_state;
}
static bool drafting_refused(void *state, bool valid) {
    if (!valid) drafting_bump_unapplied(state);
    return !valid;
}
void drafting_state_on_post_stale(void *state, const ev_head *head, const editorial_post_stale *event) {
    (void)head;
    if (state == NULL || event == NULL || drafting_refused(state, drafting_valid_stale(event))) return;
    update_post_state(state, event->post_id, event->revision, EDITORIAL_POST_STALE_STATE);
}
void drafting_state_on_post_appr(void *state, const ev_head *head, const editorial_post_approved *event) {
    (void)head;
    if (state == NULL || event == NULL || drafting_refused(state, event->person != 0)) return;
    update_post_state(state, event->post_id, event->revision, EDITORIAL_POST_APPROVED_STATE);
}
void drafting_state_on_post_sched(void *state, const ev_head *head, const editorial_post_scheduled *event) {
    (void)head;
    if (state == NULL || event == NULL || drafting_refused(state, drafting_valid_scheduled(event))) return;
    update_post_state(state, event->post_id, event->revision, EDITORIAL_POST_SCHEDULED_STATE);
}
void drafting_state_on_post_rej(void *state, const ev_head *head, const editorial_post_rejected *event, ev_bytes tail) {
    (void)head;
    if (state == NULL || event == NULL || drafting_refused(state, drafting_valid_rejected(event, tail))) return;
    update_post_state(state, event->post_id, event->revision, EDITORIAL_POST_REJECTED_STATE);
}
void drafting_state_on_post_wdr(void *state, const ev_head *head, const editorial_post_withdrawn *event, ev_bytes tail) {
    (void)head;
    if (state == NULL || event == NULL || drafting_refused(state, drafting_valid_withdrawn(event, tail))) return;
    update_post_state(state, event->post_id, event->revision, EDITORIAL_POST_WITHDRAWN_STATE);
}

static drafting_slot find_free_pub(const drafting_state *state) {
    for (size_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        if (state->pubs[index].used == 0) return (drafting_slot){index, true};
    }
    return (drafting_slot){0, false};
}

static void insert_pub(drafting_state *data, const drafting_pub *entry) {
    drafting_slot slot = find_free_pub(data);
    if (!slot.found || data->pub_count >= DRAFTING_PUBS_CAP) { drafting_bump_unapplied(data); return; }
    data->pubs[slot.index] = *entry; data->pub_count += 1u;
}
static bool pub_matches_post(const drafting_post *post, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint8_t raw[EDITORIAL_ID_BYTES + 5u]; uint8_t digest[SHA256_BYTES];
    if (post->used == 0 || post->revision == 0 || post->channel < 1u) return false;
    memcpy(raw, post->post_id, EDITORIAL_ID_BYTES);
    memcpy(raw + EDITORIAL_ID_BYTES, &post->revision, 4u); raw[EDITORIAL_ID_BYTES + 4u] = post->channel;
    return sha256_of(raw, sizeof raw, digest) && memcmp(digest, pub_id, EDITORIAL_ID_BYTES) == 0;
}
static void init_live_entry(const drafting_state *data, const editorial_pub_live *event, drafting_pub *target) {
    memset(target, 0, sizeof *target); memcpy(target->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    target->channel = event->channel; target->state = EDITORIAL_PUB_LIVE_STATE; target->used = 1u;
    for (size_t index = 0; index < DRAFTING_POSTS_CAP; index++) {
        const drafting_post *post = &data->posts[index];
        if (!pub_matches_post(post, event->pub_id)) continue;
        memcpy(target->post_id, post->post_id, EDITORIAL_ID_BYTES); target->revision = post->revision; return;
    }
}
void drafting_state_on_pub_due(void *state, const ev_head *head, const editorial_pub_due *event) {
    drafting_state *data = state; drafting_pub entry; (void)head;
    if (data == NULL || event == NULL) return;
    if (!drafting_valid_due(event)) { drafting_bump_unapplied(data); return; }
    if (drafting_find_pub_slot(data, event->pub_id).found) return;
    entry = (drafting_pub){.revision = event->revision, .channel = event->channel, .state = EDITORIAL_PUB_DUE_STATE, .used = 1u};
    memcpy(entry.pub_id, event->pub_id, EDITORIAL_ID_BYTES); memcpy(entry.post_id, event->post_id, EDITORIAL_ID_BYTES);
    insert_pub(data, &entry);
}
void drafting_state_on_pub_live(void *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail) {
    drafting_state *data = state; drafting_slot slot; drafting_pub entry; (void)head;
    if (data == NULL || event == NULL) return;
    if (!drafting_valid_live(event, tail)) { drafting_bump_unapplied(data); return; }
    slot = drafting_find_pub_slot(data, event->pub_id);
    if (slot.found) { data->pubs[slot.index].state = EDITORIAL_PUB_LIVE_STATE; return; }
    init_live_entry(data, event, &entry); insert_pub(data, &entry);
}
static bool valid_attention_event(const editorial_pub_attention *event) {
    if (event->revision == 0 || event->channel < 1u || event->channel > DRAFTING_CHANNELS_CAP) return false;
    if (event->reason < EDITORIAL_ATTENTION_EVENT_CHANGED || event->reason > EDITORIAL_ATTENTION_EVENT_HIDDEN) return false;
    return drafting_is_zero(event->reserved, sizeof event->reserved);
}
void drafting_state_on_pub_attn(void *state, const ev_head *head, const editorial_pub_attention *event) {
    drafting_state *data = state; (void)head;
    if (data == NULL || event == NULL) return;
    if (!valid_attention_event(event)) { drafting_bump_unapplied(data); return; }
    drafting_slot slot = drafting_find_pub_slot(data, event->pub_id);
    if (!slot.found) { slot = find_free_pub(data); if (!slot.found || data->pub_count >= DRAFTING_PUBS_CAP) { drafting_bump_unapplied(data); return; }
        { drafting_pub *pub = &data->pubs[slot.index]; memcpy(pub, event, sizeof *event);
        pub->state = EDITORIAL_PUB_DUE_STATE; pub->used = 1u; data->pub_count += 1u; } }
    data->pubs[slot.index].attention_mask |= ATTENTION_BITS[event->reason];
}
void drafting_state_on_tick(void *state, const ev_head *head, const clock_tick *event) {
    drafting_state *data = state; (void)event;
    if (data != NULL && head != NULL) { data->last_now_utc = drafting_time_us_to_utc(head->time_us); data->has_now = 1u; }
}
void drafting_state_on_wake(void *state, const ev_head *head, const clock_wake *event) {
    drafting_state *data = state; (void)head;
    if (data != NULL && event != NULL) data->wake_s = clockwake_fold(data->wake_s, event);
}

static ev_bytes tail_after(const ev_head *head, const unsigned char *raw, size_t fixed_len) {
    uint32_t fixed = drafting_u32_from_size(fixed_len);
    return (ev_bytes){.bytes = raw + fixed, .len = head->len - fixed};
}

static bool fold_calendar(drafting_state *state, const ev_head *head, const unsigned char *raw) {
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_SET && head->len == sizeof(calendar_event_set)) {
        calendar_event_set item; memcpy(&item, raw, sizeof item); drafting_state_on_cal_set(state, head, &item); return true;
    }
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_REMOVED && head->len == sizeof(calendar_drop_event)) {
        calendar_drop_event item; memcpy(&item, raw, sizeof item); drafting_state_on_cal_drop(state, head, &item); return true;
    }
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_NAMED && head->len >= sizeof(calendar_put_name)) {
        calendar_put_name item; memcpy(&item, raw, sizeof item);
        drafting_state_on_cal_name(state, head, &item, tail_after(head, raw, sizeof item)); return true;
    }
    return false;
}
static bool fold_cal_more(drafting_state *state, const ev_head *head, const unsigned char *raw) {
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED && head->len >= sizeof(calendar_put_name)) {
        calendar_put_name item; memcpy(&item, raw, sizeof item);
        drafting_state_on_cal_slug(state, head, &item, tail_after(head, raw, sizeof item)); return true;
    }
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET && head->len >= sizeof(calendar_event_content_set)) {
        calendar_event_content_set item; memcpy(&item, raw, sizeof item);
        drafting_state_on_cal_body(state, head, &item, tail_after(head, raw, sizeof item)); return true;
    }
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET && head->len >= sizeof(calendar_event_tickets_set)) {
        calendar_event_tickets_set item; memcpy(&item, raw, sizeof item);
        drafting_state_on_cal_tix(state, head, &item, tail_after(head, raw, sizeof item)); return true;
    }
    return false;
}
static bool fold_img_and_cfg(drafting_state *state, const ev_head *head, const unsigned char *raw) {
    if (head->kind == POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET && head->len >= sizeof(calendar_event_images_set)) {
        calendar_event_images_set item; memcpy(&item, raw, sizeof item);
        drafting_state_on_cal_img(state, head, &item, tail_after(head, raw, sizeof item)); return true;
    }
    if (head->kind == EDITORIAL_ROUTE_SET && head->len == sizeof(editorial_route_set)) {
        editorial_route_set item; memcpy(&item, raw, sizeof item); drafting_state_on_route(state, head, &item); return true;
    }
    if (head->kind == EDITORIAL_CHANNEL_SET && head->len >= sizeof(editorial_channel_set)) {
        editorial_channel_set item; memcpy(&item, raw, sizeof item);
        drafting_state_on_channel(state, head, &item, tail_after(head, raw, sizeof item)); return true;
    }
    return false;
}
static bool fold_post_events(drafting_state *state, const ev_head *head, const unsigned char *raw) {
    if (head->kind == EDITORIAL_POST_DRAFTED && head->len >= sizeof(editorial_post_drafted)) {
        editorial_post_drafted item; memcpy(&item, raw, sizeof item);
        drafting_state_on_post_draft(state, head, &item, tail_after(head, raw, sizeof item)); return true;
    }
    if (head->kind == EDITORIAL_POST_STALE && head->len == sizeof(editorial_post_stale)) {
        editorial_post_stale item; memcpy(&item, raw, sizeof item); drafting_state_on_post_stale(state, head, &item); return true;
    }
    if (head->kind == EDITORIAL_POST_APPROVED && head->len == sizeof(editorial_post_approved)) {
        editorial_post_approved item; memcpy(&item, raw, sizeof item); drafting_state_on_post_appr(state, head, &item); return true;
    }
    return false;
}
static bool fold_post_more(drafting_state *state, const ev_head *head, const unsigned char *raw) {
    if (head->kind == EDITORIAL_POST_SCHEDULED && head->len == sizeof(editorial_post_scheduled)) {
        editorial_post_scheduled item; memcpy(&item, raw, sizeof item); drafting_state_on_post_sched(state, head, &item); return true;
    }
    if (head->kind == EDITORIAL_POST_REJECTED && head->len >= sizeof(editorial_post_rejected)) {
        editorial_post_rejected item; memcpy(&item, raw, sizeof item);
        drafting_state_on_post_rej(state, head, &item, tail_after(head, raw, sizeof item)); return true;
    }
    if (head->kind == EDITORIAL_POST_WITHDRAWN && head->len >= sizeof(editorial_post_withdrawn)) {
        editorial_post_withdrawn item; memcpy(&item, raw, sizeof item);
        drafting_state_on_post_wdr(state, head, &item, tail_after(head, raw, sizeof item)); return true;
    }
    return false;
}
static bool fold_pub_and_time(drafting_state *state, const ev_head *head, const unsigned char *raw) {
    if (head->kind == EDITORIAL_PLANNING_WINDOW_SET && head->len == sizeof(editorial_planning_window_set)) {
        editorial_planning_window_set item; memcpy(&item, raw, sizeof item); drafting_state_on_window(state, head, &item); return true;
    }
    if (head->kind == EDITORIAL_PUB_DUE && head->len == sizeof(editorial_pub_due)) {
        editorial_pub_due item; memcpy(&item, raw, sizeof item); drafting_state_on_pub_due(state, head, &item); return true;
    }
    if (head->kind == EDITORIAL_PUB_LIVE && head->len >= sizeof(editorial_pub_live)) {
        editorial_pub_live item; memcpy(&item, raw, sizeof item);
        drafting_state_on_pub_live(state, head, &item, tail_after(head, raw, sizeof item)); return true;
    }
    return false;
}
static bool fold_attn_time(drafting_state *state, const ev_head *head, const unsigned char *raw) {
    if (head->kind == EDITORIAL_PUB_ATTENTION_NEEDED && head->len == sizeof(editorial_pub_attention)) {
        editorial_pub_attention item; memcpy(&item, raw, sizeof item); drafting_state_on_pub_attn(state, head, &item); return true;
    }
    if (head->kind == EDITORIAL_CLOCK_TICK && head->len == sizeof(clock_tick)) {
        clock_tick item; memcpy(&item, raw, sizeof item); drafting_state_on_tick(state, head, &item); return true;
    }
    if (head->kind == EDITORIAL_CLOCK_WAKE && head->len == sizeof(clock_wake)) {
        clock_wake item; memcpy(&item, raw, sizeof item); drafting_state_on_wake(state, head, &item); return true;
    }
    return false;
}
static bool fold_group_one(drafting_state *state, const ev_head *head, const unsigned char *raw) {
    return fold_calendar(state, head, raw) || fold_cal_more(state, head, raw) || fold_img_and_cfg(state, head, raw);
}
static bool fold_group_two(drafting_state *state, const ev_head *head, const unsigned char *raw) {
    return fold_post_events(state, head, raw) || fold_post_more(state, head, raw) ||
           fold_pub_and_time(state, head, raw) || fold_attn_time(state, head, raw);
}
bool drafting_fold(drafting_state *state, const ev_head *head, const void *payload) {
    if (state == NULL || head == NULL || (head->len > 0 && payload == NULL)) return false;
    return fold_group_one(state, head, payload) || fold_group_two(state, head, payload);
}
