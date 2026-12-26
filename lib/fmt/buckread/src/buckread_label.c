#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/buckread/src/buckread_internal.h"

static bool package_is_plain(core_str_t package) {
    core_str_t part;
    core_str_t rest = package;
    bool more = package.len > 0u;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("/"), &part, &rest);
        if (part.len == 0u || buckread_is(part, "...")) {
            return false;
        }
    }
    return true;
}

static core_str_t last_part(core_str_t package) {
    size_t start = package.len;
    while (start > 0u && package.ptr[start - 1u] != '/') {
        start--;
    }
    return start == 0u ? package : (core_str_t){package.ptr + start, package.len - start};
}

static bool take_cell(core_str_t text, core_str_t *cell, core_str_t *rest) {
    if (!core_str_split_once(text, core_str_from_cstr("//"), cell, rest)) {
        return false;
    }
    if (cell->len > 0u && cell->ptr[0] == '@') {
        *cell = (core_str_t){cell->ptr + 1, cell->len - 1u};
        if (cell->len == 0u) {
            return false;
        }
    }
    for (size_t place = 0; place < cell->len; place++) {
        if (!buckread_in_word(cell->ptr[place])) {
            return false;
        }
    }
    return true;
}

static bool take_full(core_str_t text, buckread_item *label) {
    core_str_t rest;
    if (!take_cell(text, &label->cell, &rest)) {
        return false;
    }
    if (!core_str_split_once(rest, core_str_from_cstr(":"), &label->package, &label->text)) {
        label->text = last_part(rest);
    }
    return package_is_plain(label->package);
}

bool buckread_label(core_str_t text, core_str_t package, buckread_item *label) {
    buckread_item read = {.package = package, .sort = BUCKREAD_LABEL};
    if (text.len > 0u && text.ptr[0] == ':') {
        read.text = (core_str_t){text.ptr + 1, text.len - 1u};
    } else if (!take_full(text, &read)) {
        return false;
    }
    if (read.text.len == 0u || buckread_is(read.text, "...") || core_str_find(read.text, core_str_from_cstr(":")) != CORE_NPOS) {
        return false;
    }
    *label = read;
    return true;
}

bool buckread_same(const buckread_item *left, const buckread_item *right) {
    return core_str_eq(left->cell, right->cell) && core_str_eq(left->package, right->package) && core_str_eq(left->text, right->text);
}
