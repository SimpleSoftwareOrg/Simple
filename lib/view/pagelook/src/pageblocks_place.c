#include "lib/base/core/parse.h"
#include "lib/view/pagelook/src/pageblocks_internal.h"

enum { PLACE_NUMBERS = 4 };

static bool place_part(core_str_t *rest, const char *mark, core_str_t *part) {
    core_str_t after = {0};
    bool more = core_str_split_once(*rest, core_str_from_cstr(mark), part, &after);
    *rest = after;
    return part->len > 0 && (!more || after.len > 0);
}

static bool place_number(core_str_t *rest, uint64_t *number) {
    core_str_t part = {0};
    return place_part(rest, ".", &part) && core_parse_u64(part, number);
}

static bool place_entry(core_str_t entry, blockpage_page *page) {
    uint64_t numbers[PLACE_NUMBERS] = {[PLACE_NUMBERS - 1] = SCREENFRAME_ROOM_KEPT};
    core_str_t surface = {0};
    core_str_t stamp = {0};
    core_str_t rest = {0};
    core_str_t left = {0};
    if (page->surface_count == BLOCKPAGE_SURFACES) return false;
    if (!core_str_split_once(entry, core_str_from_cstr("."), &surface, &left)) return false;
    if (!core_str_split_once(left, core_str_from_cstr("."), &stamp, &rest) || stamp.len != BLOCKPAGE_STAMP) return false;
    for (uint32_t index = 0; index < PLACE_NUMBERS; index++) {
        if (rest.len == 0 && index == PLACE_NUMBERS - 1) break;
        if (!place_number(&rest, &numbers[index])) return false;
    }
    page->surfaces[page->surface_count] = surface;
    page->held[page->surface_count] = (screenframe_held){.components = numbers[0], .values = numbers[1], .bytes = numbers[2], .kept = numbers[3]};
    page->stamp = stamp;
    page->surface_count++;
    return rest.len == 0;
}

static bool place_entries(core_str_t holds, blockpage_page *page) {
    core_str_t rest = holds;
    char bytes[BLOCKPAGE_KEY];
    core_buf_t name;
    while (rest.len > 0) {
        core_str_t entry = {0};
        if (!place_part(&rest, ",", &entry) || !place_entry(entry, page)) return false;
    }
    return core_buf_init(&name, bytes, sizeof bytes) && screenframe_surface_next(&name, page->surfaces, page->surface_count);
}

static bool place_same(const pageaddress *one, const pageaddress *other) {
    if (one->row != other->row || one->path_count != other->path_count) return false;
    for (uint32_t index = 0; index < one->path_count; index++) {
        if (!core_str_eq(one->path[index], other->path[index])) return false;
    }
    return true;
}

static uint32_t place_values(const char *pattern) {
    uint32_t count = 0;
    for (const char *letter = pattern; *letter != '\0'; letter++) count += *letter == '{' ? 1 : 0;
    return count;
}

static bool place_parent(const pageblocks_rules *rules, const pageaddress *address, pageaddress *parent) {
    if (address->row->parent == NULL) return false;
    *parent = (pageaddress){0};
    for (uint32_t index = 0; index < rules->address_count; index++) {
        const pageaddress_row *row = &rules->addresses[index];
        if (!core_str_eq(core_str_from_cstr(row->name), core_str_from_cstr(address->row->parent))) continue;
        uint32_t values = place_values(row->pattern);
        if (values > address->path_count) return false;
        parent->row = row;
        parent->path_count = values & UINT8_MAX;
        for (uint32_t place = 0; place < values; place++) parent->path[place] = address->path[place];
        return true;
    }
    return false;
}

static uint32_t place_parent_among(const pageblocks *look, const pageaddress *shown, uint32_t top) {
    pageaddress parent;
    pageaddress below;
    if (!place_parent(look->asks.rules, &look->address, &parent)) return 0;
    if (place_same(&parent, shown)) return top;
    bool two = top == BLOCKPAGE_SURFACES && place_parent(look->asks.rules, shown, &below);
    return two && place_same(&parent, &below) ? 1 : 0;
}

void pageblocks_place(const pageblocks *look, blockpage_page *page) {
    pageaddress shown;
    const pageblocks_rules *rules = look->asks.rules;
    page->surface_count = 0;
    page->stamp = (core_str_t){0};
    page->same = 0;
    page->parent = 0;
    if (!place_entries(look->ask.holds, page)) {
        page->surface_count = 0;
        page->stamp = (core_str_t){0};
    }
    if (page->surface_count == 0 || !look->found) return;
    if (!pageaddress_read(rules->addresses, rules->address_count, look->ask.from, &shown)) return;
    if (place_same(&look->address, &shown)) page->same = page->surface_count;
    page->parent = place_parent_among(look, &shown, page->surface_count);
}
