#include <string.h>

#include "lib/ds/stepkey/src/stepkey_internal.h"

enum { HEAP_ARITY = 2, HEAP_RIGHT_OFFSET = 2 };

_Static_assert(offsetof(stepkey_pair, name) == 0, "a table reads the name at the start of a row");
_Static_assert(offsetof(stepkey_file, path) == 0, "a table reads the path at the start of a row");
_Static_assert(sizeof(stepkey_pair) <= sizeof(stepkey_file), "a file is the largest row");
_Static_assert(sizeof(core_str_t) <= sizeof(stepkey_file), "a file is the largest row");

stepkey_table stepkey_pairs_table(stepkey_pair *pairs, size_t count) {
    return (stepkey_table){(char *)pairs, count, sizeof *pairs};
}

stepkey_table stepkey_files_table(stepkey_file *files, size_t count) {
    return (stepkey_table){(char *)files, count, sizeof *files};
}

stepkey_table stepkey_names_table(core_str_t *names, size_t count) {
    return (stepkey_table){(char *)names, count, sizeof *names};
}

static core_str_t name_at(const stepkey_table *table, size_t index) {
    core_str_t name;
    memcpy(&name, table->rows + index * table->row_bytes, sizeof name);
    return name;
}

static bool is_before(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0 ? 0 : memcmp(left.ptr, right.ptr, shared);
    return order == 0 ? left.len < right.len : order < 0;
}

stepkey_refusal stepkey_table_check(const stepkey_table *table) {
    for (size_t index = 1; index < table->count; index++) {
        core_str_t before = name_at(table, index - 1u);
        core_str_t name = name_at(table, index);
        if (core_str_eq(before, name)) return STEPKEY_TWICE;
        if (!is_before(before, name)) return STEPKEY_NOT_SORTED;
    }
    return STEPKEY_FINE;
}

static void swap(const stepkey_table *table, size_t left, size_t right) {
    char kept[sizeof(stepkey_file)];
    char *left_row = table->rows + left * table->row_bytes;
    char *right_row = table->rows + right * table->row_bytes;
    memcpy(kept, left_row, table->row_bytes);
    memmove(left_row, right_row, table->row_bytes);
    memcpy(right_row, kept, table->row_bytes);
}

static size_t last_of_three(const stepkey_table *table, size_t parent, size_t count) {
    size_t last = parent;
    for (size_t child = HEAP_ARITY * parent + 1u; child < count && child <= HEAP_ARITY * parent + HEAP_RIGHT_OFFSET; child++) {
        if (is_before(name_at(table, last), name_at(table, child))) last = child;
    }
    return last;
}

static void sink(const stepkey_table *table, size_t from, size_t count) {
    size_t parent = from;
    size_t last = last_of_three(table, parent, count);
    while (last != parent) {
        swap(table, parent, last);
        parent = last;
        last = last_of_three(table, parent, count);
    }
}

void stepkey_table_sort(const stepkey_table *table) {
    for (size_t from = table->count / HEAP_ARITY; from > 0; from--) sink(table, from - 1u, table->count);
    for (size_t count = table->count; count > 1u; count--) {
        swap(table, 0, count - 1u);
        sink(table, 0, count - 1u);
    }
}
