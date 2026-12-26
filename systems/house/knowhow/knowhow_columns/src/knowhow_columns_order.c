#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

enum { KNOWHOW_COLUMNS_ASCII_CASE = 0x20, KNOWHOW_COLUMNS_CONTROL_LAST = 0x1F, KNOWHOW_COLUMNS_DELETE_BYTE = 0x7F };

static bool knowhow_columns_byte_allowed(unsigned char byte, bool body) {
    if (byte == '\n' || byte == '\t') return body;
    return byte > KNOWHOW_COLUMNS_CONTROL_LAST && byte != KNOWHOW_COLUMNS_DELETE_BYTE;
}

bool knowhow_columns_text_holds(core_str_t text, bool body) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    if (text.ptr == NULL) return text.len == 0u;
    while (place < text.len) {
        size_t length = json_utf8_seq_len(bytes + place, text.len - place);
        if (length == 0u) return false;
        if (length == 1u && !knowhow_columns_byte_allowed(bytes[place], body)) return false;
        place += length;
    }
    return true;
}

static unsigned char knowhow_columns_lower(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z' ? (byte | KNOWHOW_COLUMNS_ASCII_CASE) : byte;
}

static bool knowhow_columns_same_tag(core_str_t left, core_str_t right) {
    const unsigned char *left_bytes = NULL;
    const unsigned char *right_bytes = NULL;
    if (left.len != right.len) return false;
    if (left.len == 0u) return true;
    if (left.ptr == NULL || right.ptr == NULL) return false;
    left_bytes = (const unsigned char *)left.ptr;
    right_bytes = (const unsigned char *)right.ptr;
    for (size_t place = 0; place < left.len; place++) {
        if (knowhow_columns_lower(left_bytes[place]) != knowhow_columns_lower(right_bytes[place])) return false;
    }
    return true;
}

bool knowhow_columns_tag_listed(core_str_t tags, core_str_t tag) {
    size_t start = 0;
    if (tags.ptr == NULL || tag.ptr == NULL) return false;
    for (size_t place = 0; place <= tags.len; place++) {
        if (place < tags.len && tags.ptr[place] != ',') continue;
        if (knowhow_columns_same_tag((core_str_t){tags.ptr + start, place - start}, tag)) return true;
        start = place + 1u;
    }
    return false;
}

static uint32_t knowhow_columns_sift(const knowhow_columns_order *order, uint32_t start, uint32_t limit) {
    uint32_t root = start;
    uint32_t checks = 0;
    while (root < limit / 2u) {
        uint32_t child = root * 2u + 1u;
        if (child + 1u < limit) {
            checks++;
            if (order->before(order->context, child, child + 1u)) child++;
        }
        checks++;
        if (!order->before(order->context, root, child)) break;
        order->swap(order->context, root, child);
        root = child;
    }
    return checks;
}

uint32_t knowhow_columns_sort(const knowhow_columns_order *order, uint32_t count) {
    uint32_t checks = 0;
    if (order == NULL || order->before == NULL || order->swap == NULL || count < 2u) return 0;
    for (uint32_t start = count / 2u; start > 0u; start--) {
        checks += knowhow_columns_sift(order, start - 1u, count);
    }
    for (uint32_t end = count - 1u; end > 0u; end--) {
        order->swap(order->context, 0, end);
        checks += knowhow_columns_sift(order, 0, end);
    }
    return checks;
}
