#include <string.h>

#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

static uint32_t count_of(const icash_seen_rows *seen) {
    return seen->group_count < ICASH_SEEN_GROUPS ? seen->group_count : ICASH_SEEN_GROUPS;
}

static uint32_t first_above(const icash_seen_rows *seen, uint32_t group) {
    uint32_t place = 0;
    while (place < count_of(seen) && seen->groups[place].group <= group) place++;
    return place;
}

const icash_seen_group *icash_seen_group_find(const icash_seen_rows *seen, uint32_t group) {
    uint32_t place;
    if (seen == NULL || group == 0) return NULL;
    place = first_above(seen, group);
    return place > 0 && seen->groups[place - 1u].group == group ? &seen->groups[place - 1u] : NULL;
}

static icash_seen_group *row_for(icash_seen_rows *seen, uint32_t group) {
    uint32_t count = count_of(seen);
    uint32_t place = first_above(seen, group);
    if (group == 0) return NULL;
    if (place > 0 && seen->groups[place - 1u].group == group) return &seen->groups[place - 1u];
    if (count >= ICASH_SEEN_GROUPS) return NULL;
    memmove(&seen->groups[place + 1u], &seen->groups[place], (count - place) * sizeof seen->groups[0]);
    memset(&seen->groups[place], 0, sizeof seen->groups[place]);
    seen->groups[place].group = group;
    seen->group_count = count + 1u;
    return &seen->groups[place];
}

static void drop_span(icash_seen_rows *seen, uint32_t from, uint32_t upto) {
    uint32_t count = count_of(seen);
    if (upto <= from || upto > count) return;
    memmove(&seen->groups[from], &seen->groups[upto], (count - upto) * sizeof seen->groups[0]);
    seen->group_count = count - (upto - from);
    memset(&seen->groups[seen->group_count], 0, (upto - from) * sizeof seen->groups[0]);
}

void icash_seen_rows_on_put_group(icash_seen_rows *seen, const ev_head *head, const pos_group *event) {
    icash_seen_group *row = row_for(seen, event->group);
    if (row == NULL) return;
    row->item_name = icash_seen_digest(event, sizeof *event);
    row->item_put_at_us = head->time_us;
}

void icash_seen_rows_on_group_name(icash_seen_rows *seen, const ev_head *head, const pos_group *event) {
    icash_seen_group *row = row_for(seen, event->group);
    (void)head;
    if (row != NULL) row->name = icash_seen_digest(event, sizeof *event);
}

void icash_seen_rows_on_category(icash_seen_rows *seen, const ev_head *head, const pos_put_category *event) {
    icash_seen_group *row;
    if (event->group == 0) return;
    if (event->prev_group < event->group) {
        drop_span(seen, first_above(seen, event->prev_group), first_above(seen, event->group - 1u));
    }
    row = row_for(seen, event->group);
    if (row == NULL) return;
    row->row = icash_seen_digest(event, sizeof *event);
    row->put_at_us = head->time_us;
}

void icash_seen_rows_on_groups_end(icash_seen_rows *seen, const ev_head *head, const pos_categories_complete *event) {
    if (event->count == 0) return;
    drop_span(seen, first_above(seen, event->last_group), count_of(seen));
    if (seen->groups_full != 0) seen->groups_full_at_us = head->time_us;
}
