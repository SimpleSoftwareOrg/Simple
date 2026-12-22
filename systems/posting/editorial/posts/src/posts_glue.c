#include <stddef.h>
#include <string.h>

#include "systems/posting/editorial/posts/src/posts_internal.h"
#include "systems/posting/foreign/posting_foreign.h"

static void posts_posts_thunk_post_drafted(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_drafted event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posts_posts_on_post_drafted(state, head, &event, tail);
}

static void posts_posts_thunk_post_stale(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_stale event;
    memcpy(&event, payload, sizeof event);
    posts_posts_on_post_stale(state, head, &event);
}

static void posts_posts_thunk_post_approved(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_approved event;
    memcpy(&event, payload, sizeof event);
    posts_posts_on_post_approved(state, head, &event);
}

static void posts_posts_thunk_post_scheduled(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_scheduled event;
    memcpy(&event, payload, sizeof event);
    posts_posts_on_post_scheduled(state, head, &event);
}

static void posts_posts_thunk_post_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_rejected event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posts_posts_on_post_rejected(state, head, &event, tail);
}

static void posts_posts_thunk_post_withdrawn(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_withdrawn event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posts_posts_on_post_withdrawn(state, head, &event, tail);
}

static void posts_posts_thunk_post_images(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_images_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posts_posts_on_post_images(state, head, &event, tail);
}

static void posts_posts_thunk_pub_live(void *state, const ev_head *head, const unsigned char *payload) {
    editorial_pub_live event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posts_posts_on_pub_live(state, head, &event, tail);
}

static void posts_posts_thunk_event_images(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_images_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    posts_posts_on_event_images(state, head, &event, tail);
}

static void posts_posts_thunk_event_set(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_event_set event;
    memcpy(&event, payload, sizeof event);
    posts_posts_on_event_set(state, head, &event);
}

static void posts_posts_thunk_event_removed(void *state, const ev_head *head, const unsigned char *payload) {
    calendar_drop_event event;
    memcpy(&event, payload, sizeof event);
    posts_posts_on_event_removed(state, head, &event);
}

static void posts_thunk_draft_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    editorial_draft_wanted event;
    memcpy(&event, payload, sizeof event);
    posts_on_draft_wanted(view, head, &event, out);
}

static void posts_thunk_edit_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    editorial_draft_wanted event;
    memcpy(&event, payload, sizeof event);
    posts_on_edit_wanted(view, head, &event, out);
}

static void posts_thunk_approve_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    editorial_approve_wanted event;
    memcpy(&event, payload, sizeof event);
    posts_on_approve_wanted(view, head, &event, out);
}

static void posts_thunk_reject_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    editorial_note_wanted event;
    memcpy(&event, payload, sizeof event);
    posts_on_reject_wanted(view, head, &event, out);
}

static void posts_thunk_withdraw_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    editorial_note_wanted event;
    memcpy(&event, payload, sizeof event);
    posts_on_withdraw_wanted(view, head, &event, out);
}

static void posts_thunk_stale_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    editorial_stale_wanted event;
    memcpy(&event, payload, sizeof event);
    posts_on_stale_wanted(view, head, &event, out);
}

static void posts_thunk_schedule_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    editorial_schedule_wanted event;
    memcpy(&event, payload, sizeof event);
    posts_on_schedule_wanted(view, head, &event, out);
}

static void posts_thunk_pub_due_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    editorial_pub_due_wanted event;
    memcpy(&event, payload, sizeof event);
    posts_on_pub_due_wanted(view, head, &event, out);
}

static void posts_thunk_post_images_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    editorial_post_images_set event;
    memcpy(&event, payload, sizeof event);
    posts_on_post_images_set(view, head, &event, out);
}

static const ev_emit posts_draft_emits[] = {
    {.kind = EDITORIAL_POST_DRAFTED, .most = 1, .entry = &editorial_post_drafted_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit posts_approve_emits[] = {
    {.kind = EDITORIAL_POST_APPROVED, .most = 1, .entry = &editorial_post_approved_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit posts_reject_emits[] = {
    {.kind = EDITORIAL_POST_REJECTED, .most = 1, .entry = &editorial_post_rejected_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit posts_withdraw_emits[] = {
    {.kind = EDITORIAL_POST_WITHDRAWN, .most = 1, .entry = &editorial_post_withdrawn_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit posts_stale_emits[] = {
    {.kind = EDITORIAL_POST_STALE, .most = 1, .entry = &editorial_post_stale_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static void posts_posts_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    posts_posts_on_tick(state, head, &event);
}

static const ev_emit posts_schedule_emits[] = {
    {.kind = EDITORIAL_SCHEDULE_CHECKED, .most = 1, .entry = &editorial_schedule_checked_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit posts_pub_due_emits[] = {
    {.kind = EDITORIAL_PUB_DUE_CHECKED, .most = 1, .entry = &editorial_pub_due_checked_entry},
    {.kind = EDITORIAL_REJECTED, .most = 1, .entry = &editorial_rejected_entry},
};

static const ev_emit posts_picture_emits[] = {
    {.kind = EDITORIAL_POST_STALE, .most = POSTS_PICTURE_STALES_MAX, .entry = &editorial_post_stale_entry},
};

static const ev_handler posts_handlers[] = {
    {.kind = EDITORIAL_DRAFT_WANTED, .least = sizeof(editorial_draft_wanted),
     .entry = &editorial_draft_wanted_entry, .handle = posts_thunk_draft_wanted,
     .emits = posts_draft_emits, .emit_count = sizeof posts_draft_emits / sizeof posts_draft_emits[0]},
    {.kind = EDITORIAL_EDIT_WANTED, .least = sizeof(editorial_draft_wanted),
     .entry = &editorial_edit_wanted_entry, .handle = posts_thunk_edit_wanted,
     .emits = posts_draft_emits, .emit_count = sizeof posts_draft_emits / sizeof posts_draft_emits[0]},
    {.kind = EDITORIAL_APPROVE_WANTED, .least = sizeof(editorial_approve_wanted),
     .entry = &editorial_approve_wanted_entry, .handle = posts_thunk_approve_wanted,
     .emits = posts_approve_emits, .emit_count = sizeof posts_approve_emits / sizeof posts_approve_emits[0]},
    {.kind = EDITORIAL_REJECT_WANTED, .least = sizeof(editorial_note_wanted),
     .entry = &editorial_reject_wanted_entry, .handle = posts_thunk_reject_wanted,
     .emits = posts_reject_emits, .emit_count = sizeof posts_reject_emits / sizeof posts_reject_emits[0]},
    {.kind = EDITORIAL_WITHDRAW_WANTED, .least = sizeof(editorial_note_wanted),
     .entry = &editorial_withdraw_wanted_entry, .handle = posts_thunk_withdraw_wanted,
     .emits = posts_withdraw_emits, .emit_count = sizeof posts_withdraw_emits / sizeof posts_withdraw_emits[0]},
    {.kind = EDITORIAL_STALE_WANTED, .least = sizeof(editorial_stale_wanted),
     .entry = &editorial_stale_wanted_entry, .handle = posts_thunk_stale_wanted,
     .emits = posts_stale_emits, .emit_count = sizeof posts_stale_emits / sizeof posts_stale_emits[0]},
    {.kind = EDITORIAL_SCHEDULE_WANTED, .least = sizeof(editorial_schedule_wanted),
     .entry = &editorial_schedule_wanted_entry, .handle = posts_thunk_schedule_wanted,
     .emits = posts_schedule_emits, .emit_count = sizeof posts_schedule_emits / sizeof posts_schedule_emits[0]},
    {.kind = EDITORIAL_PUB_DUE_WANTED, .least = sizeof(editorial_pub_due_wanted),
     .entry = &editorial_pub_due_wanted_entry, .handle = posts_thunk_pub_due_wanted,
     .emits = posts_pub_due_emits, .emit_count = sizeof posts_pub_due_emits / sizeof posts_pub_due_emits[0]},
    {.kind = EDITORIAL_POST_IMAGES_SET, .least = sizeof(editorial_post_images_set),
     .entry = &editorial_post_images_set_entry, .handle = posts_thunk_post_images_set,
     .emits = posts_picture_emits, .emit_count = sizeof posts_picture_emits / sizeof posts_picture_emits[0]},
};

static const ev_read posts_reads[] = {
    {.selector = "editorial.posts", .bytes = sizeof(posts_state)},
    {.selector = "editorial.rules", .bytes = sizeof(rules_state)},
    {.selector = "posting.content", .bytes = sizeof(posting_content_state)},
};

static const ev_fold posts_posts_folds[] = {
    {.kind = EDITORIAL_POST_DRAFTED, .least = sizeof(editorial_post_drafted),
     .entry = &editorial_post_drafted_entry, .fold = posts_posts_thunk_post_drafted},
    {.kind = EDITORIAL_POST_STALE, .least = sizeof(editorial_post_stale),
     .entry = &editorial_post_stale_entry, .fold = posts_posts_thunk_post_stale},
    {.kind = EDITORIAL_POST_APPROVED, .least = sizeof(editorial_post_approved),
     .entry = &editorial_post_approved_entry, .fold = posts_posts_thunk_post_approved},
    {.kind = EDITORIAL_POST_SCHEDULED, .least = sizeof(editorial_post_scheduled),
     .entry = &editorial_post_scheduled_entry, .fold = posts_posts_thunk_post_scheduled},
    {.kind = EDITORIAL_POST_REJECTED, .least = sizeof(editorial_post_rejected),
     .entry = &editorial_post_rejected_entry, .fold = posts_posts_thunk_post_rejected},
    {.kind = EDITORIAL_POST_WITHDRAWN, .least = sizeof(editorial_post_withdrawn),
     .entry = &editorial_post_withdrawn_entry, .fold = posts_posts_thunk_post_withdrawn},
    {.kind = EDITORIAL_POST_IMAGES_SET, .least = sizeof(editorial_post_images_set),
     .entry = &editorial_post_images_set_entry, .fold = posts_posts_thunk_post_images},
    {.kind = EDITORIAL_PUB_LIVE, .least = sizeof(editorial_pub_live),
     .entry = &editorial_pub_live_entry, .fold = posts_posts_thunk_pub_live},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, .least = sizeof(calendar_event_images_set),
     .entry = &calendar_event_images_set_entry, .fold = posts_posts_thunk_event_images},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .least = sizeof(calendar_event_set),
     .entry = &calendar_event_set_entry, .fold = posts_posts_thunk_event_set},
    {.kind = POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, .least = sizeof(calendar_drop_event),
     .entry = &calendar_event_removed_entry, .fold = posts_posts_thunk_event_removed},
    {.kind = EDITORIAL_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = posts_posts_thunk_tick},
};

static const ev_selector posts_selectors[] = {
    {.name = "editorial.posts", .offset = 0, .bytes = sizeof(posts_state), .folds = posts_posts_folds,
     .fold_count = sizeof posts_posts_folds / sizeof posts_posts_folds[0]},
};

const ev_module posts_module = {
    .name = "editorial.posts",
    .handlers = posts_handlers,
    .handler_count = sizeof posts_handlers / sizeof posts_handlers[0],
    .reads = posts_reads,
    .read_count = sizeof posts_reads / sizeof posts_reads[0],
    .selectors = posts_selectors,
    .selector_count = sizeof posts_selectors / sizeof posts_selectors[0],
    .state_bytes = sizeof(posts_state),
    .scratch_bytes = sizeof(posts_scratch),
};

const posts_state *posts_read_posts(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(posts_state));
}

const rules_state *posts_read_rules(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(rules_state));
}

const posting_content_state *posts_read_content(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(posting_content_state));
}

unsigned char *posts_emit_post_drafted(ev_out *out, const editorial_post_drafted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_DRAFTED, EDITORIAL_POST_DRAFTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool posts_emit_post_approved(ev_out *out, const editorial_post_approved *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_APPROVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *posts_emit_post_rejected(ev_out *out, const editorial_post_rejected *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_REJECTED, EDITORIAL_POST_REJECTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *posts_emit_post_withdrawn(ev_out *out, const editorial_post_withdrawn *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_WITHDRAWN, EDITORIAL_POST_WITHDRAWN_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool posts_emit_post_stale(ev_out *out, const editorial_post_stale *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_POST_STALE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool posts_emit_schedule_checked(ev_out *out, const editorial_schedule_wanted *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_SCHEDULE_CHECKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool posts_emit_pub_due_checked(ev_out *out, const editorial_pub_due_wanted *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_PUB_DUE_CHECKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool posts_emit_rejected(ev_out *out, const editorial_rejected *event) {
    unsigned char *payload = ev_reserve(out, EDITORIAL_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
