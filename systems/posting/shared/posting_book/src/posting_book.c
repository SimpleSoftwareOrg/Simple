#include "systems/posting/shared/posting_book/posting_book.h"

#include <string.h>

static const uint32_t BOOK_NONE = UINT32_MAX;

static bool same_id(const uint8_t left[POSTING_BOOK_ID_BYTES], const uint8_t right[POSTING_BOOK_ID_BYTES]) {
    return memcmp(left, right, POSTING_BOOK_ID_BYTES) == 0;
}

static uint64_t posting_book_prefix_of(const uint8_t ident[POSTING_BOOK_ID_BYTES]) {
    uint64_t prefix = 0;
    memcpy(&prefix, ident, sizeof prefix);
    return prefix;
}

uint32_t posting_book_find_post(const posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    const uint64_t wanted = posting_book_prefix_of(post_id);
    for (uint32_t slot = 0; slot < POSTING_BOOK_POSTS; slot++) {
        const posting_book_post *post = &posts[slot];
        if (posting_book_prefix_of(post->post_id) != wanted) continue;
        if (post->used != 0 && same_id(post->post_id, post_id)) return slot;
    }
    return BOOK_NONE;
}

uint32_t posting_book_find_revision(const posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES], uint32_t revision) {
    uint32_t slot = posting_book_find_post(posts, post_id);
    return slot != BOOK_NONE && posts[slot].revision == revision ? slot : BOOK_NONE;
}

uint32_t posting_book_place_post(const posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    const uint32_t place = posting_book_find_post(posts, post_id);
    for (uint32_t slot = 0; place == BOOK_NONE && slot < POSTING_BOOK_POSTS; slot++) {
        if (posts[slot].used == 0) return slot;
    }
    return place;
}

uint32_t posting_book_find_pub(const posting_book_pub *pubs, const uint8_t pub_id[POSTING_BOOK_ID_BYTES]) {
    const uint64_t wanted = posting_book_prefix_of(pub_id);
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &pubs[slot];
        if (posting_book_prefix_of(pub->pub_id) != wanted) continue;
        if (pub->used != 0 && same_id(pub->pub_id, pub_id)) return slot;
    }
    return BOOK_NONE;
}

uint32_t posting_book_place_pub(const posting_book_pub *pubs, const uint8_t pub_id[POSTING_BOOK_ID_BYTES]) {
    const uint32_t place = posting_book_find_pub(pubs, pub_id);
    for (uint32_t slot = 0; place == BOOK_NONE && slot < POSTING_BOOK_PUBS; slot++) {
        if (pubs[slot].used == 0) return slot;
    }
    return place;
}

typedef struct book_marks {
    uint8_t older_live;
    uint8_t earlier_why;
    uint8_t live_picture;
    uint8_t sent_again;
    uint8_t button_known;
    uint8_t names_lost;
} book_marks;

static uint8_t older_mark(const posting_book_post *post) {
    if (post->is_live != 0 && post->older_live == POSTING_BOOK_LIVE_LEAVING) return 1;
    return post->older_live != 0 ? post->older_live : post->is_live;
}

static book_marks book_marks_of(const posting_book_post *post) {
    return (book_marks){.older_live = older_mark(post),
                        .earlier_why = post->earlier_why,
                        .live_picture = post->live_picture,
                        .sent_again = post->sent_again,
                        .button_known = post->button_known,
                        .names_lost = post->names_lost};
}

static void book_put_marks(posting_book_post *post, const book_marks *marks) {
    post->older_live = marks->older_live;
    post->earlier_why = marks->earlier_why;
    post->live_picture = marks->live_picture;
    post->sent_again = marks->sent_again;
    post->button_known = marks->button_known;
    post->names_lost = marks->names_lost;
}

void posting_book_start_revision(posting_book_post *post, const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    posting_content_button approved = post->approved_button;
    posting_route_setup setup = post->setup;
    book_marks marks = book_marks_of(post);
    bool same = post->used != 0 && memcmp(post->post_id, post_id, POSTING_BOOK_ID_BYTES) == 0;
    memset(post, 0, sizeof *post);
    if (!same) return;
    book_put_marks(post, &marks);
    post->approved_button = approved;
    post->setup = setup;
}

static bool may_have_left(const posting_book_pub *pub) {
    if (pub->state == POSTING_BOOK_PUB_DUE) return pub->is_answered != 0;
    return pub->state == POSTING_BOOK_PUB_IN_FLIGHT && (pub->is_answered != 0 || pub->mode == POSTING_BOOK_MODE_DESK);
}

bool posting_book_is_unclear(const posting_book_pub *pub, bool with_answer) {
    if (pub->used == 0 || pub->due_utc == 0) return false;
    if (with_answer && may_have_left(pub)) return true;
    if (pub->state == POSTING_BOOK_PUB_UNKNOWN) return true;
    return pub->state == POSTING_BOOK_PUB_WAITS && pub->wait_reason == POSTING_BOOK_WAIT_UNKNOWN;
}

const uint8_t *posting_book_other_send(const posting_book_pub *pubs, const posting_book_send *send) {
    const uint64_t wanted = posting_book_prefix_of(send->post_id);
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &pubs[slot];
        if (posting_book_prefix_of(pub->post_id) != wanted) continue;
        if (!posting_book_is_unclear(pub, send->with_answer != 0) || pub->revision == send->revision) continue;
        if (same_id(pub->post_id, send->post_id)) return pub->pub_id;
    }
    return NULL;
}

static bool is_open(const posting_book_pub *pub) {
    return pub->state == POSTING_BOOK_PUB_DUE || pub->state == POSTING_BOOK_PUB_IN_FLIGHT;
}

bool posting_book_is_being_sent(const posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES], uint32_t own_revision) {
    const uint64_t wanted = posting_book_prefix_of(post_id);
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &pubs[slot];
        if (posting_book_prefix_of(pub->post_id) != wanted) continue;
        if (pub->used == 0 || pub->mode != POSTING_BOOK_MODE_API || pub->sent.withdrawn_for != 0) continue;
        if (pub->revision == own_revision || pub->sent.has_left == 0 || !is_open(pub)) continue;
        if (same_id(pub->post_id, post_id)) return true;
    }
    return false;
}

static bool is_under_way(const posting_book_pub *pub) {
    if (pub->state == POSTING_BOOK_PUB_IN_FLIGHT && pub->mode == POSTING_BOOK_MODE_DESK) return true;
    return pub->sent.is_under_way != 0 && is_open(pub);
}

bool posting_book_withdrawn_send(const posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES], uint32_t revision) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &pubs[slot];
        if (pub->used == 0 || pub->sent.withdrawn_for == 0 || !is_under_way(pub)) continue;
        if (pub->revision < revision && same_id(pub->post_id, post_id)) return true;
    }
    return false;
}

const posting_book_pub *posting_book_online(const posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    const uint64_t wanted = posting_book_prefix_of(post_id);
    const posting_book_pub *newest = NULL;
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &pubs[slot];
        if (posting_book_prefix_of(pub->post_id) != wanted) continue;
        if (pub->used == 0 || pub->state != POSTING_BOOK_PUB_LIVE || pub->is_closed != 0) continue;
        if (!same_id(pub->post_id, post_id) || (newest != NULL && newest->revision >= pub->revision)) continue;
        newest = pub;
    }
    return newest;
}

const posting_book_sent *posting_book_sent_online(const posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES]) {
    const posting_book_pub *online = posting_book_online(pubs, post_id);
    return online == NULL ? NULL : &online->sent;
}

static bool has_its_number(const posting_book_pub *pub) {
    return pub->remote_id_bytes != 0 && pub->is_unnumbered == 0;
}

const uint8_t *posting_book_without_number(const posting_book_pub *pubs, const posting_book_post *post) {
    const posting_book_pub *online;
    if (post->state != POSTING_BOOK_POST_DRAFT && post->state != POSTING_BOOK_POST_STALE) return NULL;
    online = posting_book_online(pubs, post->post_id);
    if (online == NULL || online->mode != POSTING_BOOK_MODE_API || has_its_number(online)) return NULL;
    return online->pub_id;
}

const posting_book_pub *posting_book_message_of(const posting_book_pub *pubs, const posting_book_pub *pub) {
    const posting_book_pub *best = NULL;
    if (pub->remote_id_bytes > 0) return pub;
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *other = &pubs[slot];
        if (other->used == 0 || other->remote_id_bytes == 0 || other->channel != pub->channel) continue;
        if (!same_id(other->post_id, pub->post_id) || (best != NULL && other->order <= best->order)) continue;
        best = other;
    }
    return best;
}

const posting_route_ids *posting_book_sent_place(const posting_book_pub *pub) {
    return pub == NULL || (pub->sent.known & POSTING_BOOK_SENT_PLACE) == 0 ? NULL : &pub->sent.place;
}

posting_book_counts posting_book_count(const posting_book_post *posts, const posting_book_pub *pubs) {
    posting_book_counts counts = {0};
    for (uint32_t slot = 0; slot < POSTING_BOOK_POSTS; slot++) {
        if (posts[slot].used != 0) counts.posts_used++;
    }
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        if (pubs[slot].used == 0) continue;
        counts.pubs_used++;
        if (pubs[slot].is_final != 0) counts.pubs_final++;
    }
    return counts;
}

void posting_book_note_live(posting_book_post *posts, const posting_book_pub *pub) {
    uint32_t slot = posting_book_find_post(posts, pub->post_id);
    if (slot == BOOK_NONE) return;
    if (pub->is_final != 0 && posts[slot].older_live == POSTING_BOOK_LIVE_LEAVING) return;
    posts[slot].live_picture = pub->has_picture;
    if (pub->revision >= posts[slot].revision) posts[slot].is_live = 1;
    else if (posts[slot].older_live == 0) posts[slot].older_live = 1;
}

void posting_book_set_number(posting_book_pub *pub, const void *number, uint16_t number_bytes) {
    if (number_bytes > POSTING_BOOK_REMOTE_ID_MAX) return;
    memset(pub->remote_id, 0, sizeof pub->remote_id);
    pub->remote_id_bytes = number_bytes;
    if (number_bytes > 0) memcpy(pub->remote_id, number, number_bytes);
}

bool posting_book_is_looked_for(uint8_t pub_state, uint8_t mode) {
    return pub_state == POSTING_BOOK_PUB_UNKNOWN && mode == POSTING_BOOK_MODE_API;
}
