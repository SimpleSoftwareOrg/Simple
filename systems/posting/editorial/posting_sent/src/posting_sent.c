#include <string.h>

#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/posting_sent/posting_sent.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"

_Static_assert(POSTING_SENT_MAP_SLOTS >= 2 * POSTS_CAP, "half of the buckets stay empty");
_Static_assert(POSTS_CAP < UINT16_MAX, "a slot and one fit a bucket");

enum { POSTING_SENT_DONE = POSTING_SENT_MARK_LIVE | POSTING_SENT_MARK_ONLINE | POSTING_SENT_MARK_TEXT };

static const uint32_t POSTING_SENT_FNV1A_START = 2166136261u;
static const uint32_t POSTING_SENT_FNV1A_PRIME = 16777619u;

static uint32_t posting_sent_bucket_of(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t hash = POSTING_SENT_FNV1A_START;
    for (uint32_t index = 0u; index < EDITORIAL_ID_BYTES; index++) hash = (hash ^ post_id[index]) * POSTING_SENT_FNV1A_PRIME;
    return hash % POSTING_SENT_MAP_SLOTS;
}

static uint32_t posting_sent_find_bucket(const posting_sent_room *room, const posts_state *posts,
                                         const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t bucket = posting_sent_bucket_of(post_id);
    for (uint32_t step = 0u; step < POSTING_SENT_MAP_SLOTS; step++) {
        const uint32_t held = room->post_map[bucket];
        if (held == 0u || memcmp(posts->entries[held - 1u].post_id, post_id, EDITORIAL_ID_BYTES) == 0) return bucket;
        bucket = (bucket + 1u) % POSTING_SENT_MAP_SLOTS;
    }
    return POSTING_SENT_MAP_SLOTS;
}

static uint32_t posting_sent_post_slot(const posting_sent_room *room, const posts_state *posts,
                                       const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t bucket = posting_sent_find_bucket(room, posts, post_id);
    if (bucket >= POSTING_SENT_MAP_SLOTS || room->post_map[bucket] == 0u) return POSTS_CAP;
    return room->post_map[bucket] - 1u;
}

static void posting_sent_index_posts(posting_sent_room *room, const posts_state *posts) {
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        uint32_t bucket;
        if (!posts_valid_state(posts->entries[slot].state)) continue;
        bucket = posting_sent_find_bucket(room, posts, posts->entries[slot].post_id);
        if (bucket < POSTING_SENT_MAP_SLOTS && room->post_map[bucket] == 0u) room->post_map[bucket] = (slot + 1u) & UINT16_MAX;
    }
}

static void posting_sent_mark_post(posting_sent_room *room, uint32_t post_slot, uint8_t mark) {
    if (post_slot < POSTS_CAP) room->post_marks[post_slot] |= mark;
}

static void posting_sent_mark_pubs(posting_sent_room *room, const post_known_books *books) {
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *record = publications_at(books->pubs, slot);
        uint32_t post_slot;
        if (record == NULL || record->state != EDITORIAL_PUB_LIVE_STATE) continue;
        room->pub_marks[slot] |= POSTING_SENT_MARK_LIVE;
        post_slot = posting_sent_post_slot(room, books->posts, record->post_id);
        if (post_slot >= POSTS_CAP || books->posts->entries[post_slot].revision != record->revision) continue;
        if (books->posts->entries[post_slot].channel == record->channel) posting_sent_mark_post(room, post_slot, POSTING_SENT_MARK_LIVE);
    }
}

static void posting_sent_mark_online(posting_sent_room *room, const post_known_books *books) {
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &books->content->pubs[slot];
        uint32_t post_slot;
        if (pub->used == 0u || pub->state != EDITORIAL_PUB_LIVE_STATE) continue;
        post_slot = posting_sent_post_slot(room, books->posts, pub->post_id);
        if (post_slot >= POSTS_CAP || books->posts->entries[post_slot].revision != pub->revision) continue;
        if (books->posts->entries[post_slot].channel == pub->channel) posting_sent_mark_post(room, post_slot, POSTING_SENT_MARK_ONLINE);
    }
}

static void posting_sent_mark_texts(posting_sent_room *room, const post_known_books *books) {
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_content_post *post = &books->content->posts[slot];
        uint32_t post_slot;
        if (post->used == 0u || post->is_live == 0u || post->state != EDITORIAL_POST_SCHEDULED_STATE) continue;
        post_slot = posting_sent_post_slot(room, books->posts, post->post_id);
        if (post_slot >= POSTS_CAP || books->posts->entries[post_slot].revision != post->revision) continue;
        if (books->posts->entries[post_slot].channel == post->channel) posting_sent_mark_post(room, post_slot, POSTING_SENT_MARK_TEXT);
    }
}

static void posting_sent_name_pub(posting_sent_room *room, const publications_book *pubs, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *record = publications_by_id(pubs, pub_id);
    if (record != NULL) room->pub_marks[record - pubs->records] |= POSTING_SENT_MARK_NAMED;
}

static void posting_sent_mark_alerts(posting_sent_room *room, const post_known_books *books) {
    for (uint32_t slot = 0u; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &books->alerts->records[slot];
        if (record->active == 0u) continue;
        posting_sent_mark_post(room, posting_sent_post_slot(room, books->posts, record->post_id), POSTING_SENT_MARK_NAMED);
        posting_sent_mark_post(room, posting_sent_post_slot(room, books->posts, record->subject), POSTING_SENT_MARK_NAMED);
        posting_sent_name_pub(room, books->pubs, record->subject);
    }
}

static void posting_sent_mark_follow(posting_sent_room *room, const post_known_books *books) {
    const uint32_t actions = pub_follow_count(books->follow);
    const uint32_t marks = pub_follow_mark_count(books->follow);
    for (uint32_t slot = 0u; slot < actions; slot++) posting_sent_name_pub(room, books->pubs, books->follow->actions[slot].pub_id);
    for (uint32_t slot = 0u; slot < marks; slot++) posting_sent_name_pub(room, books->pubs, books->follow->marks[slot].pub_id);
}

static bool posting_sent_has_books(const post_known_books *books) {
    if (books == NULL || books->posts == NULL || books->pubs == NULL) return false;
    return books->content != NULL && books->alerts != NULL && books->follow != NULL;
}

void posting_sent_fill(posting_sent_room *room, const post_known_books *books) {
    if (room == NULL) return;
    memset(room, 0, sizeof *room);
    if (!posting_sent_has_books(books)) return;
    posting_sent_index_posts(room, books->posts);
    posting_sent_mark_pubs(room, books);
    posting_sent_mark_online(room, books);
    posting_sent_mark_texts(room, books);
    posting_sent_mark_alerts(room, books);
    posting_sent_mark_follow(room, books);
}

void posting_sent_note_open_plan(posting_sent_room *room, const posts_state *posts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (room == NULL || posts == NULL || post_id == NULL) return;
    posting_sent_mark_post(room, posting_sent_post_slot(room, posts, post_id), POSTING_SENT_MARK_NAMED);
}

bool posting_sent_is_finished(const posting_sent_room *room, const posts_state *posts, uint32_t post_slot) {
    const posts_entry *entry;
    if (room == NULL || posts == NULL || post_slot >= POSTS_CAP || room->post_marks[post_slot] != POSTING_SENT_DONE) return false;
    entry = &posts->entries[post_slot];
    return entry->state == EDITORIAL_POST_SCHEDULED_STATE && posts_wish_beside(entry, entry->revision) != POSTS_WISH_NEWER;
}

bool posting_sent_pub_is_finished(const posting_sent_room *room, uint32_t pub_slot) {
    return room != NULL && pub_slot < PUBLICATIONS_CAP && room->pub_marks[pub_slot] == POSTING_SENT_MARK_LIVE;
}
