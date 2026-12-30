#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/outbook/outbook.h"
#include "lib/ds/outbook/src/outbook_internal.h"

static bool say(outbook_order *order, outbook_kind kind, const outbook_row *row) {
    if (row == NULL) return false;
    *order = (outbook_order){.kind = kind, .from = row->place, .digest = row->digest, .size = row->size};
    return true;
}

static const outbook_row *older_of(const outbook_row *left, const outbook_row *right) {
    if (left == NULL || right == NULL) return left == NULL ? right : left;
    return outbook_is_older(left, right) ? left : right;
}

static bool is_over(const outbook_row *owned, uint64_t now_s) {
    return owned->going || (now_s > owned->used_s && now_s - owned->used_s >= OUTBOOK_FORGOTTEN_S);
}

static bool empty_memory(const outbook *book, const outbook_row *memory, const outbook_row *disk, outbook_order *order) {
    uint64_t limit = book->limits[OUTBOOK_DISK];
    if (memory->size > limit) return say(order, OUTBOOK_DROP, memory);
    if (book->held[OUTBOOK_DISK] <= limit - memory->size) return say(order, OUTBOOK_MOVE, memory);
    return say(order, OUTBOOK_DROP, older_of(memory, disk));
}

bool outbook_next(const outbook *book, uint64_t now_s, outbook_order *order) {
    const outbook_row *owned = outbook_head(book, OUTBOOK_OWNED);
    const outbook_row *memory = outbook_head(book, OUTBOOK_MEMORY);
    const outbook_row *disk = outbook_head(book, OUTBOOK_DISK);
    *order = (outbook_order){0};
    if (owned != NULL && is_over(owned, now_s)) return say(order, OUTBOOK_DROP, owned);
    if (disk != NULL && book->held[OUTBOOK_DISK] > book->limits[OUTBOOK_DISK]) return say(order, OUTBOOK_DROP, disk);
    if (memory != NULL && book->held[OUTBOOK_MEMORY] > book->limits[OUTBOOK_MEMORY]) return empty_memory(book, memory, disk, order);
    return book->count == book->memory.row_count && say(order, OUTBOOK_DROP, older_of(memory, disk));
}

static void move_to_disk(outbook *book, uint32_t link) {
    outbook_row *row = outbook_row_at(book, link);
    outbook_leave(book, link);
    book->held[OUTBOOK_MEMORY] -= row->size;
    book->held[OUTBOOK_DISK] += row->size;
    row->place = OUTBOOK_DISK;
    outbook_enter(book, link);
}

static bool still_holds(const outbook_row *row, const outbook_order *order) {
    if (row->place != order->from || row->pins != 0) return false;
    return order->kind == OUTBOOK_DROP || (order->kind == OUTBOOK_MOVE && order->from == OUTBOOK_MEMORY);
}

bool outbook_carried(outbook *book, const outbook_order *order) {
    uint32_t link = outbook_link_of(book, &order->digest);
    if (link == 0 || !still_holds(outbook_row_at(book, link), order)) return false;
    if (order->kind == OUTBOOK_MOVE) move_to_disk(book, link);
    if (order->kind == OUTBOOK_DROP) outbook_remove(book, link);
    return true;
}
