#include <string.h>

#include "systems/posting/shared/posting_route/posting_route.h"

bool posting_route_take_prefix(posting_route_table *table, uint8_t channel, core_str_t prefix) {
    posting_route_prefix next = {.changes = 0};
    posting_route_prefix *slot;
    if (channel < 1 || channel > POSTING_ROUTE_CHANNELS || prefix.len > POSTING_ROUTE_PREFIX_BYTES) return false;
    if (prefix.len > 0 && prefix.ptr == NULL) return false;
    slot = &table->prefixes[channel - 1u];
    memcpy(&next.len, &prefix.len, sizeof next.len);
    if (prefix.len > 0) memcpy(next.text, prefix.ptr, prefix.len);
    if (next.len == slot->len && memcmp(next.text, slot->text, sizeof next.text) == 0) return true;
    next.changes = slot->changes < UINT32_MAX ? slot->changes + 1u : UINT32_MAX;
    *slot = next;
    return true;
}

core_str_t posting_route_prefix_of(const posting_route_table *table, uint8_t channel) {
    const posting_route_prefix *slot;
    if (channel < 1 || channel > POSTING_ROUTE_CHANNELS) return (core_str_t){NULL, 0};
    slot = &table->prefixes[channel - 1u];
    if (slot->len == 0 || slot->len > POSTING_ROUTE_PREFIX_BYTES) return (core_str_t){NULL, 0};
    return (core_str_t){slot->text, slot->len};
}

uint32_t posting_route_prefix_changes(const posting_route_table *table, uint8_t channel) {
    return channel < 1 || channel > POSTING_ROUTE_CHANNELS ? 0u : table->prefixes[channel - 1u].changes;
}

static size_t path_end(core_str_t path) {
    size_t end = 0;
    while (end < path.len && path.ptr[end] != '?' && path.ptr[end] != '#') end += 1u;
    return end;
}

static bool path_ends_with(core_str_t path, const char *lower, const char *upper) {
    size_t width = strlen(lower);
    size_t end = path_end(path);
    if (end < width) return false;
    for (size_t index = 0; index < width; index++) {
        char letter = path.ptr[end - width + index];
        if (letter != lower[index] && letter != upper[index]) return false;
    }
    return true;
}

static bool put_address(posting_route_address *dest, core_str_t part) {
    size_t total = dest->len + part.len;
    if (part.len > sizeof dest->text || total > sizeof dest->text) return false;
    if (part.len > 0) memcpy(dest->text + dest->len, part.ptr, part.len);
    memcpy(&dest->len, &total, sizeof dest->len);
    return true;
}

static size_t path_place(core_str_t prefix) {
    size_t star = 0;
    if (prefix.len > 0 && prefix.ptr[prefix.len - 1u] == '/') return prefix.len;
    while (star < prefix.len && prefix.ptr[star] != '*') star += 1u;
    return star;
}

static bool put_path(posting_route_address *dest, core_str_t prefix, core_str_t path) {
    size_t star = path_place(prefix);
    size_t end = path_end(path);
    size_t after = star < prefix.len ? star + 1u : star;
    return put_address(dest, (core_str_t){prefix.ptr, star}) && put_address(dest, (core_str_t){path.ptr, end}) &&
           put_address(dest, (core_str_t){prefix.ptr + after, prefix.len - after}) &&
           put_address(dest, (core_str_t){path.ptr + end, path.len - end});
}

static bool put_with_prefix(posting_route_address *dest, const posting_route_picture *picture, core_str_t prefix) {
    core_str_t stored = picture->stored;
    size_t start = picture->base.len;
    core_str_t path;
    if (start == 0 || start >= stored.len) return false;
    if (stored.ptr[start - 1u] != '/') start += 1u;
    if (start >= stored.len) return false;
    path = (core_str_t){stored.ptr + start, stored.len - start};
    if (path_ends_with(path, ".jpg", ".JPG") || path_ends_with(path, ".jpeg", ".JPEG")) return put_address(dest, stored);
    return put_address(dest, (core_str_t){stored.ptr, start}) && put_path(dest, prefix, path);
}

bool posting_route_outgoing(const posting_route_table *table, uint8_t channel, const posting_route_picture *picture,
                            posting_route_address *dest) {
    core_str_t prefix = posting_route_prefix_of(table, channel);
    bool whole = false;
    memset(dest, 0, sizeof *dest);
    if (picture->stored.ptr == NULL || picture->stored.len == 0) return false;
    whole = prefix.len == 0 ? put_address(dest, picture->stored) : put_with_prefix(dest, picture, prefix);
    if (!whole) memset(dest, 0, sizeof *dest);
    return whole;
}
