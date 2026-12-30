#include <string.h>

#include "lib/fmt/treepack/treepack.h"

typedef enum sort_key {
    BY_CONTENT = 0,
    BY_SIZE
} sort_key;

typedef struct sorter {
    const treerows_row *rows;
    uint32_t *list;
    sort_key key;
} sorter;

static void swap_entries(uint32_t *left, uint32_t *right) {
    uint32_t held = *left;
    *left = *right;
    *right = held;
}

static bool goes_first_by_content(const treerows_row *rows, uint32_t left, uint32_t right) {
    int order = memcmp(rows[left].content, rows[right].content, TREEROWS_DIGEST_BYTES);
    if (order != 0) return order < 0;
    if (rows[left].size != rows[right].size) return rows[left].size < rows[right].size;
    return left < right;
}

static bool goes_first_by_size(const treerows_row *rows, uint32_t left, uint32_t right) {
    int order;
    if (rows[left].size != rows[right].size) return rows[left].size < rows[right].size;
    order = memcmp(rows[left].content, rows[right].content, TREEROWS_DIGEST_BYTES);
    if (order != 0) return order < 0;
    return left < right;
}

static bool goes_first(const sorter *sort, uint32_t left, uint32_t right) {
    if (sort->key == BY_CONTENT) return goes_first_by_content(sort->rows, left, right);
    return goes_first_by_size(sort->rows, left, right);
}

enum { HEAP_ARITY = 2, HEAP_MIN_COUNT = 2 };

static void sink(const sorter *sort, uint32_t place, uint32_t count) {
    uint32_t *list = sort->list;
    while (place < count / HEAP_ARITY) {
        uint32_t child = HEAP_ARITY * place + 1u;
        if (child + 1u < count && goes_first(sort, list[child], list[child + 1u])) child++;
        if (!goes_first(sort, list[place], list[child])) return;
        swap_entries(&list[place], &list[child]);
        place = child;
    }
}

static void sort_list(const sorter *sort, uint32_t count) {
    if (count < HEAP_MIN_COUNT) return;
    for (uint32_t place = count / HEAP_ARITY; place > 0u; place--) {
        sink(sort, place - 1u, count);
    }
    for (uint32_t end = count; end > 1u; end--) {
        swap_entries(&sort->list[0], &sort->list[end - 1u]);
        sink(sort, 0, end - 1u);
    }
}

static uint32_t fill_candidates(const treerows_base *tree, uint32_t *rows) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < tree->count; index++) {
        if (tree->rows[index].mode == TREEROWS_REPOSITORY) continue;
        rows[count] = index;
        count++;
    }
    return count;
}

static uint32_t pick_missing(const treerows_base *tree, const treepack_store *store, uint32_t *rows, uint32_t count) {
    uint32_t missing = 0;
    const uint8_t *previous = NULL;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t row_index = rows[index];
        const uint8_t *content = tree->rows[row_index].content;
        if (previous != NULL && memcmp(previous, content, TREEROWS_DIGEST_BYTES) == 0) continue;
        previous = content;
        if (!store->has(store->context, content)) {
            rows[missing] = row_index;
            missing++;
        }
    }
    return missing;
}

bool treepack_missing(const treerows_base *tree, const treepack_store *store, treepack_list *list) {
    sorter sort = {tree->rows, list->rows, BY_CONTENT};
    uint32_t candidates;
    uint32_t missing;
    list->count = 0;
    if (list->room < tree->count) return false;
    candidates = fill_candidates(tree, list->rows);
    sort_list(&sort, candidates);
    missing = pick_missing(tree, store, list->rows, candidates);
    sort.key = BY_SIZE;
    sort_list(&sort, missing);
    list->count = missing;
    return true;
}
