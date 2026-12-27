#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/order/src/order_part.h"

static int order_of(core_str_t one, core_str_t other) {
    size_t shared = one.len < other.len ? one.len : other.len;
    int order = shared == 0 ? 0 : memcmp(one.ptr, other.ptr, shared);
    if (order != 0) return order;
    return one.len < other.len ? -1 : one.len > other.len;
}

static bool next_name(core_str_t *rest, core_str_t *name) {
    core_str_t before = *name;
    if (rest->len == 0) return false;
    bool goes_on = core_str_split_once(*rest, core_str_from_cstr(" "), name, rest);
    return goes_on == (rest->len != 0) && name->len != 0 && (before.len == 0 || order_of(before, *name) < 0);
}

uint32_t order_count_names(core_str_t list) {
    core_str_t name = {NULL, 0};
    uint32_t count = 0;
    while (list.len != 0) {
        if (!next_name(&list, &name)) return 0;
        count++;
    }
    return count;
}

static bool is_in(core_str_t *tree, core_str_t *place, core_str_t name) {
    while (place->len == 0 || order_of(*place, name) < 0) {
        if (!next_name(tree, place)) return false;
    }
    return core_str_eq(*place, name);
}

static void put_gone(core_buf_t *into, core_str_t name) {
    if (core_buf_len(into) != 0) core_buf_put_str(into, core_str_from_cstr(" "));
    core_buf_put_str(into, name);
}

bool order_count_gone(order_scratch *scratch, core_str_t tree, core_str_t ahead) {
    core_buf_t gone;
    core_str_t place = {NULL, 0};
    core_str_t name = {NULL, 0};
    uint32_t count = 0;
    scratch->question.gone_count = 0;
    memset(&scratch->question.gone, 0, sizeof scratch->question.gone);
    if (!core_buf_init(&gone, scratch->gone, sizeof scratch->gone)) return false;
    while (ahead.len != 0) {
        if (!next_name(&ahead, &name)) return false;
        if (is_in(&tree, &place, name)) continue;
        put_gone(&gone, name);
        count++;
    }
    if (count == 0) return true;
    scratch->question.gone_count = count;
    core_str_t all = core_buf_str(&gone);
    return !core_buf_overflow(&gone) && sha256_of(all.ptr, all.len, scratch->question.gone.bytes);
}
