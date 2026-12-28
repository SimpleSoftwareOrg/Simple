#include <string.h>

#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_left/posting_left.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/shared/posting_book/posting_book.h"

enum {
    VIEW_LEFT_MAP_SLOTS = 4096,
    VIEW_LEFT_MAP_MASK = VIEW_LEFT_MAP_SLOTS - 1,
    VIEW_LEFT_STATES_OFF = 0,
    VIEW_LEFT_MAP_OFF = POSTING_CONTENT_POSTS_CAP,
    VIEW_LEFT_PUB_OFF = VIEW_LEFT_MAP_OFF + VIEW_LEFT_MAP_SLOTS * 2,
    VIEW_LEFT_OUT_OFF = VIEW_LEFT_PUB_OFF + POSTING_CONTENT_POSTS_CAP * 2,
    VIEW_LEFT_CALLS_OFF = VIEW_LEFT_OUT_OFF + POSTING_CONTENT_POSTS_CAP,
    VIEW_LEFT_USED_BYTES = VIEW_LEFT_CALLS_OFF + POSTING_CONTENT_POSTS_CAP
};

enum { VIEW_CALL_SENDS = 1, VIEW_CALL_DOUBT = 2, VIEW_CALL_BITS = 3, VIEW_CALL_OFFLINE = 2, VIEW_CALL_ONLINE = 16, VIEW_LEFT_ROW = 128, VIEW_LEFT_WORD = 127 };

_Static_assert(VIEW_LEFT_USED_BYTES == POSTING_LEFT_WORK_BYTES, "the caller gives as much room as the index uses");
_Static_assert(POSTING_COLUMNS_STATE_COUNT < VIEW_LEFT_ROW, "a word and the mark of a row fit one byte");
_Static_assert(POSTING_CONTENT_POSTS_CAP < UINT16_MAX && POSTING_CONTENT_PUBS_CAP < UINT16_MAX, "left slots fit u16");

static uint16_t view_left_read_u16(const unsigned char *work, size_t offset) {
    uint16_t value = 0u;
    memcpy(&value, work + offset, sizeof value);
    return value;
}

static void view_left_write_u16(unsigned char *work, size_t offset, uint32_t value) {
    uint16_t packed = (value > UINT16_MAX ? UINT16_MAX : value) & UINT16_MAX;
    memcpy(work + offset, &packed, sizeof packed);
}

static uint32_t view_left_hash(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t part[4];
    uint32_t mixed;
    memcpy(part, post_id, sizeof part);
    mixed = part[0] ^ (part[1] * 0x9E3779B1u) ^ (part[2] * 0x85EBCA77u) ^ (part[3] * 0xC2B2AE3Du);
    mixed ^= mixed >> 16u;
    return mixed & VIEW_LEFT_MAP_MASK;
}

static bool view_left_is_taken_back(const posting_content_post *post) {
    return post->used != 0u && (post->state == EDITORIAL_POST_WITHDRAWN_STATE || post->state == EDITORIAL_POST_REJECTED_STATE);
}

static uint32_t view_left_map_find(const posting_content_state *content, const unsigned char *work,
                                   const uint8_t post_id[EDITORIAL_ID_BYTES], bool *found) {
    uint32_t bucket = view_left_hash(post_id);
    *found = false;
    for (uint32_t step = 0u; step < VIEW_LEFT_MAP_SLOTS; step++) {
        uint16_t entry = view_left_read_u16(work, VIEW_LEFT_MAP_OFF + (size_t)bucket * 2u);
        if (entry == 0u) return bucket;
        if (entry <= POSTING_CONTENT_POSTS_CAP && memcmp(content->posts[entry - 1u].post_id, post_id, EDITORIAL_ID_BYTES) == 0) {
            *found = true;
            return bucket;
        }
        bucket = (bucket + 1u) & VIEW_LEFT_MAP_MASK;
    }
    return VIEW_LEFT_MAP_SLOTS;
}

static void view_left_index_posts(const posting_content_state *content, unsigned char *work) {
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        bool found = false;
        uint32_t bucket;
        if (content->posts[slot].used == 0u) continue;
        bucket = view_left_map_find(content, work, content->posts[slot].post_id, &found);
        if (!found && bucket < VIEW_LEFT_MAP_SLOTS) {
            view_left_write_u16(work, VIEW_LEFT_MAP_OFF + (size_t)bucket * 2u, slot + 1u);
        }
    }
}

static uint8_t view_left_live_out(const posting_content_pub *pub) {
    if (pub->used == 0u || pub->state != EDITORIAL_PUB_LIVE_STATE || pub->is_closed != 0u || pub->is_replaced != 0u) {
        return POSTING_BOOK_OUT_NONE;
    }
    if (pub->deletion == POSTING_BOOK_DELETION_RUNS || pub->deletion == POSTING_BOOK_DELETION_LOST) return POSTING_BOOK_OUT_LEAVING;
    return POSTING_BOOK_OUT_ONLINE;
}

static void view_left_store_best(const posting_content_state *content, unsigned char *work,
                                 uint32_t post_slot, uint32_t pub_slot) {
    const posting_content_pub *pub = &content->pubs[pub_slot];
    const uint8_t out = view_left_live_out(pub);
    const uint16_t prev = view_left_read_u16(work, VIEW_LEFT_PUB_OFF + (size_t)post_slot * 2u);
    const uint8_t prev_out = work[VIEW_LEFT_OUT_OFF + post_slot];
    if (prev != 0u && (out < prev_out || (out == prev_out && pub->revision <= content->pubs[prev - 1u].revision))) return;
    view_left_write_u16(work, VIEW_LEFT_PUB_OFF + (size_t)post_slot * 2u, pub_slot + 1u);
    work[VIEW_LEFT_OUT_OFF + post_slot] = out;
}

static uint32_t view_left_post_slot(const posting_content_state *content, const unsigned char *work, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    bool found = false;
    const uint32_t bucket = view_left_map_find(content, work, post_id, &found);
    if (!found || bucket >= VIEW_LEFT_MAP_SLOTS) return POSTING_CONTENT_POSTS_CAP;
    return (uint32_t)(view_left_read_u16(work, VIEW_LEFT_MAP_OFF + (size_t)bucket * 2u) - 1u);
}

static uint32_t view_left_call_bits(const posting_content_pub *pub, bool is_online) {
    const uint8_t state = posting_sheets_state_of_call(pub, is_online);
    if (state == POSTING_COLUMNS_STATE_SENDING) return VIEW_CALL_SENDS;
    return state == POSTING_COLUMNS_STATE_NOT_SURE ? VIEW_CALL_DOUBT : 0u;
}

static uint32_t view_left_calls(const posting_content_pub *pub) {
    const uint32_t online = pub->state == EDITORIAL_PUB_LIVE_STATE && pub->is_closed == 0u ? VIEW_CALL_ONLINE : 0u;
    return view_left_call_bits(pub, true) | view_left_call_bits(pub, false) << VIEW_CALL_OFFLINE | online;
}

static void view_left_weigh_pub(const posting_content_state *content, unsigned char *work, uint32_t pub_slot) {
    const posting_content_pub *pub = &content->pubs[pub_slot];
    const uint32_t calls = pub->used == 0u ? 0u : view_left_calls(pub);
    const uint32_t post_slot = calls == 0u ? POSTING_CONTENT_POSTS_CAP : view_left_post_slot(content, work, pub->post_id);
    if (post_slot >= POSTING_CONTENT_POSTS_CAP) return;
    work[VIEW_LEFT_CALLS_OFF + post_slot] = (work[VIEW_LEFT_CALLS_OFF + post_slot] | calls) & UINT8_MAX;
    if (view_left_live_out(pub) == POSTING_BOOK_OUT_NONE || pub->channel != content->posts[post_slot].channel) return;
    view_left_store_best(content, work, post_slot, pub_slot);
}

static uint8_t view_left_message(const posting_sheets_viewer *viewer, const unsigned char *work, uint32_t slot,
                                 bool needed) {
    const posting_content_state *content = viewer->goes.content;
    const uint16_t pub_mark = view_left_read_u16(work, VIEW_LEFT_PUB_OFF + (size_t)slot * 2u);
    if (!needed || pub_mark == 0u || pub_mark > POSTING_CONTENT_PUBS_CAP) return POSTING_COLUMNS_STATE_NONE;
    return posting_sheets_state_of_pub(content, &content->pubs[pub_mark - 1u], work[VIEW_LEFT_OUT_OFF + slot], viewer);
}

static uint8_t view_left_word(const unsigned char *work, uint32_t slot, uint8_t message, bool is_taken_back) {
    const uint32_t marks = work[VIEW_LEFT_CALLS_OFF + slot];
    const uint32_t calls = (marks & VIEW_CALL_ONLINE) != 0u ? marks : marks >> VIEW_CALL_OFFLINE;
    if ((calls & VIEW_CALL_SENDS) != 0u) return POSTING_COLUMNS_STATE_SENDING;
    if ((calls & VIEW_CALL_DOUBT) != 0u || message == POSTING_COLUMNS_STATE_NOT_SURE) return POSTING_COLUMNS_STATE_NOT_SURE;
    return is_taken_back ? message : POSTING_COLUMNS_STATE_NONE;
}

static uint32_t view_left_finish(const posting_sheets_viewer *viewer, unsigned char *work) {
    const posting_content_state *content = viewer->goes.content;
    uint32_t count = 0u;
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const bool is_taken_back = view_left_is_taken_back(&content->posts[slot]);
        const uint8_t out = work[VIEW_LEFT_OUT_OFF + slot];
        const bool needed = is_taken_back || out == POSTING_BOOK_OUT_LEAVING;
        const uint8_t message = view_left_message(viewer, work, slot, needed);
        const bool is_left = is_taken_back && (message == POSTING_COLUMNS_STATE_STILL_ONLINE || message == POSTING_COLUMNS_STATE_NOT_SURE);
        work[VIEW_LEFT_STATES_OFF + slot] = view_left_word(work, slot, message, is_taken_back) | (is_left ? VIEW_LEFT_ROW : 0);
        count += is_left ? 1u : 0u;
    }
    return count;
}

void posting_left_init(const posting_sheets_viewer *viewer, unsigned char *work, posting_left_index *left) {
    *left = (posting_left_index){0};
    if (viewer == NULL || viewer->goes.content == NULL || work == NULL) return;
    memset(work, 0, POSTING_LEFT_WORK_BYTES);
    view_left_index_posts(viewer->goes.content, work);
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_PUBS_CAP; slot++) view_left_weigh_pub(viewer->goes.content, work, slot);
    *left = (posting_left_index){.viewer = viewer, .work = work, .count = view_left_finish(viewer, work)};
}

static uint8_t view_left_state_of(const posting_left_index *left, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot;
    if (left->viewer == NULL) return POSTING_COLUMNS_STATE_NONE;
    slot = view_left_post_slot(left->viewer->goes.content, left->work, post_id);
    return slot < POSTING_CONTENT_POSTS_CAP ? left->work[VIEW_LEFT_STATES_OFF + slot] : POSTING_COLUMNS_STATE_NONE;
}

uint8_t posting_left_word(const posting_left_index *left, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t state) {
    const uint8_t word = view_left_state_of(left, post_id) & VIEW_LEFT_WORD;
    return word == POSTING_COLUMNS_STATE_NONE ? state : word;
}

bool posting_left_skip(const void *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return (view_left_state_of(ctx, post_id) & VIEW_LEFT_ROW) != 0u;
}

bool posting_left_key(const posting_left_index *left, uint32_t slot, posting_order_key *key) {
    const uint8_t state = left->work[VIEW_LEFT_STATES_OFF + slot];
    if ((state & VIEW_LEFT_ROW) == 0u) return false;
    *key = (posting_order_key){.rank = (state & VIEW_LEFT_WORD) == POSTING_COLUMNS_STATE_NOT_SURE ? -POSTING_ORDER_ENDED : 0,
                               .stamp = (int64_t)slot, .slot = slot, .kind = POSTING_PAGE_ROW_LEFT, .active = 1u};
    memcpy(key->item_id, left->viewer->goes.content->posts[slot].post_id, EDITORIAL_ID_BYTES);
    return true;
}
