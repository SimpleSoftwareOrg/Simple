#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_BOOK_SRC_POSTS_BOOK_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_BOOK_SRC_POSTS_BOOK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/posts_book/posts_book_fold.h"

typedef struct posts_cursor {
    int64_t created_us;
    uint64_t created_seq;
    size_t slot;
    bool active;
} posts_cursor;

void posts_resolve_image_urls(const posts_state *state, const posts_entry *entry,
                              core_str_t urls[EDITORIAL_IMAGES_MAX]);
__attribute__((warn_unused_result)) bool posts_after_cursor(const posts_entry *entry, size_t slot, const posts_cursor *cursor);
__attribute__((warn_unused_result)) bool posts_before_entry(const posts_entry *left, size_t left_slot, const posts_entry *right, size_t right_slot);

#endif
