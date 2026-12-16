#include <string.h>

#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

enum { PUT_FLAGS = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT, NOT_HELD = POS_GROUPS_CAP };

static uint32_t slot_of(const outside_money_pos *pos, uint32_t group) {
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (group != 0 && pos->groups[slot].group == group) return slot;
    }
    return NOT_HELD;
}

static bool held_between(const outside_money_pos *pos, uint32_t low, uint32_t high) {
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        uint32_t group = pos->groups[slot].group;
        if (group <= low || group >= high) continue;
        if ((pos->categories[slot].flags & (POS_CATEGORY_FLAG_LOCAL | POS_CATEGORY_FLAG_GONE)) == 0) return true;
    }
    return false;
}

static bool waiting(const outside_money_category *entry) {
    return entry->change != 0 && entry->state == POS_STATE_WAITING;
}

static bool listed_as(const outside_money_category *entry, const pos_put_category *put) {
    unsigned state = entry->flags & (POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    if (state != POS_CATEGORY_FLAG_LISTED || (entry->flags & PUT_FLAGS) != put->flags) return false;
    if (entry->order != put->order || entry->stand != put->stand) return false;
    return memcmp(entry->stand_name, put->stand_name, sizeof put->stand_name) == 0;
}

bool icash_seen_group_told(const icash_seen_view *seen, const pos_group *put) {
    const icash_seen_group *row = icash_seen_group_find(seen->rows, put->group);
    uint32_t slot;
    if (seen->rows == NULL || seen->money == NULL || seen->rows->full != 0) return false;
    slot = slot_of(&seen->money->pos, put->group);
    if (slot != NOT_HELD) {
        if ((seen->money->pos.categories[slot].flags & POS_CATEGORY_FLAG_LISTED) != 0) return true;
        if (memcmp(&seen->money->pos.groups[slot], put, sizeof *put) == 0) return true;
    }
    if (row == NULL || row->item_name != icash_seen_digest(put, sizeof *put)) return false;
    return icash_seen_lately(row->item_put_at_us, seen->now_us);
}

static bool put_before(const icash_seen_group *row, const icash_seen_category *put) {
    if (row == NULL || row->row != icash_seen_digest(&put->row, sizeof put->row)) return false;
    return row->name == icash_seen_digest(&put->name, sizeof put->name);
}

bool icash_seen_category_same(const icash_seen_view *seen, const icash_seen_category *put) {
    const icash_seen_group *row = icash_seen_group_find(seen->rows, put->row.group);
    const outside_money_pos *pos;
    uint32_t slot;
    if (seen->money == NULL || !put_before(row, put) || seen->rows->groups_full != 0) return false;
    pos = &seen->money->pos;
    if (held_between(pos, put->row.prev_group, put->row.group)) return false;
    slot = slot_of(pos, put->row.group);
    if (slot != NOT_HELD) {
        if (waiting(&pos->categories[slot])) return false;
        if (listed_as(&pos->categories[slot], &put->row) &&
            memcmp(&pos->groups[slot], &put->name, sizeof put->name) == 0) return true;
    }
    return icash_seen_lately(row->put_at_us, seen->now_us);
}
