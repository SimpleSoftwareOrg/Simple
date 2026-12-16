#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

enum { PREFIX_BYTES = 6, DIGITS_MAX = 10, DECIMAL_BASE = 10, PART_LAST = MEDIA_PARTS_MAX - 1 };

static const unsigned char PREFIX[] = "/media";
static const char SCRIPT_WORD[] = "app.js";
static const char OPEN_WORD[] = "open";
static const char DONE_WORD[] = "done";
static const char EXPORT_WORD[] = "export/";
static const char ORIGINAL_WORD[] = "original";

static bool segment_is(media_bytes segment, const char *word, size_t word_len) {
    return segment.len == word_len && memcmp(segment.bytes, word, word_len) == 0;
}

static bool digits_shaped(media_bytes segment) {
    if (segment.len == 0 || segment.len > DIGITS_MAX) return false;
    return segment.bytes[0] != '0' || segment.len == 1;
}

static bool number_of(media_bytes segment, uint32_t lowest, uint32_t highest, uint32_t *value) {
    uint32_t total = 0;
    if (!digits_shaped(segment)) return false;
    for (size_t index = 0; index < segment.len; index++) {
        uint32_t code = segment.bytes[index];
        if (code < '0' || code > '9') return false;
        if (total > (UINT32_MAX - (code - '0')) / DECIMAL_BASE) return false;
        total = total * DECIMAL_BASE + (code - '0');
    }
    if (total < lowest || total > highest) return false;
    *value = total;
    return true;
}

static media_route found(media_path *path, media_route route) {
    path->route = route;
    return route;
}

static media_route second_segment(media_bytes second, media_path *path) {
    if (segment_is(second, DONE_WORD, sizeof DONE_WORD - 1u)) return found(path, MEDIA_ROUTE_DONE);
    if (segment_is(second, ORIGINAL_WORD, sizeof ORIGINAL_WORD - 1u)) return found(path, MEDIA_ROUTE_ORIGINAL);
    if (!number_of(second, 0, PART_LAST, &path->part)) return MEDIA_ROUTE_NONE;
    return found(path, MEDIA_ROUTE_PART);
}

static media_route numbered(media_bytes rest, media_path *path) {
    size_t cut = 0;
    media_bytes first = rest;
    while (cut < rest.len && rest.bytes[cut] != '/') cut++;
    first.len = cut;
    if (!number_of(first, 1, UINT32_MAX, &path->number)) return MEDIA_ROUTE_NONE;
    if (cut == rest.len) return found(path, MEDIA_ROUTE_ITEM);
    return second_segment((media_bytes){.bytes = rest.bytes + cut + 1u, .len = rest.len - cut - 1u}, path);
}

static bool starts_with(media_bytes segment, const char *word, size_t word_len) {
    return segment.len >= word_len && memcmp(segment.bytes, word, word_len) == 0;
}

static media_route exported(media_bytes rest, media_path *path) {
    size_t skipped = sizeof EXPORT_WORD - 1u;
    media_bytes digits = {.bytes = rest.bytes + skipped, .len = rest.len - skipped};
    if (!number_of(digits, 1, UINT32_MAX, &path->number)) return MEDIA_ROUTE_NONE;
    return found(path, MEDIA_ROUTE_EXPORT);
}

static media_route parsed(const unsigned char *bytes, size_t len, media_path *path) {
    media_bytes rest;
    if (bytes == NULL || len < PREFIX_BYTES || memcmp(bytes, PREFIX, PREFIX_BYTES) != 0) return MEDIA_ROUTE_NONE;
    if (len == PREFIX_BYTES) return found(path, MEDIA_ROUTE_PAGE);
    if (bytes[PREFIX_BYTES] != '/') return MEDIA_ROUTE_NONE;
    rest = (media_bytes){.bytes = bytes + PREFIX_BYTES + 1u, .len = len - PREFIX_BYTES - 1u};
    if (segment_is(rest, SCRIPT_WORD, sizeof SCRIPT_WORD - 1u)) return found(path, MEDIA_ROUTE_SCRIPT);
    if (segment_is(rest, OPEN_WORD, sizeof OPEN_WORD - 1u)) return found(path, MEDIA_ROUTE_OPEN);
    if (starts_with(rest, EXPORT_WORD, sizeof EXPORT_WORD - 1u)) return exported(rest, path);
    return numbered(rest, path);
}

media_route media_path_parse(const unsigned char *bytes, size_t len, media_path *path) {
    media_route route;
    if (path == NULL) return MEDIA_ROUTE_NONE;
    *path = (media_path){.route = MEDIA_ROUTE_NONE, .number = 0, .part = 0};
    route = parsed(bytes, len, path);
    if (route == MEDIA_ROUTE_NONE) *path = (media_path){.route = MEDIA_ROUTE_NONE, .number = 0, .part = 0};
    return route;
}
