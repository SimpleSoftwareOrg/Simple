#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_SRC_POSTS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_SRC_POSTS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct posts_scratch {
    posts_draft_req draft_req;
    editorial_post_drafted draft_fact;
    editorial_rejected rejected;
    rules_text_answer text_answer;
    posting_content_approval approval;
} posts_scratch;

typedef struct posts_slot {
    size_t index;
    bool found;
} posts_slot;

typedef struct posts_cursor {
    int64_t created_us;
    uint64_t created_seq;
    size_t slot;
    bool active;
} posts_cursor;

bool posts_cut_blocks_entry(const posts_entry *entry, const posts_cut_check *check);
bool posts_entry_hash_legacy(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]);
void posts_resolve_image_urls(const posts_state *state, const posts_entry *entry,
                              core_str_t urls[EDITORIAL_IMAGES_MAX]);
size_t posts_find_event_images(const posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]);
void posts_refresh_event_hashes(posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]);
posting_event_fact posts_event_fact(const ev_head *head, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                    posting_event_fact_kind kind);
posts_event_images *posts_row_for_event(posts_state *state, const posting_event_fact *fact);
uint32_t posts_known_end(int64_t end_utc);
void posts_clear_row(posts_state *state, posts_event_images *row);
bool posts_is_old_news(const posts_state *state, const posting_event_fact *fact);
bool posts_fold_calendar(posts_state *state, const ev_head *head, const unsigned char *payload);
void posts_posts_on_event_set(posts_state *state, const ev_head *head, const calendar_event_set *event);
void posts_posts_on_event_removed(posts_state *state, const ev_head *head, const calendar_drop_event *event);
void posts_posts_on_tick(posts_state *state, const ev_head *head, const clock_tick *event);
bool posts_fold_event_images(posts_state *state, const ev_head *head, const unsigned char *payload);
void posts_posts_on_event_images(posts_state *state, const ev_head *head,
                                 const calendar_event_images_set *event, ev_bytes tail);
bool posts_fold_post_images(posts_state *state, const ev_head *head, const unsigned char *payload);
void posts_posts_on_post_images(posts_state *state, const ev_head *head, const editorial_post_images_set *event,
                                ev_bytes tail);
void posts_posts_on_pub_live(posts_state *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail);

posts_slot posts_find_slot(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
posts_slot posts_find_free(const posts_state *state);
bool posts_entry_hash(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]);
bool posts_entry_hash_for(const posts_state *state, size_t slot, uint8_t version,
                          uint8_t out[EDITORIAL_HASH_BYTES]);
bool posts_approval_intact(const posts_state *state, size_t slot);
bool posts_after_cursor(const posts_entry *entry, size_t slot, const posts_cursor *cursor);
bool posts_before_entry(const posts_entry *left, size_t left_slot, const posts_entry *right, size_t right_slot);

void posts_posts_on_post_drafted(posts_state *state, const ev_head *head, const editorial_post_drafted *event,
                                 ev_bytes tail);
void posts_posts_on_post_stale(posts_state *state, const ev_head *head, const editorial_post_stale *event);
void posts_posts_on_post_approved(posts_state *state, const ev_head *head, const editorial_post_approved *event);
void posts_posts_on_post_scheduled(posts_state *state, const ev_head *head, const editorial_post_scheduled *event);
void posts_posts_on_post_rejected(posts_state *state, const ev_head *head, const editorial_post_rejected *event,
                                  ev_bytes tail);
void posts_posts_on_post_withdrawn(posts_state *state, const ev_head *head, const editorial_post_withdrawn *event,
                                   ev_bytes tail);

const posts_state *posts_read_posts(const ev_view *view);
const rules_state *posts_read_rules(const ev_view *view);
const posting_content_state *posts_read_content(const ev_view *view);
unsigned char *posts_emit_post_drafted(ev_out *out, const editorial_post_drafted *event, uint32_t tail_bytes);
bool posts_emit_post_approved(ev_out *out, const editorial_post_approved *event);
unsigned char *posts_emit_post_rejected(ev_out *out, const editorial_post_rejected *event, uint32_t tail_bytes);
unsigned char *posts_emit_post_withdrawn(ev_out *out, const editorial_post_withdrawn *event, uint32_t tail_bytes);
bool posts_emit_post_stale(ev_out *out, const editorial_post_stale *event);
bool posts_emit_schedule_checked(ev_out *out, const editorial_schedule_wanted *event);
bool posts_emit_pub_due_checked(ev_out *out, const editorial_pub_due_wanted *event);
bool posts_emit_rejected(ev_out *out, const editorial_rejected *event);

void posts_on_draft_wanted(const ev_view *view, const ev_head *head, const editorial_draft_wanted *event, ev_out *out);
void posts_on_edit_wanted(const ev_view *view, const ev_head *head, const editorial_draft_wanted *event, ev_out *out);
void posts_on_approve_wanted(const ev_view *view, const ev_head *head, const editorial_approve_wanted *event,
                             ev_out *out);
void posts_on_reject_wanted(const ev_view *view, const ev_head *head, const editorial_note_wanted *event, ev_out *out);
void posts_on_withdraw_wanted(const ev_view *view, const ev_head *head, const editorial_note_wanted *event,
                              ev_out *out);
void posts_on_stale_wanted(const ev_view *view, const ev_head *head, const editorial_stale_wanted *event, ev_out *out);
void posts_on_schedule_wanted(const ev_view *view, const ev_head *head, const editorial_schedule_wanted *event,
                              ev_out *out);
void posts_on_pub_due_wanted(const ev_view *view, const ev_head *head, const editorial_pub_due_wanted *event,
                             ev_out *out);
void posts_on_post_images_set(const ev_view *view, const ev_head *head, const editorial_post_images_set *event, ev_out *out);

#endif
