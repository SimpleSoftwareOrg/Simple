#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_PICK_POSTING_PICK_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_PICK_POSTING_PICK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_left/posting_left.h"
#include "systems/posting/editorial/posting_order/posting_order.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/publications_book/publications_book.h"

typedef struct posting_pick_lists {
    const posts_state *posts;
    const publications_book *pubs;
    const int64_t *post_rank;
    const int64_t *pub_rank;
    const uint8_t *post_waits;
    posting_order_pages *pages;
    uint64_t *looked_at;
} posting_pick_lists;

typedef struct posting_pick_target {
    const posting_left_index *left;
    posting_order_key *chosen;
    size_t offset;
    size_t total;
    uint32_t rows;
    uint32_t first_rows;
} posting_pick_target;

__attribute__((warn_unused_result)) uint32_t posting_pick_batch(size_t left);
__attribute__((warn_unused_result)) uint32_t posting_pick_fill(const posting_pick_lists *lists, const posting_order_key *cursor, uint32_t wanted);
__attribute__((warn_unused_result)) bool posting_pick_skip(const posting_pick_lists *lists, size_t offset, posting_order_key *cursor);
__attribute__((warn_unused_result)) uint32_t posting_pick_select(const posting_pick_lists *lists, const uint8_t *after, posting_pick_target *target);

#endif
