#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

static const int64_t us_per_s = 1000000;

bool icash_seen_lately(int64_t put_at_us, int64_t now_us) {
    if (put_at_us <= 0 || now_us < put_at_us) return false;
    return now_us - put_at_us < ICASH_SEEN_AGAIN_S * us_per_s;
}

static bool live_item(const outside_money_item *item) {
    unsigned state = item->flags & (POS_FLAG_PULLED | POS_FLAG_GONE | POS_FLAG_LOCAL);
    return item->key != 0 && state == POS_FLAG_PULLED;
}

uint32_t icash_seen_live_between(const outside_money_money *money, uint32_t low, uint32_t high) {
    uint32_t count = 0;
    if (money == NULL) return 0;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const outside_money_item *item = &money->pos.items[slot];
        if (live_item(item) && item->pos_id > low && item->pos_id < high) count++;
    }
    return count;
}

bool icash_seen_live(const outside_money_money *money, uint32_t pos_id) {
    if (money == NULL || pos_id == 0) return false;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (money->pos.items[slot].pos_id == pos_id && live_item(&money->pos.items[slot])) return true;
    }
    return false;
}

bool icash_seen_open(const icash_seen_view *seen, uint32_t listed) {
    const icash_seen_rows *rows = seen->rows;
    return rows != NULL && seen->money != NULL && rows->full == 0 && rows->overflow == 0 && listed <= ICASH_SEEN_CAP;
}

bool icash_seen_same(const icash_seen_view *seen, const pos_put_item *put, const pos_put_name *name) {
    const icash_seen_row *row = icash_seen_find(seen->rows, put->pos_id);
    if (row == NULL) return false;
    if (icash_seen_between(seen->rows, put->prev_pos_id, put->pos_id) != 0) return false;
    if (icash_seen_live_between(seen->money, put->prev_pos_id, put->pos_id) != 0) return false;
    if (row->item != icash_seen_digest(put, sizeof *put)) return false;
    if (name != NULL && row->name != icash_seen_digest(name, sizeof *name)) return false;
    if (icash_seen_live(seen->money, put->pos_id) && icash_seen_taken(row, put)) return true;
    return icash_seen_lately(row->put_at_us, seen->now_us);
}

uint32_t icash_seen_copies(const icash_seen_view *seen, const pos_put_item *put) {
    uint32_t vanished = icash_seen_live_between(seen->money, put->prev_pos_id, put->pos_id);
    uint32_t copies = (vanished + POS_GONE_PER_PUT - 1u) / POS_GONE_PER_PUT;
    if (copies == 0) return 1;
    return copies < ICASH_SEEN_COPIES_MAX ? copies : ICASH_SEEN_COPIES_MAX;
}
