#include "tools/dump/new/money/src/dump_money_parts.h"

static const void *rows[DUMP_MONEY_ROWS_MAX];

static bool before(const dump_money_walk *walk, const void *left, const void *right) {
    int order = walk->order(left, right);
    const unsigned char *first = left;
    const unsigned char *second = right;
    return order < 0 || (order == 0 && first < second);
}

static void swap(size_t left, size_t right) {
    const void *kept = rows[left];
    rows[left] = rows[right];
    rows[right] = kept;
}

static void sink(const dump_money_walk *walk, size_t place, size_t count) {
    while (place * 2 + 1 < count) {
        size_t child = place * 2 + 1;
        if (child + 1 < count && before(walk, rows[child], rows[child + 1])) child++;
        if (!before(walk, rows[place], rows[child])) return;
        swap(place, child);
        place = child;
    }
}

static size_t collect(const dump_money_walk *walk) {
    const unsigned char *bytes = walk->base;
    size_t count = 0;
    for (size_t index = 0; index < walk->count && count < DUMP_MONEY_ROWS_MAX; index++) {
        const void *item = bytes + index * walk->stride;
        if (walk->used(item)) rows[count++] = item;
    }
    return count;
}

static size_t sort(const dump_money_walk *walk) {
    size_t count = collect(walk);
    for (size_t place = count / 2; place > 0; place--) sink(walk, place - 1, count);
    for (size_t last = count; last > 1; last--) {
        swap(0, last - 1);
        sink(walk, 0, last - 1);
    }
    return count;
}

void dump_money_walk_sorted(dump_new_writer *writer, const dump_money_walk *walk, dump_money_row_print print) {
    size_t count = sort(walk);
    for (size_t index = 0; index < count && dump_new_status(writer) == DUMP_NEW_OK; index++) {
        if (index == 0 || walk->order(rows[index], rows[index - 1]) != 0) print(writer, rows[index]);
    }
}
