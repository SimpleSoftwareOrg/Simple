#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/guardfiles/src/guardfiles_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { FIRST_PRINTABLE = 0x20, DELETE = 0x7F };

static size_t step_over(const unsigned char *bytes, size_t rest) {
    size_t length = json_utf8_seq_len(bytes, rest);
    if (length > 1) return json_utf8_hidden(bytes, length) ? 0 : length;
    if (bytes[0] == '\n' || bytes[0] == '\t') return 1;
    return bytes[0] < FIRST_PRINTABLE || bytes[0] == DELETE ? 0 : length;
}

bool guardfiles_is_text(const char *bytes, uint32_t size) {
    if (size == 0) return true;
    if (bytes[size - 1] != '\n') return false;
    for (size_t place = 0; place < size;) {
        size_t length = step_over((const unsigned char *)bytes + place, size - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

static bool says_something(const char *bytes, const guardfiles_row *line) {
    if (line->size == 0 || bytes[line->at] == '#') return false;
    return core_str_trim((core_str_t){bytes + line->at, line->size}).len != 0;
}

bool guardfiles_next_line(const char *bytes, uint32_t size, uint32_t *place, guardfiles_row *line) {
    while (*place < size) {
        *line = (guardfiles_row){.at = *place};
        while (*place < size && bytes[*place] != '\n') (*place)++;
        line->size = *place - line->at;
        (*place)++;
        if (says_something(bytes, line)) return true;
    }
    return false;
}

core_str_t guardfiles_text_of(guardfiles_item item) {
    return (core_str_t){item.side->bytes + item.row->at, item.row->size};
}

int32_t guardfiles_text_order(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int32_t order = shared == 0 ? 0 : memcmp(left.ptr, right.ptr, shared);
    if (order != 0) return order;
    return (left.len > right.len) - (left.len < right.len);
}

void guardfiles_push(guardfiles_side *side, guardfiles_row row) {
    if (side->row_count == GUARDFILES_ROWS) {
        side->broken = true;
        return;
    }
    side->rows[side->row_count] = row;
    side->row_count++;
}
