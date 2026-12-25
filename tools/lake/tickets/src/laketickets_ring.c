#include <string.h>

#include "tools/lake/tickets/src/laketickets_internal.h"

static void keep_ring(laketickets_book *book, uint32_t start, uint32_t last) {
    laketickets_row *row = &book->rows[start];
    row->ring_length = book->depth[last] + 1;
    row->look |= LAKETICKETS_RING;
    for (uint32_t pos = last; pos != UINT32_MAX; pos = book->came[pos]) {
        if (book->depth[pos] < LAKETICKETS_RING_MOST) row->ring[book->depth[pos]] = pos;
    }
}

static bool look_from(laketickets_book *book, uint32_t start, uint32_t pos, uint32_t *count) {
    const laketickets_row *row = &book->rows[pos];
    for (uint32_t index = 0; index < row->tie_count; index++) {
        const laketickets_tie *tie = &book->ties[row->first_tie + index];
        if (tie->is_child || tie->row == UINT32_MAX) continue;
        if (tie->row == start) {
            keep_ring(book, start, pos);
            return true;
        }
        if (book->seen[tie->row] == start + 1) continue;
        book->seen[tie->row] = start + 1;
        book->came[tie->row] = pos;
        book->depth[tie->row] = book->depth[pos] + 1;
        book->queue[(*count)++] = tie->row;
    }
    return false;
}

void laketickets_find_ring(laketickets_book *book, uint32_t start) {
    uint32_t count = 1;
    book->came[start] = UINT32_MAX;
    book->depth[start] = 0;
    book->queue[0] = start;
    for (uint32_t index = 0; index < count; index++) {
        if (look_from(book, start, book->queue[index], &count)) return;
    }
}

void laketickets_find_parent_ring(laketickets_book *book, uint32_t start) {
    uint32_t pos = start;
    for (uint32_t step = 0; step < book->row_count; step++) {
        const laketickets_row *row = &book->rows[pos];
        if (!row->has_parent || row->parent.row == UINT32_MAX) return;
        pos = row->parent.row;
        if (pos == start) {
            book->rows[start].look |= LAKETICKETS_PARENT_RING;
            return;
        }
    }
}
