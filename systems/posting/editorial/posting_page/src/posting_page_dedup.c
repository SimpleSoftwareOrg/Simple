#include <string.h>

#include "lib/base/core/bytes.h"
#include "systems/posting/editorial/posting_page/posting_page.h"

enum {
    DEDUP_CAP = POSTING_PAGE_DEDUP_SLOTS,
    DEDUP_MASK = DEDUP_CAP - 1,
    DEDUP_USED = 0x80u,
    DEDUP_WARN_MASK = 0x03u,
    DEDUP_FULL = DEDUP_CAP
};

enum {
    DEDUP_RANK_BEGUN = 0,
    DEDUP_RANK_PAUSED = 1,
    DEDUP_RANK_NOT_SENT = 2,
    DEDUP_RANK_WAITS_OTHERS = 2,
    DEDUP_RANK_OTHER_MESSAGE = 3,
    DEDUP_RANK_POST = 4,
    DEDUP_RANK_LIVE = 5,
    DEDUP_RANK_IN_FLIGHT = 6,
    DEDUP_RANK_NEEDS_HELP = 7,
    DEDUP_RANK_NOT_SURE = 8
};

typedef struct posting_page_dedup_slot {
    uint16_t slot;
    uint8_t is_pub;
    uint8_t flags;
} posting_page_dedup_slot;

_Static_assert(DEDUP_CAP * sizeof(posting_page_dedup_slot) == POSTING_PAGE_DEDUP_BYTES, "the table has the size the caller keeps for it");

uint32_t posting_page_id_mix(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    static const uint32_t one_and_xxh32_primes[EDITORIAL_ID_BYTES / sizeof(uint32_t)] = {1u, 0x9E3779B1u, 0x85EBCA77u, 0xC2B2AE3Du};
    uint32_t part[EDITORIAL_ID_BYTES / sizeof(uint32_t)];
    uint32_t mixed = 0u;
    memcpy(part, post_id, sizeof part);
    for (size_t index = 0u; index < sizeof part / sizeof part[0]; index++) mixed ^= part[index] * one_and_xxh32_primes[index];
    return mixed ^ (mixed >> CORE_BITS_OF_16);
}

static uint32_t posting_page_dedup_hash(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return posting_page_id_mix(post_id) & DEDUP_MASK;
}

static uint16_t posting_page_dedup_short(uint32_t slot) {
    return (slot > UINT16_MAX ? UINT16_MAX : slot) & UINT16_MAX;
}

static uint8_t posting_page_dedup_pub_priority(uint8_t state, const posting_page_dedup_row *row) {
    if (row->is_paused != 0u) return DEDUP_RANK_PAUSED;
    if (state == POSTING_COLUMNS_STATE_NOT_SURE) return DEDUP_RANK_NOT_SURE;
    if (state == POSTING_COLUMNS_STATE_NEEDS_HELP) return DEDUP_RANK_NEEDS_HELP;
    if (row->pub_state == EDITORIAL_PUB_IN_FLIGHT_STATE) return DEDUP_RANK_IN_FLIGHT;
    if (row->pub_state == EDITORIAL_PUB_LIVE_STATE) return DEDUP_RANK_LIVE;
    return state == POSTING_COLUMNS_STATE_NOT_SENT ? DEDUP_RANK_NOT_SENT : DEDUP_RANK_OTHER_MESSAGE;
}

static uint8_t posting_page_dedup_priority(const posting_page_dedup_row *row) {
    const uint8_t state = posting_page_state_of_group(row->group, row->wait_reason);
    if (state == POSTING_COLUMNS_STATE_HAS_BEGUN) return DEDUP_RANK_BEGUN;
    if (row->is_pub != 0u) return posting_page_dedup_pub_priority(state, row);
    return state == POSTING_COLUMNS_STATE_WAITS_OTHERS ? DEDUP_RANK_WAITS_OTHERS : DEDUP_RANK_POST;
}

static uint8_t posting_page_dedup_warn(const posting_page_dedup_row *row) {
    uint8_t state;
    if (row->is_pub == 0u) return 0u;
    state = posting_page_state_of_group(row->group, row->wait_reason);
    if (state == POSTING_COLUMNS_STATE_NOT_SURE) return POSTING_PAGE_DROPPED_DOUBT;
    return row->pub_state == EDITORIAL_PUB_LIVE_STATE ? POSTING_PAGE_DROPPED_ONLINE : 0u;
}

static bool posting_page_dedup_same_better(const posting_page_dedup_row *fresh, const posting_page_dedup_row *older) {
    if (fresh->revision != older->revision) return fresh->revision > older->revision;
    if (fresh->changed_us != older->changed_us) return fresh->changed_us > older->changed_us;
    return memcmp(fresh->pub_id, older->pub_id, EDITORIAL_ID_BYTES) < 0;
}

static bool posting_page_dedup_wins(const posting_page_dedup_row *fresh, const posting_page_dedup_row *older) {
    const uint8_t fresh_prio = posting_page_dedup_priority(fresh);
    const uint8_t older_prio = posting_page_dedup_priority(older);
    if (fresh_prio != older_prio) return fresh_prio > older_prio;
    if (fresh->is_pub == 0u || older->is_pub == 0u) return fresh->is_pub == 0u;
    return posting_page_dedup_same_better(fresh, older);
}

static uint32_t posting_page_dedup_find(const posting_page_dedup_table *table, const uint8_t post_id[EDITORIAL_ID_BYTES], bool *found) {
    uint32_t bucket = posting_page_dedup_hash(post_id);
    *found = false;
    for (uint32_t step = 0u; step < DEDUP_CAP; step++) {
        posting_page_dedup_slot entry;
        posting_page_dedup_row seen = {0};
        memcpy(&entry, table->buf + (size_t)bucket * sizeof entry, sizeof entry);
        if ((entry.flags & DEDUP_USED) == 0u) return bucket;
        if (table->ops->read_row(table->ctx, entry.is_pub, entry.slot, &seen) && memcmp(seen.post_id, post_id, EDITORIAL_ID_BYTES) == 0) {
            *found = true;
            return bucket;
        }
        bucket = (bucket + 1u) & DEDUP_MASK;
    }
    return DEDUP_FULL;
}

static void posting_page_dedup_merge(const posting_page_dedup_table *table, size_t offset, const posting_page_dedup_row *fresh) {
    posting_page_dedup_slot entry;
    posting_page_dedup_row older = {0};
    memcpy(&entry, table->buf + offset, sizeof entry);
    (void)table->ops->read_row(table->ctx, entry.is_pub, entry.slot, &older);
    if (posting_page_dedup_wins(fresh, &older) && fresh->slot <= UINT16_MAX) {
        table->ops->hide_row(table->ctx, older.is_pub, older.slot);
        entry.slot = posting_page_dedup_short(fresh->slot);
        entry.is_pub = fresh->is_pub;
        entry.flags |= posting_page_dedup_warn(&older);
        memcpy(table->buf + offset, &entry, sizeof entry);
        return;
    }
    table->ops->hide_row(table->ctx, fresh->is_pub, fresh->slot);
    entry.flags |= posting_page_dedup_warn(fresh);
    memcpy(table->buf + offset, &entry, sizeof entry);
}

static void posting_page_dedup_insert(const posting_page_dedup_table *table, const posting_page_dedup_row *fresh) {
    posting_page_dedup_slot entry = {.is_pub = fresh->is_pub, .flags = DEDUP_USED};
    bool found = false;
    uint32_t bucket;
    if (fresh->slot > UINT16_MAX) return;
    entry.slot = posting_page_dedup_short(fresh->slot);
    bucket = posting_page_dedup_find(table, fresh->post_id, &found);
    if (bucket == DEDUP_FULL) return;
    if (!found) memcpy(table->buf + (size_t)bucket * sizeof entry, &entry, sizeof entry);
    else posting_page_dedup_merge(table, (size_t)bucket * sizeof entry, fresh);
}

static void posting_page_dedup_scan(const posting_page_dedup_table *table, uint8_t is_pub, posting_page_dedup_skip_fn skip_post, const void *skip_ctx) {
    const uint32_t cap = is_pub != 0u ? table->ops->pub_cap : table->ops->post_cap;
    const int64_t *ranks = is_pub != 0u ? table->pub_rank : table->post_rank;
    for (uint32_t slot = 0u; slot < cap; slot++) {
        posting_page_dedup_row row = {0};
        if (ranks != NULL && ranks[slot] == POSTING_ORDER_HIDDEN) continue;
        if (!table->ops->read_row(table->ctx, is_pub, slot, &row)) continue;
        if (skip_post != NULL && skip_post(skip_ctx, row.post_id)) {
            table->ops->hide_row(table->ctx, is_pub, slot);
            continue;
        }
        posting_page_dedup_insert(table, &row);
    }
}

void posting_page_dedup_list(const posting_page_dedup_table *table, posting_page_dedup_skip_fn skip_post, const void *skip_ctx) {
    memset(table->buf, 0, (size_t)DEDUP_CAP * sizeof(posting_page_dedup_slot));
    posting_page_dedup_scan(table, 0u, skip_post, skip_ctx);
    posting_page_dedup_scan(table, 1u, skip_post, skip_ctx);
}

uint8_t posting_page_dedup_flags(const posting_page_dedup_table *table, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    bool found = false;
    const uint32_t bucket = posting_page_dedup_find(table, post_id, &found);
    posting_page_dedup_slot entry;
    if (!found || bucket == DEDUP_FULL) return 0u;
    memcpy(&entry, table->buf + (size_t)bucket * sizeof entry, sizeof entry);
    entry.flags &= DEDUP_WARN_MASK;
    return entry.flags;
}
