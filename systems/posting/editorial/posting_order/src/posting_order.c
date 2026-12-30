#include <string.h>

#include "systems/posting/editorial/posting_order/posting_order.h"

int64_t posting_order_rank(posting_order_event event, int64_t now_utc) {
    if (event.start_utc <= 0 || event.start_utc >= POSTING_ORDER_UNDATED) return POSTING_ORDER_UNDATED;
    return event.end_utc >= now_utc ? event.start_utc : POSTING_ORDER_ENDED - event.start_utc;
}

bool posting_order_before(const posting_order_key *left, const posting_order_key *right) {
    if (left->rank != right->rank) return left->rank < right->rank;
    if (left->stamp != right->stamp) return left->stamp < right->stamp;
    if (left->kind != right->kind) return left->kind < right->kind;
    return memcmp(left->item_id, right->item_id, EDITORIAL_ID_BYTES) < 0;
}

void posting_order_consider(const posting_order_key *cand, const posting_order_key *cursor, posting_order_key *best) {
    if (cand->rank == POSTING_ORDER_HIDDEN) return;
    if (cursor->active != 0 && !posting_order_before(cursor, cand)) return;
    if (best->active == 0 || posting_order_before(cand, best)) *best = *cand;
}

static const uint32_t POSTING_ORDER_BISECT_DIVISOR = 2u;

static uint32_t posting_order_find_slot(const posting_order_key *items, uint32_t count, const posting_order_key *cand) {
    uint32_t low = 0u;
    uint32_t high = count;
    while (low < high) {
        uint32_t mid = low + (high - low) / POSTING_ORDER_BISECT_DIVISOR;
        if (posting_order_before(&items[mid], cand)) low = mid + 1u;
        else high = mid;
    }
    return low;
}

static void posting_order_insert(posting_order_page *page, uint32_t pos, const posting_order_key *cand) {
    uint32_t end = page->count < page->cap ? page->count : page->cap - 1u;
    if (pos < end) {
        memmove(&page->items[pos + 1u], &page->items[pos], (size_t)(end - pos) * sizeof(posting_order_key));
    }
    page->items[pos] = *cand;
    if (page->count < page->cap) page->count += 1u;
}

bool posting_order_page_init(posting_order_page *page, posting_order_key *items, uint32_t cap,
                             const posting_order_key *cursor) {
    if (page == NULL) return false;
    *page = (posting_order_page){0};
    if (cap > POSTING_ORDER_PAGE_MAX) return false;
    if (cap > 0u && items == NULL) return false;
    page->items = items;
    page->cap = cap;
    if (cursor != NULL) page->cursor = *cursor;
    return true;
}

static bool posting_order_page_accepts(const posting_order_page *page, const posting_order_key *cand) {
    if (page == NULL || cand == NULL) return false;
    if (page->cap == 0u || page->items == NULL) return false;
    if (cand->rank == POSTING_ORDER_HIDDEN) return false;
    if (page->cursor.active != 0u && !posting_order_before(&page->cursor, cand)) return false;
    return true;
}

void posting_order_page_offer(posting_order_page *page, const posting_order_key *cand) {
    uint32_t pos;
    if (!posting_order_page_accepts(page, cand)) return;
    if (page->count == page->cap && !posting_order_before(cand, &page->items[page->cap - 1u])) return;
    pos = posting_order_find_slot(page->items, page->count, cand);
    if (pos < page->count && !posting_order_before(cand, &page->items[pos])) return;
    posting_order_insert(page, pos, cand);
}
