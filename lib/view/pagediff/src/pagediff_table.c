#include "lib/view/pagediff/src/pagediff_internal.h"

enum { INNER_MARK_BYTES = sizeof "[]." - 1, SEARCH_HALVES = 2 };

static const char *const setting_names[] = {
    "area",
    "columns",
    "current",
    "disabled",
    "donut",
    "expanded",
    "juiBusy",
    "juiSelection",
    "juiShortcut",
    "juiVerbatim",
    "layout",
    "marked",
    "max",
    "maxLength",
    "min",
    "name",
    "on",
    "open",
    "page",
    "pageSize",
    "place",
    "posterUrl",
    "readOnly",
    "revision",
    "route",
    "selected",
    "selection",
    "shortcut",
    "shown",
    "sort",
    "stacked",
    "tone",
    "url",
    "width",
};

static const size_t setting_count = sizeof setting_names / sizeof setting_names[0];

uint32_t pagediff_component(core_str_t name) {
    if (name.len == 0) return 0;
    for (uint32_t index = 1; index < mockup_component_count; index++) {
        if (core_str_eq(name, pagediff_text_of(mockup_components[index].name))) return index;
    }
    return 0;
}

static mockup_kind table_exact_in(uint32_t row, core_str_t key) {
    const mockup_component *comp = &mockup_components[row];
    for (uint32_t step = 0; step < comp->count; step++) {
        const mockup_place *place = &mockup_places[comp->first + step];
        if (core_str_eq(key, pagediff_text_of(place->name))) return place->kind;
    }
    return 0;
}

mockup_kind pagediff_kind(uint32_t row, core_str_t key) {
    mockup_kind found;
    if (core_str_find(key, pagediff_text_of("[")) != CORE_NPOS) return 0;
    found = table_exact_in(row, key);
    if (found != 0 || row == 0) return found;
    return table_exact_in(0, key);
}

static bool table_inner_match(core_str_t entry, core_str_t key, core_str_t member) {
    if (entry.len != key.len + INNER_MARK_BYTES + member.len) return false;
    if (!core_str_starts_with(entry, key)) return false;
    if (!core_str_starts_with((core_str_t){entry.ptr + key.len, entry.len - key.len}, pagediff_text_of("[]."))) return false;
    return core_str_eq((core_str_t){entry.ptr + key.len + INNER_MARK_BYTES, member.len}, member);
}

static mockup_kind table_inner_in(uint32_t row, core_str_t key, core_str_t member) {
    const mockup_component *comp = &mockup_components[row];
    for (uint32_t step = 0; step < comp->count; step++) {
        const mockup_place *place = &mockup_places[comp->first + step];
        if (table_inner_match(pagediff_text_of(place->name), key, member)) return place->kind;
    }
    return 0;
}

mockup_kind pagediff_inner(uint32_t row, core_str_t key, core_str_t member) {
    mockup_kind found = table_inner_in(row, key, member);
    if (found != 0 || row == 0) return found;
    return table_inner_in(0, key, member);
}

static bool table_has_inner_in(uint32_t row, core_str_t key) {
    const mockup_component *comp = &mockup_components[row];
    for (uint32_t step = 0; step < comp->count; step++) {
        core_str_t entry = pagediff_text_of(mockup_places[comp->first + step].name);
        if (entry.len > key.len && core_str_starts_with(entry, key)) {
            char next = entry.ptr[key.len];
            if (next == '[' || next == '.') return true;
        }
    }
    return false;
}

static bool table_is_setting(core_str_t key) {
    size_t low = 0;
    size_t high = setting_count;
    while (low < high) {
        size_t middle = low + (high - low) / SEARCH_HALVES;
        int32_t compared = pagediff_order(key, pagediff_text_of(setting_names[middle]));
        if (compared == 0) return true;
        if (compared < 0) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }
    return false;
}

pagediff_sort pagediff_sort_of(uint32_t row, core_str_t key) {
    mockup_kind kind = pagediff_kind(row, key);
    bool has_inner;
    if (kind == MOCKUP_ACTION) return PAGEDIFF_ACTION;
    if (kind == MOCKUP_PART || kind == MOCKUP_PARTS) return PAGEDIFF_WORDS;
    if (table_is_setting(key)) return PAGEDIFF_SETTING;
    has_inner = table_has_inner_in(row, key) || (row != 0 && table_has_inner_in(0, key));
    return (kind == MOCKUP_BOUND || has_inner) ? PAGEDIFF_WORDS : PAGEDIFF_SETTING;
}
