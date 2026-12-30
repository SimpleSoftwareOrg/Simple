#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/factory_work/run/listing/listing.h"

enum { LISTING_TEN = 10, LISTING_LEAD_MASK = 0xC0, LISTING_LEAD_MORE = 0x80, LISTING_SPACE = 0x20, LISTING_DELETE = 0x7F };

static size_t line_length(core_str_t text, size_t from) {
    const char *start = text.ptr + from;
    const char *end = memchr(start, '\n', text.len - from);
    return end == NULL ? text.len - from : (size_t)(end - start);
}

static size_t read_number(core_str_t line, uint32_t *number) {
    const unsigned char *bytes = (const unsigned char *)line.ptr;
    uint32_t value = 0;
    size_t used = 0;
    while (used < line.len && used < LISTING_DIGITS_MAX && bytes[used] >= '0' && bytes[used] <= '9') {
        value = value * LISTING_TEN + bytes[used] - '0';
        used++;
    }
    *number = value;
    return used;
}

static bool title_ok(core_str_t title) {
    const unsigned char *bytes = (const unsigned char *)title.ptr;
    size_t place = 0;
    while (place < title.len) {
        size_t step = json_utf8_seq_len(bytes + place, title.len - place);
        if (step == 0u) return false;
        place += step;
    }
    return title.len > 0u;
}

static bool read_row(core_str_t line, listing_row *row) {
    size_t used = read_number(line, &row->number);
    if (row->number == 0u || used >= line.len || line.ptr[used] != '\t') return false;
    row->title = (core_str_t){.ptr = line.ptr + used + 1u, .len = line.len - used - 1u};
    return title_ok(row->title);
}

static size_t cut_at(core_str_t title) {
    const unsigned char *bytes = (const unsigned char *)title.ptr;
    size_t cut = LISTING_TITLE_MAX;
    if (title.len <= cut) return title.len;
    while (cut > 0u && (bytes[cut] & LISTING_LEAD_MASK) == LISTING_LEAD_MORE) cut--;
    return cut;
}

static void put_character(listing_list *list, const unsigned char *bytes, size_t size) {
    bool control = bytes[0] < LISTING_SPACE || bytes[0] == LISTING_DELETE;
    memcpy(list->text + list->text_bytes, control ? (const unsigned char *)" " : bytes, size);
    list->text_bytes += core_at_most_u32(size, LISTING_TEXT_MAX - list->text_bytes);
}

static void put_title(listing_list *list, core_str_t title) {
    const unsigned char *bytes = (const unsigned char *)title.ptr;
    size_t cut = cut_at(title);
    size_t index = 0;
    while (index < cut) {
        size_t size = json_utf8_seq_len(bytes + index, cut - index);
        if (size == 0u) return;
        bool shows = !json_utf8_hidden(bytes + index, size) || json_utf8_in_emoji(bytes, cut, index);
        if (shows) put_character(list, bytes + index, size);
        index += size;
    }
}

static void put_row(listing_list *list, core_str_t line, const listing_row *row) {
    size_t head = line.len - row->title.len;
    uint32_t start = list->text_bytes;
    memcpy(list->text + list->text_bytes, line.ptr, head);
    list->text_bytes += core_at_most_u32(head, LISTING_TEXT_MAX - list->text_bytes);
    put_title(list, row->title);
    if (list->text_bytes == start + head) {
        list->text_bytes = start;
        return;
    }
    list->text[list->text_bytes] = '\n';
    list->text_bytes++;
    list->count++;
}

void listing_read(const unsigned char *bytes, size_t len, listing_list *list) {
    core_str_t text = {.ptr = (const char *)bytes, .len = bytes == NULL ? 0u : len};
    size_t from = 0;
    if (list == NULL) return;
    memset(list, 0, sizeof *list);
    while (from < text.len && list->count < LISTING_ROWS_MAX) {
        core_str_t line = {.ptr = text.ptr + from, .len = line_length(text, from)};
        listing_row row = {.number = 0};
        if (read_row(line, &row)) put_row(list, line, &row);
        from += line.len + 1u;
    }
}

size_t listing_next(core_str_t text, size_t from, listing_row *row) {
    size_t place = from;
    memset(row, 0, sizeof *row);
    while (text.ptr != NULL && place < text.len) {
        core_str_t line = {.ptr = text.ptr + place, .len = line_length(text, place)};
        place += line.len + 1u;
        if (read_row(line, row)) return place;
    }
    memset(row, 0, sizeof *row);
    return 0;
}

core_str_t listing_title(core_str_t text, uint32_t issue) {
    listing_row row;
    size_t place = listing_next(text, 0, &row);
    while (place > 0u && row.number != issue) place = listing_next(text, place, &row);
    return row.title;
}
