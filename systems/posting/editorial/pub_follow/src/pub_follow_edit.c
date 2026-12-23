#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"

static uint32_t pub_follow_u32(size_t value) {
    uint32_t out = 0;
    if (value <= UINT32_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

static uint16_t pub_follow_u16(size_t value) {
    uint16_t out = 0;
    if (value <= UINT16_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

static bool pub_follow_is_going_down(const pub_follow_state *follow, const publications_record *record) {
    const pub_follow_action *action = pub_follow_action_for(follow, record->pub_id, record->channel);
    return action != NULL && action->operation == CHANNELS_OP_DELETE;
}

static bool pub_follow_record_blocked(const pub_follow_state *follow, const publications_record *record) {
    const pub_follow_mark *mark;
    if (follow == NULL || record == NULL) return false;
    if (pub_follow_is_going_down(follow, record)) return true;
    mark = pub_follow_mark_for(follow, record->pub_id, record->channel);
    return mark != NULL && mark->state != PUB_FOLLOW_MARK_NONE;
}

static bool pub_follow_record_matches(const publications_record *record, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                      uint8_t channel) {
    if (record->state != EDITORIAL_PUB_LIVE_STATE || record->channel != channel) return false;
    return memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0;
}

static const publications_record *pub_follow_pick_live_old(const ev_view *view,
                                                           const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                           uint8_t channel, uint32_t before_revision) {
    const publications_book *book = pub_follow_read_publications(view);
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const publications_record *best = NULL;
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(book, index);
        if (record == NULL || !pub_follow_record_matches(record, post_id, channel)) continue;
        if (record->revision >= before_revision || pub_follow_record_blocked(follow, record)) continue;
        if (best == NULL || record->revision > best->revision) best = record;
    }
    return best;
}

static pub_follow_scratch *pub_follow_scratch_of(ev_out *out) {
    uint32_t bytes = 0;
    void *room = ev_scratch(out, &bytes);
    if (room == NULL || bytes < sizeof(pub_follow_scratch)) return NULL;
    return room;
}

static void pub_follow_fill_edit_identity(editorial_draft_wanted *request, const posts_entry *post) {
    memset(request, 0, sizeof *request);
    memcpy(request->post_id, post->post_id, EDITORIAL_ID_BYTES);
    memcpy(request->event_id, post->event_id, EDITORIAL_ID_BYTES);
    request->event_start_utc = post->event_start_utc;
    request->editor = 0;
    request->channel = post->channel;
    request->brand = post->brand;
    request->kind = post->kind;
    request->lang[0] = post->lang[0];
    request->lang[1] = post->lang[1];
    request->origin = EDITORIAL_ORIGIN_SYSTEM;
    request->actor = EDITORIAL_ORIGIN_SYSTEM;
}

static bool pub_follow_fill_edit_content(pub_follow_scratch *scratch, const posting_content_state *content,
                                         const drafting_event *event) {
    editorial_draft_wanted *request = &scratch->request;
    draft_form_aim aim = {.content = content, .channel = request->channel, .lang = {request->lang[0], request->lang[1]}};
    if (drafting_build(event, aim, &scratch->room, &scratch->draft) != DRAFT_FORM_READY) return false;
    draft_form_fill(&scratch->draft, request);
    return true;
}

static bool pub_follow_emit_prepared_edit(ev_out *out, pub_follow_scratch *scratch) {
    editorial_draft_wanted *request = &scratch->request;
    unsigned char *tail = pub_follow_emit_edit(out, request, request->text_bytes);
    if (tail == NULL) return false;
    if (request->text_bytes > 0) memcpy(tail, scratch->room.text, request->text_bytes);
    ev_commit(out);
    return true;
}

static bool post_follow_other_blocking(const posts_state *posts, const rules_state *rules, const posts_entry *own,
                                       int32_t week_day) {
    uint32_t count = posts->count > POSTS_CAP ? POSTS_CAP : posts->count;
    for (uint32_t index = 0; index < count; index++) {
        const posts_entry *other = &posts->entries[index];
        int32_t other_day = 0;
        if (other->state != EDITORIAL_POST_DRAFT && other->state != EDITORIAL_POST_STALE_STATE) continue;
        if (other->channel != own->channel || memcmp(other->post_id, own->post_id, EDITORIAL_ID_BYTES) == 0)
            continue;
        if (rules_week_day(rules, other->event_start_utc, &other_day) && other_day == week_day) return true;
    }
    return false;
}

static bool post_follow_held(const ev_view *view, const posts_entry *own) {
    const posts_state *posts = pub_follow_read_posts(view);
    const rules_state *rules = pub_follow_read_rules(view);
    const week_batch_state *batch = pub_follow_read_week_batch(view);
    int32_t week_day = 0;
    if (posts == NULL || rules == NULL || batch == NULL) return false;
    if (!rules_week_day(rules, own->event_start_utc, &week_day)) return false;
    if (!rules_week_batch_enabled(rules, own->channel)) return false;
    if (week_batch_is_released(batch, own->channel, week_day)) return false;
    return post_follow_other_blocking(posts, rules, own, week_day);
}

static bool attention_live_valid(const publications_book *book, const editorial_pub_attention *event) {
    const publications_record *record = publications_by_id(book, event->pub_id);
    if (event->reason != EDITORIAL_ATTENTION_EVENT_CHANGED && event->reason != EDITORIAL_ATTENTION_ADDRESS_CHANGED) return false;
    if (record == NULL || record->state != EDITORIAL_PUB_LIVE_STATE || record->channel != event->channel)
        return false;
    return true;
}

static bool attention_is_planned(const posts_entry *post) {
    return post->state == EDITORIAL_POST_APPROVED_STATE || post->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static const posts_entry *attention_post_for(const posts_state *posts, const editorial_pub_attention *event) {
    const posts_entry *post = posts_find(posts, event->post_id);
    if (post == NULL || post->revision != event->revision) return NULL;
    return attention_is_planned(post) || post->state == EDITORIAL_POST_STALE_STATE ? post : NULL;
}

static bool attention_edit_prepared(const ev_view *view, const posts_entry *post, uint32_t revision,
                                    pub_follow_scratch *scratch) {
    const drafting_state *drafting = pub_follow_read_drafting(view);
    const posting_content_state *content = pub_follow_read_content(view);
    const drafting_event *draft_event;
    if (drafting == NULL || content == NULL || post->origin == EDITORIAL_ORIGIN_PERSON) return false;
    if (posting_content_post_story_of(content, post->post_id, post->channel) != 0u) return false;
    draft_event = drafting_event_find(drafting, post->event_id);
    if (draft_event == NULL || draft_event->has_core == 0) return false;
    pub_follow_fill_edit_identity(&scratch->request, post);
    scratch->request.revision = revision + 1u;
    scratch->request.event_start_utc = draft_event->core.start_utc;
    if (!pub_follow_fill_edit_content(scratch, content, draft_event)) return false;
    return memcmp(scratch->request.source_hash, post->source_hash, EDITORIAL_HASH_BYTES) != 0;
}

static void attention_emit_stale(ev_out *out, const ev_head *head, const editorial_pub_attention *event) {
    editorial_post_stale stale;
    memset(&stale, 0, sizeof stale);
    memcpy(stale.post_id, event->post_id, EDITORIAL_ID_BYTES);
    stale.cause_event_seq = head->seq;
    stale.revision = event->revision;
    stale.reason = EDITORIAL_STALE_EVENT_CHANGED;
    (void)pub_follow_emit_post_stale(out, &stale);
}

void pub_follow_on_attention(const ev_view *view, const ev_head *head, const editorial_pub_attention *event,
                             ev_out *out) {
    const publications_book *book = pub_follow_read_publications(view);
    const posts_state *posts = pub_follow_read_posts(view);
    const posts_entry *post;
    pub_follow_scratch *scratch;
    bool edited;
    if (book == NULL || posts == NULL || event == NULL) return;
    if (!attention_live_valid(book, event)) return;
    post = attention_post_for(posts, event);
    if (post == NULL || event->revision == UINT32_MAX) return;
    scratch = pub_follow_scratch_of(out);
    edited = scratch != NULL && attention_edit_prepared(view, post, event->revision, scratch);
    if (attention_is_planned(post)) attention_emit_stale(out, head, event);
    if (edited) (void)pub_follow_emit_prepared_edit(out, scratch);
}

static bool pub_follow_emit_address_for(ev_out *out, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel,
                                        core_str_t url) {
    channels_address address;
    unsigned char *tail;
    if (url.len == 0 || url.len > CHANNELS_ADDRESS_MAX || url.ptr == NULL) return false;
    if (!channels_address_valid(url.ptr, url.len)) return false;
    memset(&address, 0, sizeof address);
    memcpy(address.pub_id, pub_id, EDITORIAL_ID_BYTES);
    address.url_bytes = pub_follow_u16(url.len);
    address.channel = channel;
    tail = pub_follow_emit_address(out, &address, pub_follow_u32(url.len));
    if (tail == NULL) return false;
    memcpy(tail, url.ptr, url.len);
    ev_commit(out);
    return true;
}

static bool pub_follow_emit_op_request(ev_out *out, const editorial_pub_follow_op *operation, core_str_t remote) {
    unsigned char *tail = pub_follow_emit_pub_follow_op(out, operation, pub_follow_u32(remote.len));
    if (tail == NULL) return false;
    if (remote.len > 0) memcpy(tail, remote.ptr, remote.len);
    ev_commit(out);
    return true;
}

static bool pub_follow_emit_due_for(ev_out *out, const uint8_t new_pub_id[EDITORIAL_ID_BYTES], uint32_t revision,
                                    const publications_record *old) {
    editorial_pub_due due;
    memset(&due, 0, sizeof due);
    memcpy(due.pub_id, new_pub_id, EDITORIAL_ID_BYTES);
    memcpy(due.post_id, old->post_id, EDITORIAL_ID_BYTES);
    due.due_utc = 0;
    due.revision = revision;
    due.attempt = 0;
    due.channel = old->channel;
    due.mode = EDITORIAL_MODE_API;
    return pub_follow_emit_pub_due(out, &due);
}

static bool pub_follow_emit_edit_request(ev_out *out, uint32_t revision, const publications_record *old,
                                         core_str_t remote) {
    editorial_pub_follow_op operation;
    uint8_t new_pub_id[EDITORIAL_ID_BYTES];
    if (!publications_key(old->post_id, revision, old->channel, new_pub_id)) return false;
    if (!pub_follow_emit_due_for(out, new_pub_id, revision, old)) return false;
    memset(&operation, 0, sizeof operation);
    memcpy(operation.pub_id, new_pub_id, EDITORIAL_ID_BYTES);
    memcpy(operation.old_pub_id, old->pub_id, EDITORIAL_ID_BYTES);
    memcpy(operation.post_id, old->post_id, EDITORIAL_ID_BYTES);
    operation.revision = revision;
    operation.operation = EDITORIAL_FOLLOW_OP_EDIT;
    operation.channel = old->channel;
    operation.remote_id_bytes = pub_follow_u16(remote.len);
    return pub_follow_emit_op_request(out, &operation, remote);
}

static void pub_follow_emit_approved_alert(ev_out *out, const ev_view *view, const publications_record *old,
                                           editorial_pub_follow_alert alert) {
    const posts_state *posts = pub_follow_read_posts(view);
    const posts_entry *post = posts == NULL ? NULL : posts_find(posts, old->post_id);
    if (post == NULL) return;
    memcpy(alert.pub_id, old->pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, old->post_id, EDITORIAL_ID_BYTES);
    memcpy(alert.event_id, post->event_id, EDITORIAL_ID_BYTES);
    (void)pub_follow_emit_pub_follow_alert(out, &alert);
}

static pub_follow_hold hold_of_change(const ev_view *view, const publications_record *old) {
    const publications_book *book = pub_follow_read_publications(view);
    core_str_t remote = publications_remote_id(book, old);
    if (remote.ptr == NULL || remote.len == 0 || remote.len > EDITORIAL_PUB_FOLLOW_REMOTE_MAX) return PUB_FOLLOW_HOLD_CHANNEL;
    return pub_follow_change_hold(pub_follow_read_follow(view), book, pub_follow_read_content(view), old);
}

static void pub_follow_leave_change_to_person(const ev_view *view, ev_out *out, uint32_t revision, const publications_record *old) {
    const editorial_pub_follow_alert alert = {.revision = revision, .channel = old->channel, .reason = EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED};
    uint8_t new_pub_id[EDITORIAL_ID_BYTES];
    if (!publications_key(old->post_id, revision, old->channel, new_pub_id)) return;
    if (!pub_follow_emit_due_for(out, new_pub_id, revision, old)) return;
    pub_follow_give_up_change(out, new_pub_id, old->channel, "the number of the message was typed by hand");
    pub_follow_emit_approved_alert(out, view, old, alert);
}

static void pub_follow_handle_edit_approved(const ev_view *view, ev_out *out, uint32_t revision,
                                            const publications_record *old) {
    const publications_book *book = pub_follow_read_publications(view);
    core_str_t remote = publications_remote_id(book, old);
    core_str_t url = publications_url(book, old);
    const editorial_pub_follow_alert alert = {.revision = old->revision, .channel = old->channel, .reason = EDITORIAL_FOLLOW_ALERT_CHANGED};
    const pub_follow_hold hold = hold_of_change(view, old);
    uint8_t new_pub_id[EDITORIAL_ID_BYTES];
    if (hold == PUB_FOLLOW_HOLD_TYPED) {
        pub_follow_leave_change_to_person(view, out, revision, old);
        return;
    }
    if (hold == PUB_FOLLOW_HOLD_NONE) {
        if (!pub_follow_emit_edit_request(out, revision, old, remote)) return;
        if (publications_key(old->post_id, revision, old->channel, new_pub_id))
            (void)pub_follow_emit_address_for(out, new_pub_id, old->channel, url);
        return;
    }
    pub_follow_emit_approved_alert(out, view, old, alert);
}

void pub_follow_on_post_approved(const ev_view *view, const ev_head *head, const editorial_post_approved *event,
                                 ev_out *out) {
    const posts_state *posts = pub_follow_read_posts(view);
    const posts_entry *post;
    const publications_record *old;
    (void)head;
    if (posts == NULL || event == NULL || event->revision <= 1) return;
    post = posts_find(posts, event->post_id);
    if (post == NULL) return;
    if (post_follow_held(view, post)) return;
    old = pub_follow_pick_live_old(view, event->post_id, post->channel, event->revision);
    if (old == NULL) return;
    pub_follow_handle_edit_approved(view, out, event->revision, old);
}

static bool follow_action_exists(const pub_follow_state *follow, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                 uint8_t channel) {
    if (follow == NULL) return false;
    return pub_follow_action_for(follow, pub_id, channel) != NULL;
}

static bool old_is_taken(const ev_view *view, const publications_record *old, const uint8_t new_pub_id[EDITORIAL_ID_BYTES]) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const publications_book *book = pub_follow_read_publications(view);
    if (!follow_action_exists(follow, old->pub_id, old->channel)) return false;
    if (publications_by_id(book, new_pub_id) != NULL || pub_follow_left_online(follow, book, old->pub_id) == NULL) return true;
    return hold_of_change(view, old) == PUB_FOLLOW_HOLD_CHANNEL || hold_of_change(view, old) == PUB_FOLLOW_HOLD_PLACE;
}

static bool follow_candidate_pending(const ev_view *view, const posts_entry *post) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    const publications_record *old;
    uint8_t new_pub_id[EDITORIAL_ID_BYTES];
    if (post->revision <= 1) return false;
    if (post->state != EDITORIAL_POST_APPROVED_STATE && post->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    if (post_follow_held(view, post)) return false;
    old = pub_follow_pick_live_old(view, post->post_id, post->channel, post->revision);
    if (old == NULL) return false;
    if (!publications_key(post->post_id, post->revision, post->channel, new_pub_id)) return false;
    if (old_is_taken(view, old, new_pub_id)) return false;
    return !follow_action_exists(follow, new_pub_id, old->channel);
}

static const posts_entry *follow_next_pending(const ev_view *view, const posts_entry *after) {
    const posts_state *posts = pub_follow_read_posts(view);
    uint32_t count;
    bool is_past = after == NULL;
    if (posts == NULL) return NULL;
    count = posts->count > POSTS_CAP ? POSTS_CAP : posts->count;
    for (uint32_t index = 0; index < count; index++) {
        const posts_entry *post = &posts->entries[index];
        if (is_past && follow_candidate_pending(view, post)) return post;
        if (post == after) is_past = true;
    }
    return NULL;
}

static bool follow_has_room(const ev_view *view) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    return follow != NULL && follow->action_count < PUB_FOLLOW_ACTION_CAP;
}

void pub_follow_on_week_batch_released(const ev_view *view, const ev_head *head,
                                       const editorial_week_batch_released *event, ev_out *out) {
    const clockwake_need soon = {.seconds = 1u, .data_time = false};
    (void)view;
    (void)head;
    (void)event;
    (void)clockwake_after_step(out, EDITORIAL_CLOCK_WAKE, soon, 0u);
}

void pub_follow_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const clockwake_need soon = {.seconds = 1u, .data_time = false};
    const posts_entry *post = follow_next_pending(view, NULL);
    const publications_record *old;
    (void)head;
    if (post == NULL) return;
    old = pub_follow_pick_live_old(view, post->post_id, post->channel, post->revision);
    if (old != NULL) pub_follow_handle_edit_approved(view, out, post->revision, old);
    if (follow_has_room(view) && follow_next_pending(view, post) != NULL) {
        (void)clockwake_after_tick(out, EDITORIAL_CLOCK_WAKE, soon, event);
    }
}
