#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_SRC_POSTS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_SRC_POSTS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

typedef struct posts_scratch {
    posts_draft_req draft_req;
    editorial_post_drafted draft_fact;
    editorial_rejected rejected;
    rules_text_answer text_answer;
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

bool posts_is_zero(const void *bytes, size_t len);
bool posts_valid_state(uint8_t state);
bool posts_valid_lang(const char lang[EDITORIAL_LANG_BYTES]);
bool posts_valid_image_char(unsigned char byte);
bool posts_valid_images(const char images[EDITORIAL_IMAGES_BYTES], uint8_t image_count);
bool posts_valid_draft_fields(const editorial_post_drafted *draft, const char *text, uint8_t *reason);
bool posts_reject_with(editorial_rejected *rejected, const uint8_t subject[EDITORIAL_ID_BYTES], uint8_t reason);
bool posts_cut_blocks_entry(const posts_entry *entry, const posts_cut_check *check);
bool posts_content_hash_legacy(const posts_content_ref *content, uint8_t out[EDITORIAL_HASH_BYTES]);
bool posts_entry_hash_legacy(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]);
void posts_resolve_image_urls(const posts_state *state, const posts_entry *entry,
                              core_str_t urls[EDITORIAL_IMAGES_MAX]);
bool posts_fold_event_images(posts_state *state, const ev_head *head, const unsigned char *payload);
void posts_posts_on_event_images(posts_state *state, const ev_head *head,
                                 const calendar_event_images_set *event, ev_bytes tail);

bool posts_can_draft(uint8_t state, uint8_t actor);
bool posts_can_stale(uint8_t state, uint8_t actor);
bool posts_can_approve(uint8_t state, uint8_t actor);
bool posts_can_reject(uint8_t state, uint8_t actor);
bool posts_can_withdraw(uint8_t state, uint8_t actor);
bool posts_can_schedule(uint8_t state, uint8_t actor);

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

#endif
