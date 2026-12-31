#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/hash.h"
#include "lib/base/core/narrow.h"
#include "lib/ds/buildgraph/src/buildgraph_internal.h"

buildgraph_cmp buildgraph_compare(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0 ? 0 : memcmp(left.ptr, right.ptr, shared);
    if (order != 0) return order < 0 ? BUILDGRAPH_BEFORE : BUILDGRAPH_BEHIND;
    if (left.len == right.len) return BUILDGRAPH_SAME;
    return left.len < right.len ? BUILDGRAPH_BEFORE : BUILDGRAPH_BEHIND;
}

buildgraph_cmp buildgraph_label_order(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0 ? 0 : memcmp(left.ptr, right.ptr, shared);
    uint8_t colon = ':';
    if (order != 0) return order < 0 ? BUILDGRAPH_BEFORE : BUILDGRAPH_BEHIND;
    if (left.len == right.len) return BUILDGRAPH_SAME;
    if (left.len < right.len) {
        uint8_t next = (uint8_t)right.ptr[left.len];
        return colon < next ? BUILDGRAPH_BEFORE : BUILDGRAPH_BEHIND;
    }
    return (uint8_t)left.ptr[right.len] <= colon ? BUILDGRAPH_BEFORE : BUILDGRAPH_BEHIND;
}

static uint32_t length_at(const buildgraph *graph, uint32_t text) {
    return core_load_le16((const unsigned char *)graph->texts + text);
}

core_str_t buildgraph_text(const buildgraph *graph, uint32_t text) {
    return (core_str_t){graph->texts + text + BUILDGRAPH_LENGTH_BYTES, length_at(graph, text)};
}

bool buildgraph_text_ok(const buildgraph *graph, uint32_t text) {
    uint32_t length;
    if (graph->text_bytes < BUILDGRAPH_LENGTH_BYTES || text > graph->text_bytes - BUILDGRAPH_LENGTH_BYTES) return false;
    length = length_at(graph, text);
    return length <= graph->text_bytes - BUILDGRAPH_LENGTH_BYTES - text;
}

static uint32_t append_text(buildgraph *graph, core_str_t text) {
    uint32_t place = graph->text_bytes;
    uint32_t length = core_at_most_u32(text.len, UINT16_MAX);
    uint8_t header[BUILDGRAPH_LENGTH_BYTES];
    header[0] = length & UINT8_MAX;
    header[1] = (length >> CORE_BITS_OF_BYTE) & UINT8_MAX;
    memcpy(graph->texts + place, header, sizeof header);
    memcpy(graph->texts + place + sizeof header, text.ptr, length);
    graph->text_bytes += length + BUILDGRAPH_LENGTH_BYTES;
    return place;
}

static bool room_for_text(buildgraph_maker *maker, core_str_t text) {
    const bool fits = maker->text_count < BUILDGRAPH_TEXTS_MOST && text.len <= UINT16_MAX &&
                      text.len + BUILDGRAPH_LENGTH_BYTES <= BUILDGRAPH_TEXT_BYTES - maker->graph->text_bytes;
    return fits || buildgraph_refuse(maker, BUILDGRAPH_FULL, (core_str_t){0});
}

uint32_t buildgraph_put_text(buildgraph_maker *maker, core_str_t text) {
    buildgraph *graph = maker->graph;
    uint32_t bucket = core_fnv1a32((const unsigned char *)text.ptr, text.len) % BUILDGRAPH_BUCKETS;
    if (text.len == 0) return 0;
    while (maker->work->buckets[bucket] != 0) {
        uint32_t placed = maker->work->buckets[bucket];
        if (core_str_eq(buildgraph_text(graph, placed), text)) return placed;
        bucket = (bucket + 1u) % BUILDGRAPH_BUCKETS;
    }
    if (!room_for_text(maker, text)) return 0;
    maker->text_count++;
    maker->work->buckets[bucket] = append_text(graph, text);
    return maker->work->buckets[bucket];
}

bool buildgraph_is_buck(core_str_t path) {
    core_str_t buck = core_str_from_cstr("BUCK");
    core_str_t tail = core_str_from_cstr("/BUCK");
    if (core_str_eq(path, buck)) return true;
    if (path.len < tail.len) return false;
    return memcmp(path.ptr + path.len - tail.len, tail.ptr, tail.len) == 0;
}

core_str_t buildgraph_folder_of(core_str_t path) {
    size_t index = path.len;
    while (index > 0) {
        index--;
        if (path.ptr[index] == '/') return (core_str_t){path.ptr, index};
    }
    return (core_str_t){0};
}

bool buildgraph_bad_name(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        uint8_t byte = (uint8_t)text.ptr[index];
        if (byte <= ' ' || byte == ':') return true;
    }
    return false;
}
