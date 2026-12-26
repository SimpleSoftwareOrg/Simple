#include <stddef.h>

#include "lib/view/pageaddress/src/pageaddress_internal.h"

bool pageaddress_segment(core_str_t *rest, core_str_t *segment) {
    if (rest->len == 0 || rest->ptr[0] != '/') return false;
    size_t end = 1;
    while (end < rest->len && rest->ptr[end] != '/') end++;
    *segment = (core_str_t){rest->ptr + 1, end - 1};
    rest->ptr += end;
    rest->len -= end;
    return true;
}

bool pageaddress_pattern_step(core_str_t *rest, pageaddress_step *step) {
    core_str_t word = {NULL, 0};
    if (!pageaddress_segment(rest, &word)) return false;
    bool placeholder = word.len > 0 && word.ptr[0] == '{';
    *step = (pageaddress_step){.word = word, .fixed = !placeholder};
    if (placeholder) return pageaddress_kind_find(word, &step->kind);
    return true;
}

static bool step_takes(const pageaddress_step *step, core_str_t segment, pageaddress *address) {
    if (step->fixed) return core_str_eq(step->word, segment);
    if (address->path_count >= PAGEADDRESS_VALUES_MAX) return false;
    if (!pageaddress_kind_accepts(step->kind, segment)) return false;
    address->path[address->path_count] = segment;
    address->path_count++;
    return true;
}

static core_str_t without_root(core_str_t path) {
    if (path.len == 1 && path.ptr[0] == '/') return (core_str_t){path.ptr, 0};
    return path;
}

static bool row_takes_path(const pageaddress_row *row, core_str_t path, pageaddress *address) {
    core_str_t pattern = without_root(core_str_from_cstr(row->pattern));
    core_str_t rest = without_root(path);
    *address = (pageaddress){.row = row};
    while (pattern.len > 0 && rest.len > 0) {
        pageaddress_step step;
        core_str_t segment = {NULL, 0};
        if (!pageaddress_pattern_step(&pattern, &step) || !pageaddress_segment(&rest, &segment)) return false;
        if (!step_takes(&step, segment, address)) return false;
    }
    return pattern.len == 0 && rest.len == 0;
}

static bool row_wins(const pageaddress_row *candidate, const pageaddress_row *best) {
    core_str_t first = without_root(core_str_from_cstr(candidate->pattern));
    core_str_t second = without_root(core_str_from_cstr(best->pattern));
    while (first.len > 0 && second.len > 0) {
        pageaddress_step one;
        pageaddress_step other;
        if (!pageaddress_pattern_step(&first, &one) || !pageaddress_pattern_step(&second, &other)) return false;
        if (one.fixed != other.fixed) return one.fixed;
    }
    return false;
}

bool pageaddress_match_path(const pageaddress_row *rows, uint16_t count, core_str_t path, pageaddress *address) {
    pageaddress found = {0};
    if (path.len == 0 || path.len > PAGEADDRESS_TEXT_BYTES || path.ptr[0] != '/') return false;
    for (uint16_t index = 0; index < count; index++) {
        pageaddress candidate;
        if (!row_takes_path(&rows[index], path, &candidate)) continue;
        if (found.row == NULL || row_wins(candidate.row, found.row)) found = candidate;
    }
    if (found.row == NULL) return false;
    *address = found;
    return true;
}

static bool from_is_ours(const pageaddress_row *rows, uint16_t count, core_str_t value) {
    pageaddress other;
    return pageaddress_match_path(rows, count, value, &other);
}

static bool named_fits(const pageaddress *address, uint8_t name) {
    if (address->named_count >= PAGEADDRESS_NAMED_MAX) return false;
    if ((address->row->takes & (1U << name)) == 0) return false;
    for (uint8_t index = 0; index < address->named_count; index++) {
        if (address->named[index].name == name) return false;
    }
    return true;
}

static bool take_named(core_str_t pair, pageaddress *address) {
    core_str_t word = {NULL, 0};
    core_str_t value = {NULL, 0};
    uint8_t name = 0;
    if (!core_str_split_once(pair, core_str_from_cstr("="), &word, &value)) return false;
    if (!pageaddress_name_find(word, &name) || !named_fits(address, name)) return false;
    if (!pageaddress_name_accepts(name, value)) return false;
    address->named[address->named_count] = (pageaddress_named){.value = value, .name = name};
    address->named_count++;
    return true;
}

static bool from_values_are_ours(const pageaddress_row *rows, uint16_t count, const pageaddress *address) {
    for (uint8_t index = 0; index < address->named_count; index++) {
        if (address->named[index].name != PAGEADDRESS_FROM) continue;
        if (!from_is_ours(rows, count, address->named[index].value)) return false;
    }
    return true;
}

static bool take_query(core_str_t query, pageaddress *address) {
    core_str_t rest = query;
    bool more = true;
    while (more) {
        core_str_t pair = {NULL, 0};
        core_str_t tail = {NULL, 0};
        more = core_str_split_once(rest, core_str_from_cstr(","), &pair, &tail);
        if (!take_named(pair, address)) return false;
        rest = tail;
    }
    return true;
}

bool pageaddress_read(const pageaddress_row *rows, uint16_t count, core_str_t text, pageaddress *address) {
    core_str_t path = {NULL, 0};
    core_str_t query = {NULL, 0};
    pageaddress found;
    if (text.len == 0 || text.len > PAGEADDRESS_TEXT_BYTES) return false;
    bool asks = core_str_split_once(text, core_str_from_cstr("?"), &path, &query);
    if (!pageaddress_match_path(rows, count, path, &found)) return false;
    if (asks && (!take_query(query, &found) || !from_values_are_ours(rows, count, &found))) return false;
    *address = found;
    return true;
}
