#include <string.h>

#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

static const uint64_t digest_start = 14695981039346656037u;
static const uint64_t digest_prime = 1099511628211u;

uint64_t icash_seen_digest(const void *bytes, size_t count) {
    const unsigned char *byte = bytes;
    uint64_t digest = digest_start;
    for (size_t index = 0; index < count; index++) {
        digest ^= byte[index];
        digest *= digest_prime;
    }
    return digest;
}

static const uint32_t icash_seen_midpoint_divisor = 2u;

static uint32_t first_above(const icash_seen_rows *seen, uint32_t key) {
    uint32_t low = 0;
    uint32_t high = seen->count < ICASH_SEEN_CAP ? seen->count : ICASH_SEEN_CAP;
    while (low < high) {
        uint32_t middle = low + (high - low) / icash_seen_midpoint_divisor;
        if (seen->rows[middle].pos_id <= key) low = middle + 1u;
        else high = middle;
    }
    return low;
}

const icash_seen_row *icash_seen_find(const icash_seen_rows *seen, uint32_t pos_id) {
    uint32_t place;
    if (seen == NULL || pos_id == 0) return NULL;
    place = first_above(seen, pos_id);
    return place > 0 && seen->rows[place - 1u].pos_id == pos_id ? &seen->rows[place - 1u] : NULL;
}

uint32_t icash_seen_between(const icash_seen_rows *seen, uint32_t low, uint32_t high) {
    uint32_t from;
    uint32_t upto;
    if (seen == NULL || high <= low + 1u) return 0;
    from = first_above(seen, low);
    upto = first_above(seen, high - 1u);
    return upto > from ? upto - from : 0;
}

static void drop_span(icash_seen_rows *seen, uint32_t from, uint32_t upto, uint32_t most) {
    uint32_t count = seen->count < ICASH_SEEN_CAP ? seen->count : ICASH_SEEN_CAP;
    if (upto > count) upto = count;
    if (upto <= from) return;
    if (upto - from > most) upto = from + most;
    memmove(&seen->rows[from], &seen->rows[upto], (count - upto) * sizeof seen->rows[0]);
    seen->count = count - (upto - from);
    memset(&seen->rows[seen->count], 0, (upto - from) * sizeof seen->rows[0]);
}

static icash_seen_row *row_for(icash_seen_rows *seen, uint32_t pos_id) {
    uint32_t place = first_above(seen, pos_id);
    if (place > 0 && seen->rows[place - 1u].pos_id == pos_id) return &seen->rows[place - 1u];
    if (seen->count >= ICASH_SEEN_CAP) {
        seen->overflow = 1;
        return NULL;
    }
    memmove(&seen->rows[place + 1u], &seen->rows[place], (seen->count - place) * sizeof seen->rows[0]);
    memset(&seen->rows[place], 0, sizeof seen->rows[place]);
    seen->rows[place].pos_id = pos_id;
    seen->count++;
    return &seen->rows[place];
}


void icash_seen_rows_on_put_item(icash_seen_rows *seen, const ev_head *head, const pos_put_item *event) {
    icash_seen_row *row;
    if (event->pos_id == 0) return;
    if (event->prev_pos_id < event->pos_id) {
        drop_span(seen, first_above(seen, event->prev_pos_id), first_above(seen, event->pos_id - 1u), POS_GONE_PER_PUT);
    }
    row = row_for(seen, event->pos_id);
    if (row == NULL) return;
    row->item = icash_seen_digest(event, sizeof *event);
    row->put_at_us = head->time_us;
}

void icash_seen_rows_on_put_item_name(icash_seen_rows *seen, const ev_head *head,
                                            const pos_put_name *event) {
    icash_seen_row *row;
    (void)head;
    if (event->pos_id == 0) return;
    row = row_for(seen, event->pos_id);
    if (row != NULL) row->name = icash_seen_digest(event, sizeof *event);
}

void icash_seen_rows_on_pull_complete(icash_seen_rows *seen, const ev_head *head,
                                            const pos_pull_complete *event) {
    if (event->count == 0) return;
    drop_span(seen, first_above(seen, event->last_pos_id), seen->count, POS_GONE_PER_PULL);
    if (seen->full != 0) seen->full_at_us = head->time_us;
}
