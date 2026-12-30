#include <string.h>

#include "lib/ds/testsgone/src/testsgone_internal.h"

enum { SEARCH_HALVES = 2 };

static int32_t order_text(core_str_t left, core_str_t right) {
    size_t shorter = left.len < right.len ? left.len : right.len;
    int32_t order = shorter == 0 ? 0 : memcmp(left.ptr, right.ptr, shorter);
    if (order != 0 || left.len == right.len) return order;
    return left.len < right.len ? -1 : 1;
}

int32_t testsgone_order(const testsgone_test *left, const testsgone_test *right) {
    int32_t order = order_text(left->target, right->target);
    return order != 0 ? order : order_text(left->name, right->name);
}

bool testsgone_holds(const testsgone_list *list, const testsgone_test *test) {
    uint32_t low = 0;
    uint32_t high = list->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / SEARCH_HALVES;
        if (testsgone_order(&list->tests[middle], test) < 0) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low < list->count && testsgone_order(&list->tests[low], test) == 0;
}

static bool is_folder(core_str_t folder) {
    core_str_t colon = core_str_from_cstr(":");
    if (folder.len == 0 || folder.ptr[folder.len - 1] == '/') return false;
    return core_str_find(folder, colon) == CORE_NPOS;
}

static bool is_marked(core_str_t target, core_str_t folder, char mark) {
    return target.len > folder.len && core_str_starts_with(target, folder) && target.ptr[folder.len] == mark;
}

bool testsgone_in_folder(core_str_t target, core_str_t folder) {
    return is_folder(folder) && (is_marked(target, folder, '/') || is_marked(target, folder, ':'));
}

static bool is_before(core_str_t target, core_str_t folder, char mark) {
    core_str_t start = {target.ptr, target.len < folder.len ? target.len : folder.len};
    int32_t order = order_text(start, folder);
    if (order != 0) return order < 0;
    return target.len == folder.len || memcmp(&target.ptr[folder.len], &mark, 1) < 0;
}

static bool has_marked(const testsgone_list *list, core_str_t folder, char mark) {
    uint32_t low = 0;
    uint32_t high = list->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / SEARCH_HALVES;
        if (is_before(list->tests[middle].target, folder, mark)) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low < list->count && is_marked(list->tests[low].target, folder, mark);
}

bool testsgone_has_folder(const testsgone_list *list, core_str_t folder) {
    return has_marked(list, folder, '/') || has_marked(list, folder, ':');
}
