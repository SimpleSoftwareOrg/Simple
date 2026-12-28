#include <string.h>

#include "systems/posting/editorial/post_known/post_known.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_pick/posting_pick.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

typedef struct posting_pick_pass {
    const uint8_t *after;
    posting_order_key *match;
    posting_order_page *page;
    const posting_order_key *before_of;
    const posting_left_index *left;
    uint32_t before;
    uint32_t reserved;
} posting_pick_pass;

static bool posting_pick_post_key(const posting_pick_lists *lists, uint32_t slot, posting_order_key *key) {
    const posts_entry *entry = &lists->posts->entries[slot];
    const int64_t rank = lists->post_rank[slot];
    if (rank == POSTING_ORDER_HIDDEN) return false;
    *key = (posting_order_key){.rank = rank, .stamp = post_known_wait_stamp(entry), .slot = slot,
                               .kind = POSTING_VIEW_ROW_POST, .active = 1u};
    memcpy(key->item_id, entry->post_id, EDITORIAL_ID_BYTES);
    if (lists->post_waits[slot] != POSTING_VIEW_GROUP_HELD) return true;
    key->kind = POSTING_VIEW_ROW_HELD;
    return publications_key(entry->post_id, entry->revision, entry->channel, key->item_id);
}

static bool posting_pick_pub_key(const posting_pick_lists *lists, uint32_t slot, posting_order_key *key) {
    const publications_record *rec = &lists->pubs->records[slot];
    const int64_t rank = lists->pub_rank[slot];
    if (rank == POSTING_ORDER_HIDDEN) return false;
    *key = (posting_order_key){.rank = rank, .stamp = rec->changed_us, .slot = slot,
                               .kind = POSTING_VIEW_ROW_PUB, .active = 1u};
    memcpy(key->item_id, rec->pub_id, EDITORIAL_ID_BYTES);
    return true;
}

static void posting_pick_note_key(const posting_order_key *cand, posting_pick_pass *pass) {
    if (pass->page != NULL) posting_order_page_offer(pass->page, cand);
    if (pass->before_of != NULL && posting_order_before(cand, pass->before_of)) pass->before += 1u;
    if (pass->after == NULL || memcmp(cand->item_id, pass->after, EDITORIAL_ID_BYTES) != 0) return;
    if (pass->match->active == 0u || posting_order_before(cand, pass->match)) *pass->match = *cand;
}

static void posting_pick_scan_all(const posting_pick_lists *lists, posting_pick_pass *pass) {
    posting_order_key cand;
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        if (posting_pick_post_key(lists, slot, &cand)) posting_pick_note_key(&cand, pass);
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        if (posting_pick_pub_key(lists, slot, &cand)) posting_pick_note_key(&cand, pass);
    }
    *lists->looked_at += POSTS_CAP + PUBLICATIONS_CAP;
    if (pass->left == NULL || pass->left->count == 0u) return;
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        if (posting_left_key(pass->left, slot, &cand)) posting_pick_note_key(&cand, pass);
    }
    *lists->looked_at += POSTING_CONTENT_POSTS_CAP;
}

uint32_t posting_pick_fill(const posting_pick_lists *lists, const posting_order_key *cursor, uint32_t wanted) {
    posting_order_page *page = &lists->pages->page;
    posting_pick_pass pass;
    if (!posting_order_page_init(page, lists->pages->keys, wanted, cursor)) return 0u;
    pass = (posting_pick_pass){.page = page};
    posting_pick_scan_all(lists, &pass);
    return page->count;
}

uint32_t posting_pick_batch(size_t left) {
    uint32_t batch = 0u;
    while (batch < left && batch < POSTING_ORDER_PAGE_MAX) batch++;
    return batch;
}

bool posting_pick_skip(const posting_pick_lists *lists, size_t offset, posting_order_key *cursor) {
    size_t skipped = 0u;
    while (skipped < offset) {
        uint32_t batch = posting_pick_batch(offset - skipped);
        uint32_t count = posting_pick_fill(lists, cursor, batch);
        if (count == 0u) return false;
        *cursor = lists->pages->keys[count - 1u];
        skipped += count;
        if (count < batch) return skipped >= offset;
    }
    return true;
}

static void posting_pick_copy_keys(posting_order_key *dest, const posting_order_page *page) {
    if (page->count > 0u) memcpy(dest, page->items, (size_t)page->count * sizeof(posting_order_key));
}

static uint32_t posting_pick_finish_after(const posting_pick_lists *lists, const posting_order_key *match,
                                          const posting_order_page *first_page, posting_pick_target *target) {
    posting_order_page *next_page = &lists->pages->page;
    posting_pick_pass pass;
    if (!posting_order_page_init(next_page, lists->pages->keys, target->rows, match)) return 0u;
    pass = (posting_pick_pass){.page = next_page, .before_of = match, .left = target->left};
    posting_pick_scan_all(lists, &pass);
    if (pass.before + 1u >= target->total) {
        posting_pick_copy_keys(target->chosen, first_page);
        return first_page->count;
    }
    target->offset = pass.before + 1u;
    posting_pick_copy_keys(target->chosen, next_page);
    return next_page->count;
}

uint32_t posting_pick_select(const posting_pick_lists *lists, const uint8_t *after, posting_pick_target *target) {
    posting_order_page *first_page = &lists->pages->first;
    posting_order_key *match = &lists->pages->match;
    posting_pick_pass pass;
    *match = (posting_order_key){0};
    if (!posting_order_page_init(first_page, lists->pages->first_keys, target->first_rows, NULL)) return 0u;
    pass = (posting_pick_pass){.after = after, .match = match, .page = first_page, .left = target->left};
    posting_pick_scan_all(lists, &pass);
    if (match->active != 0u) return posting_pick_finish_after(lists, match, first_page, target);
    posting_pick_copy_keys(target->chosen, first_page);
    return first_page->count;
}
