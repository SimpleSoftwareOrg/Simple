#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum {
    SHORT_LETTERS = 40,
    SHORT_LEAST_BYTES = 20,
    THREE_BYTE_LEAD_LEAST_SECOND = 0xA0,
    FOUR_BYTE_LEAD_LEAST_SECOND = 0x90
};

core_str_t calendar_view_padded(const char *bytes, size_t capacity) {
    size_t length = 0;
    while (length < capacity && bytes[length] != '\0') length++;
    return (core_str_t){bytes, length};
}

bool calendar_view_valid_utf8(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t position = 0;
    while (position < text.len) {
        size_t length = json_utf8_seq_len(bytes + position, text.len - position);
        if (length == 0) return false;
        position += length;
    }
    return true;
}

bool calendar_view_put_plain(rows *builder, uint8_t key, core_str_t text) {
    if (text.len == 0) {
        rows_literal(builder, "(no name)");
        return true;
    }
    if (!calendar_view_valid_utf8(text)) return false;
    rows_text_masked(builder, key, text, ROWS_MASK_SPACE);
    return true;
}

const venue_calendar_brand *calendar_view_brand_record(const venue_calendar_calendar *calendar, uint8_t brand) {
    const venue_calendar_brand *record = venue_calendar_brand_of(calendar, brand);
    return record != NULL && record->brand == brand ? record : NULL;
}

static bool calendar_view_is_blank(char byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

static bool calendar_view_cut_tail(const unsigned char *bytes, size_t count) {
    unsigned char probe[UTF8_MAX_LENGTH];
    if (count == 0u || count >= sizeof probe) return false;
    memcpy(probe, bytes, count);
    for (size_t fill = count; fill < sizeof probe; fill++) probe[fill] = UTF8_CONTINUATION;
    if (count == 1u && bytes[0] == UTF8_THREE_BYTE_LEAD) probe[1] = THREE_BYTE_LEAD_LEAST_SECOND;
    if (count == 1u && bytes[0] == UTF8_FOUR_BYTE_LEAD) probe[1] = FOUR_BYTE_LEAD_LEAST_SECOND;
    return json_utf8_seq_len(probe, sizeof probe) > count;
}

static size_t calendar_view_utf8_prefix(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t position = 0;
    while (position < text.len) {
        size_t step = json_utf8_seq_len(bytes + position, text.len - position);
        if (step == 0u) break;
        position += step;
    }
    return position;
}

static size_t calendar_view_trim_end(const char *bytes, size_t limit) {
    size_t place = limit;
    while (place > 0u && !calendar_view_is_blank(bytes[place - 1u])) place--;
    while (place > 0u && (calendar_view_is_blank(bytes[place - 1u]) || bytes[place - 1u] == ',')) place--;
    return place;
}

static calendar_view_title calendar_view_copy_title(const char *source, size_t length, bool ellipsis) {
    static const char mark[] = "\xE2\x80\xA6";
    calendar_view_title result = {0};
    if (length > VENUE_CALENDAR_TEXT) return result;
    if (length > 0u) memcpy(result.bytes, source, length);
    if (ellipsis) {
        memcpy(result.bytes + length, mark, sizeof mark - 1u);
        length += sizeof mark - 1u;
    }
    result.len = length;
    return result;
}

calendar_view_title calendar_view_name(const venue_calendar_entry *entry) {
    static const char empty[] = "(no name)";
    static const char broken[] = "(cannot be shown)";
    if (entry == NULL) return calendar_view_copy_title(empty, sizeof empty - 1u, false);
    core_str_t raw = calendar_view_padded(entry->name, sizeof entry->name);
    if (raw.len == 0u) return calendar_view_copy_title(empty, sizeof empty - 1u, false);
    size_t prefix = calendar_view_utf8_prefix(raw);
    const unsigned char *bytes = (const unsigned char *)raw.ptr;
    bool torn = raw.len == VENUE_CALENDAR_TEXT && calendar_view_cut_tail(bytes + prefix, raw.len - prefix);
    if (prefix < raw.len && !torn) return calendar_view_copy_title(broken, sizeof broken - 1u, false);
    size_t kept = 0;
    bool cut = venue_calendar_name_cut(raw, &kept);
    return calendar_view_copy_title(raw.ptr, kept, cut);
}

void calendar_view_shorten(calendar_view_title *name) {
    static const char mark[] = "\xE2\x80\xA6";
    const unsigned char *bytes = (const unsigned char *)name->bytes;
    size_t place = 0;
    for (size_t letters = 0; letters < SHORT_LETTERS && place < name->len; letters++) {
        size_t step = json_utf8_seq_len(bytes + place, name->len - place);
        if (step == 0u) return;
        place += step;
    }
    if (place >= name->len) return;
    size_t word = calendar_view_is_blank(name->bytes[place]) ? place : calendar_view_trim_end(name->bytes, place);
    name->len = word < SHORT_LEAST_BYTES ? place : word;
    if (name->len + sizeof mark - 1u > sizeof name->bytes) return;
    memcpy(name->bytes + name->len, mark, sizeof mark - 1u);
    name->len += sizeof mark - 1u;
}
