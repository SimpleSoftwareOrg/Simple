#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_BOOK_POSTS_BOOK_FOLD_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_BOOK_POSTS_BOOK_FOLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/posts_book/posts_book.h"

typedef struct posts_slot {
    size_t index;
    bool found;
} posts_slot;

__attribute__((warn_unused_result)) bool posts_cut_blocks_entry(const posts_entry *entry, const posts_cut_check *check);
__attribute__((warn_unused_result)) bool posts_entry_hash_legacy(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]);

__attribute__((warn_unused_result)) posts_slot posts_find_slot(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) posts_slot posts_find_free(const posts_state *state);
__attribute__((warn_unused_result)) bool posts_entry_hash(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool posts_entry_hash_for(const posts_state *state, size_t slot, uint8_t version,
                                                              uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool posts_approval_intact(const posts_state *state, size_t slot);
__attribute__((warn_unused_result)) size_t posts_find_event_images(const posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]);
void posts_refresh_event_hashes(posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) posting_event_fact posts_event_fact(const ev_head *head, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                                                        posting_event_fact_kind kind);
__attribute__((warn_unused_result)) posts_event_images *posts_row_for_event(posts_state *state, const posting_event_fact *fact);
__attribute__((warn_unused_result)) uint32_t posts_known_end(int64_t end_utc);
void posts_clear_row(posts_state *state, posts_event_images *row);
__attribute__((warn_unused_result)) bool posts_is_old_news(const posts_state *state, const posting_event_fact *fact);
__attribute__((warn_unused_result)) posting_pictures_list posts_pictures_of(const posts_state *state, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posts_apply_post_images(posts_state *state, const editorial_post_images_set *event, ev_bytes tail);

#endif
