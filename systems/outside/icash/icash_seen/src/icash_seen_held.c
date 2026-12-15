#include <string.h>

#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

enum { ITEM_FLAGS = POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT };

static uint64_t set_digest(const pos_item_set *event) {
    pos_item_set plain = *event;
    plain.key = 0;
    plain.flags = event->flags & ITEM_FLAGS;
    return icash_seen_digest(&plain, sizeof plain);
}

static uint64_t put_digest(const pos_put_item *put) {
    pos_item_set set;
    memset(&set, 0, sizeof set);
    set.pos_id = put->pos_id;
    set.price_cents = put->price_cents;
    set.tax_group = put->tax_group;
    set.unit = put->unit;
    memcpy(set.groups, put->groups, sizeof set.groups);
    set.n_groups = put->n_groups;
    set.status = put->status;
    set.forbid = put->forbid;
    set.flags = put->flags;
    memcpy(set.inv, put->inv, sizeof set.inv);
    return set_digest(&set);
}

bool icash_seen_taken(const icash_seen_row *row, const pos_put_item *put) {
    return row->held_item == 0 || row->held_item == put_digest(put);
}

static icash_seen_row *row_of_key(icash_seen_rows *seen, uint32_t key) {
    for (uint32_t place = 0; key != 0 && place < seen->count && place < ICASH_SEEN_CAP; place++) {
        if (seen->rows[place].key == key) return &seen->rows[place];
    }
    return NULL;
}

void icash_seen_rows_on_item_set(icash_seen_rows *seen, const ev_head *head, const pos_item_set *event) {
    icash_seen_row *row = NULL;
    (void)head;
    for (uint32_t place = 0; event->pos_id != 0 && place < seen->count && place < ICASH_SEEN_CAP; place++) {
        if (seen->rows[place].pos_id == event->pos_id) row = &seen->rows[place];
    }
    if (row == NULL) return;
    row->key = event->key;
    row->held_item = set_digest(event);
}

void icash_seen_rows_on_applied(icash_seen_rows *seen, const ev_head *head, const pos_change_applied *event) {
    icash_seen_row *row = row_of_key(seen, event->key);
    (void)head;
    if (row != NULL && event->outcome == POS_APPLIED_DONE) row->held_item = 0;
}
