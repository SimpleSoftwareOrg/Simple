#include "systems/posting/shared/posting_book/posting_book.h"

#include <string.h>

static const uint32_t BOOK_NONE = UINT32_MAX;

static bool same_id(const uint8_t left[POSTING_BOOK_ID_BYTES], const uint8_t right[POSTING_BOOK_ID_BYTES]) {
    return memcmp(left, right, POSTING_BOOK_ID_BYTES) == 0;
}

static bool post_is_pinned(const posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        if (pubs[slot].used != 0 && pubs[slot].is_final == 0 && same_id(pubs[slot].post_id, post_id)) return true;
    }
    return false;
}

uint32_t posting_book_find_post(const posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_POSTS; slot++) {
        if (posts[slot].used != 0 && same_id(posts[slot].post_id, post_id)) return slot;
    }
    return BOOK_NONE;
}

static bool post_is_over(const posting_book_post *post) {
    return post->state == POSTING_BOOK_POST_STALE || post->state == POSTING_BOOK_POST_REJECTED ||
           post->state == POSTING_BOOK_POST_WITHDRAWN;
}

static uint32_t oldest_post(const posting_book_post *posts, const posting_book_pub *pubs, bool over_only) {
    uint32_t best = BOOK_NONE;
    uint64_t best_order = UINT64_MAX;
    for (uint32_t slot = 0; slot < POSTING_BOOK_POSTS; slot++) {
        const posting_book_post *post = &posts[slot];
        if (post->used == 0 || (over_only && !post_is_over(post))) continue;
        if (post_is_pinned(pubs, post->post_id) || post->order >= best_order) continue;
        best_order = post->order;
        best = slot;
    }
    return best;
}

uint32_t posting_book_place_post(const posting_book_post *posts, const posting_book_pub *pubs,
                                 const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    uint32_t place = posting_book_find_post(posts, post_id);
    if (place != BOOK_NONE) return place;
    for (uint32_t slot = 0; slot < POSTING_BOOK_POSTS; slot++) {
        if (posts[slot].used == 0) return slot;
    }
    place = oldest_post(posts, pubs, true);
    return place != BOOK_NONE ? place : oldest_post(posts, pubs, false);
}

uint32_t posting_book_find_pub(const posting_book_pub *pubs, const uint8_t pub_id[POSTING_BOOK_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        if (pubs[slot].used != 0 && same_id(pubs[slot].pub_id, pub_id)) return slot;
    }
    return BOOK_NONE;
}

static uint32_t oldest_pub(const posting_book_pub *pubs, bool failed_only) {
    uint32_t best = BOOK_NONE;
    uint64_t best_order = UINT64_MAX;
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &pubs[slot];
        if (pub->used == 0 || pub->is_final == 0) continue;
        if ((failed_only && pub->state != POSTING_BOOK_PUB_FAILED) || pub->final_order >= best_order) continue;
        best_order = pub->final_order;
        best = slot;
    }
    return best;
}

uint32_t posting_book_place_pub(const posting_book_pub *pubs, const uint8_t pub_id[POSTING_BOOK_ID_BYTES]) {
    uint32_t place = posting_book_find_pub(pubs, pub_id);
    if (place != BOOK_NONE) return place;
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        if (pubs[slot].used == 0) return slot;
    }
    place = oldest_pub(pubs, true);
    return place != BOOK_NONE ? place : oldest_pub(pubs, false);
}

void posting_book_start_revision(posting_book_post *post, const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    posting_content_button approved = post->approved_button;
    uint8_t known = post->button_known;
    uint8_t earlier_why = post->earlier_why;
    posting_route_setup setup = post->setup;
    uint8_t older_live = post->older_live != 0 ? post->older_live : post->is_live;
    uint8_t live_picture = post->live_picture;
    bool same = post->used != 0 && memcmp(post->post_id, post_id, POSTING_BOOK_ID_BYTES) == 0;
    memset(post, 0, sizeof *post);
    if (!same) return;
    post->older_live = older_live;
    post->earlier_why = earlier_why;
    post->live_picture = live_picture;
    post->approved_button = approved;
    post->button_known = known;
    post->setup = setup;
}
