#include "lib/fmt/buildask/src/buildask_list.h"

#include <string.h>

static bool buildask_next(core_str_t *rest, core_str_t *word) {
    return core_str_split_once(*rest, core_str_from_cstr(" "), word, rest);
}

static bool buildask_before(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0u ? 0 : memcmp(left.ptr, right.ptr, shared);
    return order < 0 || (order == 0 && left.len < right.len);
}

bool buildask_list_valid(core_str_t list) {
    core_str_t before = {"", 0};
    bool more = list.len > 0u;
    while (more) {
        core_str_t word;
        more = buildask_next(&list, &word);
        if (!buildask_before(before, word)) {
            return false;
        }
        before = word;
    }
    return true;
}

uint64_t buildask_list_count(core_str_t list) {
    uint64_t count = list.len > 0u ? 1u : 0u;
    core_str_t word;
    while (buildask_next(&list, &word)) {
        count++;
    }
    return count;
}

bool buildask_list_holds(core_str_t list, core_str_t wanted) {
    bool more = wanted.len > 0u;
    while (more) {
        core_str_t target;
        core_str_t word = {"", 0};
        bool left = list.len > 0u;
        more = buildask_next(&wanted, &target);
        while (left && buildask_before(word, target)) {
            left = buildask_next(&list, &word);
        }
        if (!core_str_eq(word, target)) {
            return false;
        }
    }
    return true;
}
