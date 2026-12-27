#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

enum {
    VIEW_LEFT_MAP_SLOTS = 4096,
    VIEW_LEFT_MAP_MASK = VIEW_LEFT_MAP_SLOTS - 1,
    VIEW_LEFT_STATES_OFF = 0,
    VIEW_LEFT_MAP_OFF = POSTING_CONTENT_POSTS_CAP,
    VIEW_LEFT_PUB_OFF = VIEW_LEFT_MAP_OFF + VIEW_LEFT_MAP_SLOTS * 2,
    VIEW_LEFT_OUT_OFF = VIEW_LEFT_PUB_OFF + POSTING_CONTENT_POSTS_CAP * 2,
    VIEW_LEFT_WORK_BYTES = VIEW_LEFT_OUT_OFF + POSTING_CONTENT_POSTS_CAP
};

_Static_assert(POSTING_PAGE_DEDUP_BYTES + VIEW_LEFT_WORK_BYTES <= POSTING_VIEW_LIST_CAP, "left index fits behind dedup table");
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
        if (!view_left_is_taken_back(&content->posts[slot])) continue;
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

static void view_left_weigh_pub(const posting_content_state *content, unsigned char *work, uint32_t pub_slot) {
    const posting_content_pub *pub = &content->pubs[pub_slot];
    bool found = false;
    uint32_t bucket;
    uint32_t post_slot;
    if (view_left_live_out(pub) == POSTING_BOOK_OUT_NONE) return;
    bucket = view_left_map_find(content, work, pub->post_id, &found);
    if (!found || bucket >= VIEW_LEFT_MAP_SLOTS) return;
    post_slot = (uint32_t)(view_left_read_u16(work, VIEW_LEFT_MAP_OFF + (size_t)bucket * 2u) - 1u);
    if (pub->channel != content->posts[post_slot].channel) return;
    view_left_store_best(content, work, post_slot, pub_slot);
}

static uint32_t view_left_finish(const posting_sheets_viewer *viewer, unsigned char *work) {
    const posting_content_state *content = viewer->goes.content;
    uint32_t count = 0u;
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        uint16_t pub_mark = view_left_read_u16(work, VIEW_LEFT_PUB_OFF + (size_t)slot * 2u);
        uint8_t state;
        if (pub_mark == 0u || pub_mark > POSTING_CONTENT_PUBS_CAP) continue;
        state = posting_sheets_left_state_of_pub(content, &content->pubs[pub_mark - 1u], work[VIEW_LEFT_OUT_OFF + slot], viewer);
        work[VIEW_LEFT_STATES_OFF + slot] = state;
        if (state != POSTING_COLUMNS_STATE_NONE) count += 1u;
    }
    return count;
}

void posting_view_left_init(const posting_sheets_viewer *viewer, unsigned char *work, posting_view_left_index *left) {
    *left = (posting_view_left_index){0};
    if (viewer == NULL || viewer->goes.content == NULL || work == NULL) return;
    memset(work, 0, VIEW_LEFT_WORK_BYTES);
    view_left_index_posts(viewer->goes.content, work);
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_PUBS_CAP; slot++) view_left_weigh_pub(viewer->goes.content, work, slot);
    left->viewer = viewer;
    left->count = view_left_finish(viewer, work);
}

static uint32_t view_left_slot_of(const posting_view_left_index *left, const unsigned char *work,
                                  const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    bool found = false;
    uint32_t bucket;
    uint16_t entry;
    if (left == NULL || left->count == 0u || left->viewer == NULL) return POSTING_CONTENT_POSTS_CAP;
    bucket = view_left_map_find(left->viewer->goes.content, work, post_id, &found);
    if (!found || bucket >= VIEW_LEFT_MAP_SLOTS) return POSTING_CONTENT_POSTS_CAP;
    entry = view_left_read_u16(work, VIEW_LEFT_MAP_OFF + (size_t)bucket * 2u);
    return entry == 0u || entry > POSTING_CONTENT_POSTS_CAP ? POSTING_CONTENT_POSTS_CAP : (uint32_t)(entry - 1u);
}

bool posting_view_left_skip(const void *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_view_ctx *view_ctx = ctx;
    const unsigned char *work = view_ctx->scratch->list_buf + POSTING_PAGE_DEDUP_BYTES;
    const uint32_t slot = view_left_slot_of(view_ctx->left, work, post_id);
    return slot < POSTING_CONTENT_POSTS_CAP && work[VIEW_LEFT_STATES_OFF + slot] != POSTING_COLUMNS_STATE_NONE;
}

static void view_left_key(const posting_view_left_index *left, uint32_t slot, uint8_t state, posting_order_key *key) {
    *key = (posting_order_key){.rank = state == POSTING_COLUMNS_STATE_NOT_SURE ? -POSTING_ORDER_ENDED : 0,
                               .stamp = (int64_t)slot, .slot = slot, .kind = POSTING_PAGE_ROW_LEFT, .active = 1u};
    memcpy(key->item_id, left->viewer->goes.content->posts[slot].post_id, EDITORIAL_ID_BYTES);
}

static bool view_left_first(const posting_view_left_index *left, const unsigned char *work,
                            uint8_t want, posting_order_key *best) {
    uint32_t start = best->slot;
    best->slot = 0u;
    for (uint32_t slot = start; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        posting_order_key cand;
        if (work[VIEW_LEFT_STATES_OFF + slot] != want) continue;
        view_left_key(left, slot, want, &cand);
        *best = cand;
        return true;
    }
    return false;
}

static uint32_t view_left_after(const posting_order_key *cursor) {
    if (cursor->stamp < 0) return 0u;
    if (cursor->stamp >= POSTING_CONTENT_POSTS_CAP) return POSTING_CONTENT_POSTS_CAP;
    return (cursor->stamp & 0xFFFFLL) + 1u;
}

static void view_left_pick(const posting_order_key *cand, posting_order_key *best) {
    if (best->active == 0u || posting_order_before(cand, best)) *best = *cand;
}

static void view_left_try_from(const posting_view_left_index *left, const unsigned char *work,
                               posting_order_key *cand, posting_order_key *best) {
    if (view_left_first(left, work, POSTING_COLUMNS_STATE_NOT_SURE, cand)) {
        view_left_pick(cand, best);
        return;
    }
    *cand = (posting_order_key){0};
    if (view_left_first(left, work, POSTING_COLUMNS_STATE_STILL_ONLINE, cand)) view_left_pick(cand, best);
}

void posting_view_left_consider(const posting_view_left_index *left, const posting_order_key *cursor,
                                unsigned char *work, posting_order_key *best) {
    posting_order_key cand = {0};
    const bool is_active = cursor->active != 0u;
    if (left == NULL || left->count == 0u) return;
    if (is_active && cursor->rank > 0) return;
    if (is_active && cursor->rank == 0) {
        cand.slot = view_left_after(cursor);
        if (view_left_first(left, work, POSTING_COLUMNS_STATE_STILL_ONLINE, &cand)) view_left_pick(&cand, best);
        return;
    }
    if (is_active && cursor->rank == -POSTING_ORDER_ENDED) cand.slot = view_left_after(cursor);
    view_left_try_from(left, work, &cand, best);
}

static uint32_t view_left_rank_before(const unsigned char *work, uint32_t target, uint8_t state) {
    uint32_t before = 0u;
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        uint8_t entry = work[VIEW_LEFT_STATES_OFF + slot];
        if (entry == POSTING_COLUMNS_STATE_NOT_SURE && (state == POSTING_COLUMNS_STATE_STILL_ONLINE || slot <= target)) before += 1u;
        if (entry == POSTING_COLUMNS_STATE_STILL_ONLINE && state == POSTING_COLUMNS_STATE_STILL_ONLINE && slot <= target) before += 1u;
    }
    return before;
}

bool posting_view_left_offset(const posting_view_left_index *left, const uint8_t *after,
                              unsigned char *work, posting_order_key *cursor) {
    uint32_t slot;
    uint8_t state;
    if (after == NULL || left == NULL || left->count == 0u) return false;
    slot = view_left_slot_of(left, work, after);
    if (slot >= POSTING_CONTENT_POSTS_CAP) return false;
    state = work[VIEW_LEFT_STATES_OFF + slot];
    if (state == POSTING_COLUMNS_STATE_NONE) return false;
    view_left_key(left, slot, state, cursor);
    return true;
}

size_t posting_view_left_before(const posting_view_left_index *left, const unsigned char *work,
                                const posting_order_key *cursor) {
    const uint8_t state = cursor->rank == -POSTING_ORDER_ENDED ? POSTING_COLUMNS_STATE_NOT_SURE : POSTING_COLUMNS_STATE_STILL_ONLINE;
    return left->urgent_waiting + view_left_rank_before(work, cursor->slot, state);
}

static size_t view_left_bound_offset(const posting_view_ctx *ctx, const uint8_t *after,
                                     const posting_page_cursor *scan, posting_order_key *cursor) {
    unsigned char *work = ctx->scratch->list_buf + POSTING_PAGE_DEDUP_BYTES;
    const size_t total = (size_t)ctx->left->waiting_count + ctx->left->count;
    size_t offset = posting_view_left_offset(ctx->left, after, work, cursor)
                        ? posting_view_left_before(ctx->left, work, cursor)
                        : posting_page_skip_items(scan, after, cursor);
    if (offset < total) return offset;
    *cursor = (posting_order_key){0};
    return 0u;
}

static uint32_t view_left_take_count(uint32_t rows, size_t offset, uint32_t left_count) {
    if (offset != 0u || left_count == 0u || left_count > POSTING_PAGE_LEFT_FIRST) return rows;
    return rows <= UINT32_MAX - left_count ? rows + left_count : ROWS_PAGE_ROWS;
}

void posting_view_left_pick_page(posting_view_ctx *ctx, const posting_view_waiting_ask *ask,
                                 const posting_page_cursor *scan, posting_page_wait_source *source) {
    posting_view_left_index left = {0};
    posting_order_key cursor = {0};
    ctx->left = &left;
    if (ctx->dedup_on != 0u && ask->with_left != 0u) {
        posting_view_left_init(ask->skip_ctx, ctx->scratch->list_buf + POSTING_PAGE_DEDUP_BYTES, &left);
    }
    if (ctx->dedup_on != 0u) posting_view_dedup_waiting(ctx, ask);
    const size_t listed = posting_view_count_listed(&ctx->facts);
    left.waiting_count = (listed > UINT32_MAX ? UINT32_MAX : listed) & UINT32_MAX;
    if (left.count > 0u) left.urgent_waiting = posting_view_count_urgent(&ctx->facts);
    source->total = (size_t)left.waiting_count + left.count;
    source->offset = view_left_bound_offset(ctx, ask->after, scan, &cursor);
    source->chosen_count = posting_page_take_items(scan, &cursor, view_left_take_count(ask->rows, source->offset, left.count),
                                                   ctx->scratch->wait_chosen);
    ctx->left = NULL;
}
