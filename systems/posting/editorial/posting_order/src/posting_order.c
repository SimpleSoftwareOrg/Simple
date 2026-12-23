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
