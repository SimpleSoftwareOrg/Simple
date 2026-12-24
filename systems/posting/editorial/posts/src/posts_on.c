#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/posts/src/posts_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static posts_scratch *get_scratch(ev_out *out) {
    uint32_t bytes = 0;
    void *room = ev_scratch(out, &bytes);
    if (room == NULL || bytes < sizeof(posts_scratch)) return NULL;
    return room;
}

static ev_bytes read_tail(const ev_view *view) {
    uint32_t bytes = 0;
    const unsigned char *ptr = ev_view_tail(view, &bytes);
    return (ev_bytes){.bytes = ptr, .len = bytes};
}

static bool valid_tail(uint32_t expected, ev_bytes tail) {
    return tail.len == expected && (tail.len == 0 || tail.bytes != NULL);
}

static void emit_reject(ev_out *out, const uint8_t subject[EDITORIAL_ID_BYTES], uint8_t reason) {
    editorial_rejected rejected;
    (void)posts_reject_with(&rejected, subject, reason);
    (void)posts_emit_rejected(out, &rejected);
}

static void fill_draft_req(posts_draft_req *req, const editorial_draft_wanted *event, ev_bytes tail) {
    memset(req, 0, sizeof *req);
    memcpy(req->fact.post_id, event->post_id, EDITORIAL_ID_BYTES);
    memcpy(req->fact.event_id, event->event_id, EDITORIAL_ID_BYTES);
    req->fact.event_start_utc = event->event_start_utc;
    req->fact.revision = event->revision;
    req->fact.editor = event->editor;
    req->fact.text_bytes = event->text_bytes;
    req->fact.channel = event->channel;
    req->fact.brand = event->brand;
    req->fact.kind = event->kind;
    req->fact.image_count = event->image_count;
    memcpy(req->fact.lang, event->lang, EDITORIAL_LANG_BYTES);
    req->fact.origin = event->origin;
    memcpy(req->fact.reserved, event->reserved, sizeof event->reserved);
    memcpy(req->fact.source_hash, event->source_hash, EDITORIAL_HASH_BYTES);
    memcpy(req->fact.images, event->images, EDITORIAL_IMAGES_BYTES);
    req->text = tail.len > 0 ? (const char *)tail.bytes : "";
    req->actor = event->actor;
}

static void emit_draft(ev_out *out, const editorial_post_drafted *fact, const void *text) {
    unsigned char *slot = posts_emit_post_drafted(out, fact, fact->text_bytes);
    if (slot == NULL) return;
    if (fact->text_bytes > 0) memcpy(slot, text, fact->text_bytes);
    ev_commit(out);
}

static bool may_have_no_event(const editorial_draft_wanted *event) {
    return event->origin == EDITORIAL_ORIGIN_PERSON || !posting_approval_has_no_event(event->event_id);
}

static void handle_draft(const ev_view *view, const editorial_draft_wanted *event, ev_out *out, bool is_edit) {
    const posts_state *state = posts_read_posts(view);
    posts_scratch *room = get_scratch(out);
    ev_bytes tail = read_tail(view);
    bool allowed;
    if (state == NULL || room == NULL) return;
    if (!valid_tail(event->text_bytes, tail) || !posts_is_zero(event->actor_pad, sizeof event->actor_pad) ||
        !may_have_no_event(event)) {
        emit_reject(out, event->post_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_draft_req(&room->draft_req, event, tail);
    allowed = is_edit ? posts_edit(state, &room->draft_req, &room->draft_fact, &room->rejected)
                      : posts_create(state, &room->draft_req, &room->draft_fact, &room->rejected);
    if (!allowed) {
        (void)posts_emit_rejected(out, &room->rejected);
        return;
    }
    emit_draft(out, &room->draft_fact, tail.bytes);
}

void posts_on_draft_wanted(const ev_view *view, const ev_head *head, const editorial_draft_wanted *event, ev_out *out) {
    (void)head;
    handle_draft(view, event, out, false);
}

void posts_on_edit_wanted(const ev_view *view, const ev_head *head, const editorial_draft_wanted *event, ev_out *out) {
    (void)head;
    handle_draft(view, event, out, true);
}

static bool rules_allow_approval(const posts_state *state, const rules_state *rules,
                                 const uint8_t post_id[EDITORIAL_ID_BYTES], rules_text_answer *answer) {
    const posts_entry *entry = posts_find(state, post_id);
    core_str_t text = posts_text_of(state, post_id);
    rules_post_text_req req;
    if (rules == NULL || entry == NULL) return false;
    memset(&req, 0, sizeof req);
    req.bytes = (const uint8_t *)text.ptr;
    req.length = text.len;
    req.channel = entry->channel;
    rules_check_post_text(rules, &req, answer);
    return answer->allowed == 1u;
}

static void fill_approve_req(posts_approve_req *req, const editorial_approve_wanted *event) {
    memset(req, 0, sizeof *req);
    memcpy(req->fact.post_id, event->post_id, EDITORIAL_ID_BYTES);
    req->fact.revision = event->revision;
    req->fact.person = event->person;
    memcpy(req->fact.content_hash, event->content_hash, EDITORIAL_HASH_BYTES);
    req->cut_mask = event->cut_mask;
    req->actor = event->actor;
}

static bool covers_what_goes_out(const ev_view *view, posts_scratch *room, const editorial_post_approved *fact) {
    if (!posting_content_approval_of(posts_read_content(view), fact->post_id, &room->approval)) return false;
    if (room->approval.revision + room->approval.approve_again != fact->revision || room->approval.has_hash == 0) return false;
    if (room->approval.route_why != POSTING_APPROVAL_OK) return false;
    if (posting_book_is_being_sent(posts_read_content(view)->pubs, fact->post_id, 0u)) return false;
    return memcmp(room->approval.hash, fact->content_hash, EDITORIAL_HASH_BYTES) == 0;
}

static bool may_be_sent(const ev_view *view, posts_scratch *room, const editorial_post_scheduled *fact) {
    if (!posting_content_approval_of(posts_read_content(view), fact->post_id, &room->approval)) return false;
    if (room->approval.revision != fact->revision || room->approval.event_why != POSTING_APPROVAL_OK) return false;
    if (room->approval.for_edit == POSTING_CONTENT_EDIT_WITHOUT_EVENT) return false;
    return room->approval.send_why == POSTING_APPROVAL_OK || room->approval.send_why == POSTING_APPROVAL_EDIT_ONLY;
}

static void finish_approve(const ev_view *view, const posts_state *state, const editorial_post_approved *fact,
                           ev_out *out) {
    posts_scratch *room = get_scratch(out);
    if (room == NULL) return;
    if (!covers_what_goes_out(view, room, fact) ||
        !rules_allow_approval(state, posts_read_rules(view), fact->post_id, &room->text_answer)) {
        emit_reject(out, fact->post_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    (void)posts_emit_post_approved(out, fact);
}

void posts_on_approve_wanted(const ev_view *view, const ev_head *head, const editorial_approve_wanted *event,
                             ev_out *out) {
    const posts_state *state = posts_read_posts(view);
    posts_scratch *room = get_scratch(out);
    posts_approve_req req;
    editorial_post_approved fact;
    (void)head;
    if (state == NULL || room == NULL) return;
    if (!posts_is_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->post_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_approve_req(&req, event);
    if (posting_content_approval_of(posts_read_content(view), event->post_id, &room->approval)) req.again = room->approval.approve_again;
    if (!posts_approve(state, &req, &fact, &room->rejected)) {
        (void)posts_emit_rejected(out, &room->rejected);
        return;
    }
    finish_approve(view, state, &fact, out);
}

static void fill_reject_req(posts_reject_req *req, const editorial_note_wanted *event, ev_bytes tail) {
    memset(req, 0, sizeof *req);
    memcpy(req->fact.post_id, event->post_id, EDITORIAL_ID_BYTES);
    req->fact.revision = event->revision;
    req->fact.person = event->person;
    req->fact.note_bytes = event->note_bytes;
    req->fact.reason = event->reason;
    req->fact.actor = event->actor;
    req->note = tail.len > 0 ? (const char *)tail.bytes : "";
    req->actor = event->sender;
}

static void fill_withdraw_req(posts_withdraw_req *req, const editorial_note_wanted *event, ev_bytes tail) {
    memset(req, 0, sizeof *req);
    memcpy(req->fact.post_id, event->post_id, EDITORIAL_ID_BYTES);
    req->fact.revision = event->revision;
    req->fact.person = event->person;
    req->fact.note_bytes = event->note_bytes;
    req->fact.reason = event->reason;
    req->fact.actor = event->actor;
    req->note = tail.len > 0 ? (const char *)tail.bytes : "";
    req->actor = event->sender;
}

static void emit_note_tail(ev_out *out, uint16_t kind, const void *fact, ev_bytes tail) {
    unsigned char *slot = kind == EDITORIAL_POST_REJECTED
                              ? posts_emit_post_rejected(out, fact, tail.len)
                              : posts_emit_post_withdrawn(out, fact, tail.len);
    if (slot == NULL) return;
    if (tail.len > 0) memcpy(slot, tail.bytes, tail.len);
    ev_commit(out);
}

void posts_on_reject_wanted(const ev_view *view, const ev_head *head, const editorial_note_wanted *event,
                            ev_out *out) {
    const posts_state *state = posts_read_posts(view);
    posts_scratch *room = get_scratch(out);
    ev_bytes tail = read_tail(view);
    posts_reject_req req;
    editorial_post_rejected fact;
    (void)head;
    if (state == NULL || room == NULL) return;
    if (!valid_tail(event->note_bytes, tail) || !posts_is_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->post_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_reject_req(&req, event, tail);
    req.is_held_back = posting_out_may_drop_text(posts_read_content(view), event->post_id) ? 1u : 0u;
    if (!posts_reject(state, &req, &fact, &room->rejected)) {
        (void)posts_emit_rejected(out, &room->rejected);
        return;
    }
    emit_note_tail(out, EDITORIAL_POST_REJECTED, &fact, tail);
}

void posts_on_withdraw_wanted(const ev_view *view, const ev_head *head, const editorial_note_wanted *event,
                              ev_out *out) {
    const posts_state *state = posts_read_posts(view);
    posts_scratch *room = get_scratch(out);
    ev_bytes tail = read_tail(view);
    posts_withdraw_req req;
    editorial_post_withdrawn fact;
    (void)head;
    if (state == NULL || room == NULL) return;
    if (!valid_tail(event->note_bytes, tail) || !posts_is_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->post_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_withdraw_req(&req, event, tail);
    if (!posts_withdraw(state, &req, &fact, &room->rejected)) {
        (void)posts_emit_rejected(out, &room->rejected);
        return;
    }
    emit_note_tail(out, EDITORIAL_POST_WITHDRAWN, &fact, tail);
}

static void fill_stale_req(posts_stale_req *req, const editorial_stale_wanted *event) {
    memset(req, 0, sizeof *req);
    memcpy(req->fact.post_id, event->post_id, EDITORIAL_ID_BYTES);
    req->fact.cause_event_seq = event->cause_event_seq;
    req->fact.revision = event->revision;
    req->fact.reason = event->reason;
    req->actor = event->actor;
}

void posts_on_stale_wanted(const ev_view *view, const ev_head *head, const editorial_stale_wanted *event, ev_out *out) {
    const posts_state *state = posts_read_posts(view);
    posts_scratch *room = get_scratch(out);
    posts_stale_req req;
    editorial_post_stale fact;
    (void)head;
    if (state == NULL || room == NULL) return;
    if (!posts_is_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->post_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_stale_req(&req, event);
    if (!posts_mark_stale(state, &req, &fact, &room->rejected)) {
        (void)posts_emit_rejected(out, &room->rejected);
        return;
    }
    (void)posts_emit_post_stale(out, &fact);
}

static void fill_schedule_req(posts_schedule_req *req, const editorial_schedule_wanted *event) {
    memset(req, 0, sizeof *req);
    memcpy(req->fact.post_id, event->post_id, EDITORIAL_ID_BYTES);
    req->fact.due_utc = event->due_utc;
    req->fact.revision = event->revision;
    req->fact.channel = event->channel;
    req->actor = event->actor;
}

void posts_on_schedule_wanted(const ev_view *view, const ev_head *head, const editorial_schedule_wanted *event,
                              ev_out *out) {
    const posts_state *state = posts_read_posts(view);
    posts_scratch *room = get_scratch(out);
    posts_schedule_req req;
    editorial_post_scheduled fact;
    (void)head;
    if (state == NULL || room == NULL) return;
    if (!posts_is_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->post_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_schedule_req(&req, event);
    if (!posts_schedule(state, &req, &fact, &room->rejected)) {
        (void)posts_emit_rejected(out, &room->rejected);
        return;
    }
    if (may_be_sent(view, room, &fact)) (void)posts_emit_schedule_checked(out, event);
    else emit_reject(out, event->post_id, EDITORIAL_REJECTED_BAD_RULE);
}

static bool pub_due_post_allowed(const posts_entry *entry, const editorial_pub_due_wanted *event) {
    if (entry == NULL || entry->revision != event->revision || entry->channel != event->channel) return false;
    if (event->actor == EDITORIAL_PUB_ACTOR_SYSTEM) return entry->state == EDITORIAL_POST_SCHEDULED_STATE;
    if (event->actor == EDITORIAL_PUB_ACTOR_PERSON) return entry->state != EDITORIAL_POST_WITHDRAWN_STATE;
    return false;
}

void posts_on_pub_due_wanted(const ev_view *view, const ev_head *head, const editorial_pub_due_wanted *event,
                             ev_out *out) {
    const posts_state *state = posts_read_posts(view);
    (void)head;
    if (state == NULL) return;
    if (!posts_is_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->post_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) {
        emit_reject(out, event->post_id, EDITORIAL_REJECTED_BAD_CHANNEL);
        return;
    }
    if (!pub_due_post_allowed(posts_find(state, event->post_id), event)) {
        emit_reject(out, event->post_id, EDITORIAL_REJECTED_BAD_TRANSITION);
        return;
    }
    (void)posts_emit_pub_due_checked(out, event);
}
