#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_SRC_POSTS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_SRC_POSTS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/posts/posts.h"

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
bool posts_valid_images(const char images[EDITORIAL_IMAGES_BYTES], uint8_t image_count);
bool posts_valid_draft_fields(const editorial_post_drafted *draft, const char *text, uint8_t *reason);
bool posts_reject_with(editorial_rejected *rejected, const uint8_t subject[EDITORIAL_ID_BYTES], uint8_t reason);

bool posts_can_draft(uint8_t state, uint8_t actor);
bool posts_can_stale(uint8_t state, uint8_t actor);
bool posts_can_approve(uint8_t state, uint8_t actor);
bool posts_can_reject(uint8_t state, uint8_t actor);
bool posts_can_withdraw(uint8_t state, uint8_t actor);
bool posts_can_schedule(uint8_t state, uint8_t actor);

posts_slot posts_find_slot(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
posts_slot posts_find_free(const posts_state *state);
bool posts_entry_hash(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]);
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

#endif
