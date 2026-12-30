#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/outbook/outbook.h"
#include "lib/ds/outbook/src/outbook_internal.h"

enum { HEAP_ARITY = 2 };

static uint32_t *spot_of(outbook *book, uint32_t queue, uint32_t link) {
    return &outbook_row_at(book, link)->spots[queue == OUTBOOK_OWNED ? 1 : 0];
}

bool outbook_is_older(const outbook_row *left, const outbook_row *right) {
    if (left->used_s != right->used_s) return left->used_s < right->used_s;
    return memcmp(left->digest.bytes, right->digest.bytes, OUTBOOK_DIGEST_BYTES) < 0;
}

static bool goes_first(const outbook *book, uint32_t queue, uint32_t link, uint32_t other) {
    const outbook_row *left = outbook_row_at(book, link);
    const outbook_row *right = outbook_row_at(book, other);
    if (queue == OUTBOOK_OWNED && left->going != right->going) return left->going;
    return outbook_is_older(left, right);
}

static void put_at(outbook *book, uint32_t queue, uint32_t place, uint32_t link) {
    book->memory.queues[queue][place] = link;
    *spot_of(book, queue, link) = place + 1u;
}

static void rise(outbook *book, uint32_t queue, uint32_t place) {
    const uint32_t *links = book->memory.queues[queue];
    uint32_t link = links[place];
    while (place != 0 && goes_first(book, queue, link, links[(place - 1u) / HEAP_ARITY])) {
        put_at(book, queue, place, links[(place - 1u) / HEAP_ARITY]);
        place = (place - 1u) / HEAP_ARITY;
    }
    put_at(book, queue, place, link);
}

static uint32_t first_child(const outbook *book, uint32_t queue, uint32_t place) {
    const uint32_t *links = book->memory.queues[queue];
    uint32_t child = HEAP_ARITY * place + 1u;
    if (child + 1u < book->lengths[queue] && goes_first(book, queue, links[child + 1u], links[child])) return child + 1u;
    return child;
}

static void sink(outbook *book, uint32_t queue, uint32_t place) {
    const uint32_t *links = book->memory.queues[queue];
    uint32_t link = links[place];
    uint32_t child = first_child(book, queue, place);
    while (child < book->lengths[queue] && goes_first(book, queue, links[child], link)) {
        put_at(book, queue, place, links[child]);
        place = child;
        child = first_child(book, queue, place);
    }
    put_at(book, queue, place, link);
}

static void add(outbook *book, uint32_t queue, uint32_t link) {
    uint32_t place = book->lengths[queue]++;
    put_at(book, queue, place, link);
    rise(book, queue, place);
}

static void cut(outbook *book, uint32_t queue, uint32_t link) {
    uint32_t *spot = spot_of(book, queue, link);
    uint32_t place = *spot - 1u;
    uint32_t last;
    if (*spot == 0) return;
    *spot = 0;
    book->lengths[queue]--;
    last = book->memory.queues[queue][book->lengths[queue]];
    if (last == link) return;
    put_at(book, queue, place, last);
    rise(book, queue, place);
    sink(book, queue, *spot_of(book, queue, last) - 1u);
}

void outbook_enter(outbook *book, uint32_t link) {
    const outbook_row *row = outbook_row_at(book, link);
    if (row->pins != 0) return;
    add(book, row->place, link);
    if (row->workspace != 0) add(book, OUTBOOK_OWNED, link);
}

void outbook_leave(outbook *book, uint32_t link) {
    cut(book, outbook_row_at(book, link)->place, link);
    cut(book, OUTBOOK_OWNED, link);
}

const outbook_row *outbook_head(const outbook *book, uint32_t queue) {
    return book->lengths[queue] == 0 ? NULL : outbook_row_at(book, book->memory.queues[queue][0]);
}
