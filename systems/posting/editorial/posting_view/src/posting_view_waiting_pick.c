#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

_Static_assert(POSTING_ORDER_PAGE_MAX == ROWS_PAGE_ROWS + 1, "page buffer fits one rows page plus one");

typedef struct posting_view_waiting_pass {
    const uint8_t *after;
    posting_order_key *match;
    posting_order_page *page;
    const posting_order_key *before_of;
    uint32_t before;
} posting_view_waiting_pass;

typedef struct posting_view_waiting_out {
    posting_order_key *chosen;
    size_t *offset;
    size_t total;
    uint32_t most;
    uint32_t reserved;
} posting_view_waiting_out;

static bool posting_view_waiting_post_key(const posting_view_facts *facts, uint32_t slot, posting_order_key *key) {
    const posts_entry *entry = &facts->posts->entries[slot];
    const int64_t rank = facts->order->post_rank[slot];
    if (rank == POSTING_ORDER_HIDDEN) return false;
    *key = (posting_order_key){.rank = rank, .stamp = posting_view_wait_stamp(entry), .slot = slot,
                               .kind = POSTING_VIEW_ROW_POST, .active = 1u};
    memcpy(key->item_id, entry->post_id, EDITORIAL_ID_BYTES);
    if (facts->order->post_waits[slot] != POSTING_VIEW_GROUP_HELD) return true;
    key->kind = POSTING_VIEW_ROW_HELD;
    return posting_view_facts_pub_id(entry, key->item_id);
}

static bool posting_view_waiting_pub_key(const posting_view_facts *facts, uint32_t slot, posting_order_key *key) {
    const publications_record *rec = &facts->pubs->records[slot];
    const int64_t rank = facts->order->pub_rank[slot];
    if (rank == POSTING_ORDER_HIDDEN) return false;
    *key = (posting_order_key){.rank = rank, .stamp = rec->changed_us, .slot = slot,
                               .kind = POSTING_VIEW_ROW_PUB, .active = 1u};
    memcpy(key->item_id, rec->pub_id, EDITORIAL_ID_BYTES);
    return true;
}

static void posting_view_waiting_note_key(const posting_order_key *cand, posting_view_waiting_pass *pass) {
    if (pass->page != NULL) posting_order_page_offer(pass->page, cand);
    if (pass->before_of != NULL && posting_order_before(cand, pass->before_of)) pass->before += 1u;
    if (pass->after == NULL || memcmp(cand->item_id, pass->after, EDITORIAL_ID_BYTES) != 0) return;
    if (pass->match->active == 0u || posting_order_before(cand, pass->match)) *pass->match = *cand;
}

static void posting_view_waiting_scan_all(const posting_view_facts *facts, posting_view_waiting_pass *pass) {
    posting_order_key cand;
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        if (posting_view_waiting_post_key(facts, slot, &cand)) posting_view_waiting_note_key(&cand, pass);
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        if (posting_view_waiting_pub_key(facts, slot, &cand)) posting_view_waiting_note_key(&cand, pass);
    }
    facts->order->looked_at += POSTS_CAP + PUBLICATIONS_CAP;
}

uint32_t posting_view_waiting_fill(const posting_view_facts *facts, const posting_order_key *cursor, uint32_t wanted) {
    posting_order_page *page = &facts->order->pages.page;
    posting_view_waiting_pass pass;
    if (!posting_order_page_init(page, facts->order->pages.keys, wanted, cursor)) return 0u;
    pass = (posting_view_waiting_pass){.page = page};
    posting_view_waiting_scan_all(facts, &pass);
    return page->count;
}

uint32_t posting_view_waiting_batch(size_t left) {
    uint32_t batch = 0u;
    while (batch < left && batch < POSTING_ORDER_PAGE_MAX) batch++;
    return batch;
}

bool posting_view_waiting_skip(const posting_view_facts *facts, size_t offset, posting_order_key *cursor) {
    size_t skipped = 0u;
    while (skipped < offset) {
        uint32_t batch = posting_view_waiting_batch(offset - skipped);
        uint32_t count = posting_view_waiting_fill(facts, cursor, batch);
        if (count == 0u) return false;
        *cursor = facts->order->pages.keys[count - 1u];
        skipped += count;
        if (count < batch) return skipped >= offset;
    }
    return true;
}

static void posting_view_waiting_copy_keys(posting_order_key *dest, const posting_order_page *page) {
    if (page->count > 0u) memcpy(dest, page->items, (size_t)page->count * sizeof(posting_order_key));
}

static uint32_t posting_view_waiting_finish_after(const posting_view_facts *facts, const posting_order_key *match,
                                                  const posting_order_page *first_page, posting_view_waiting_out *target) {
    posting_order_page *next_page = &facts->order->pages.page;
    posting_view_waiting_pass pass;
    if (!posting_order_page_init(next_page, facts->order->pages.keys, first_page->cap, match)) return 0u;
    pass = (posting_view_waiting_pass){.page = next_page, .before_of = match};
    posting_view_waiting_scan_all(facts, &pass);
    if (pass.before + 1u >= target->total) {
        posting_view_waiting_copy_keys(target->chosen, first_page);
        return first_page->count;
    }
    *target->offset = pass.before + 1u;
    posting_view_waiting_copy_keys(target->chosen, next_page);
    return next_page->count;
}

static uint32_t posting_view_waiting_select_after(const posting_view_facts *facts, const uint8_t *after,
                                                  posting_view_waiting_out *target) {
    posting_order_page *first_page = &facts->order->pages.first;
    posting_order_key *match = &facts->order->pages.match;
    posting_view_waiting_pass pass;
    *match = (posting_order_key){0};
    if (!posting_order_page_init(first_page, facts->order->pages.first_keys, target->most, NULL)) return 0u;
    pass = (posting_view_waiting_pass){.after = after, .match = match, .page = first_page};
    posting_view_waiting_scan_all(facts, &pass);
    if (match->active != 0u) return posting_view_waiting_finish_after(facts, match, first_page, target);
    posting_view_waiting_copy_keys(target->chosen, first_page);
    return first_page->count;
}

uint32_t posting_view_waiting_select(const posting_view_facts *facts, const posting_view_waiting_ask *ask,
                                     posting_order_key *chosen, posting_page_wait_source *source) {
    const uint32_t most = ask->rows < ROWS_PAGE_ROWS ? ask->rows : ROWS_PAGE_ROWS;
    posting_view_waiting_out target = {.chosen = chosen, .offset = &source->offset, .total = source->total, .most = most};
    uint32_t count;
    if (ask->after != NULL) return posting_view_waiting_select_after(facts, ask->after, &target);
    count = posting_view_waiting_fill(facts, NULL, most);
    if (count > 0u) memcpy(chosen, facts->order->pages.keys, (size_t)count * sizeof(posting_order_key));
    return count;
}
