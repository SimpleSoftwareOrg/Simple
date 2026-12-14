#include <string.h>

#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

static const uint64_t digest_start = 14695981039346656037u;
static const uint64_t digest_prime = 1099511628211u;
static const int64_t us_per_s = 1000000;

uint64_t icash_seen_digest(const void *bytes, size_t count) {
    const unsigned char *byte = bytes;
    uint64_t digest = digest_start;
    for (size_t index = 0; index < count; index++) {
        digest ^= byte[index];
        digest *= digest_prime;
    }
    return digest;
}

static uint32_t first_above(const icash_seen_rows *seen, uint32_t key) {
    uint32_t low = 0;
    uint32_t high = seen->count < ICASH_SEEN_CAP ? seen->count : ICASH_SEEN_CAP;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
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

static void forget_all(icash_seen_rows *seen) {
    memset(seen, 0, sizeof *seen);
}

static bool full_due(const icash_seen_rows *seen, int64_t now_us) {
    if (seen->full_at_us <= 0 || now_us < seen->full_at_us) return true;
    return now_us - seen->full_at_us >= ICASH_SEEN_FULL_EVERY_S * us_per_s;
}

void icash_seen_rows_on_go(icash_seen_rows *seen, const ev_head *head, const outcall_go *event) {
    icash_arg arg;
    if (event->operation != ICASH_OP_ITEMS) return;
    memcpy(&arg, event->arg, sizeof arg);
    if (arg.prev_id != 0) return;
    seen->full = seen->overflow != 0 || full_due(seen, head->time_us);
    if (seen->full != 0) seen->overflow = 0;
}

void icash_seen_rows_on_put_item(icash_seen_rows *seen, const ev_head *head, const pos_put_item *event) {
    icash_seen_row *row;
    (void)head;
    if (event->pos_id == 0) return;
    if (event->prev_pos_id < event->pos_id) {
        drop_span(seen, first_above(seen, event->prev_pos_id), first_above(seen, event->pos_id - 1u), POS_GONE_PER_PUT);
    }
    row = row_for(seen, event->pos_id);
    if (row != NULL) row->item = icash_seen_digest(event, sizeof *event);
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

void icash_seen_rows_on_pull_again(icash_seen_rows *seen, const ev_head *head,
                                         const icash_pull_again *event) {
    (void)head;
    (void)event;
    forget_all(seen);
}

void icash_seen_rows_on_rt_started(icash_seen_rows *seen, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    forget_all(seen);
}
