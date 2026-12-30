#include "lib/fmt/jutf8/jutf8.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { NAME_LEAST_BYTES = 20 };

static bool name_blank(char byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

static size_t name_lead(core_str_t name) {
    size_t lead = name.len;
    while (lead > 0 && ((unsigned char)name.ptr[lead - 1u] & ~UTF8_CONTINUATION_MASK) == UTF8_CONTINUATION) lead--;
    return lead > 0 ? lead - 1u : 0;
}

static size_t name_letter_bytes(unsigned char first) {
    if (first >= UTF8_FOUR_BYTE_LEAD) return UTF8_MAX_LENGTH;
    if (first >= UTF8_THREE_BYTE_LEAD) return UTF8_BMP_MAX_LENGTH;
    return first >= UTF8_TWO_BYTE_LEAD ? UTF8_MULTIBYTE_MIN_LENGTH : 1u;
}

static size_t name_words(core_str_t name, size_t whole) {
    size_t place = whole;
    while (place > 0 && !name_blank(name.ptr[place - 1u])) place--;
    while (place > 0 && (name_blank(name.ptr[place - 1u]) || name.ptr[place - 1u] == ',')) place--;
    return place >= NAME_LEAST_BYTES ? place : whole;
}

bool venue_calendar_name_cut(core_str_t name, size_t *kept) {
    *kept = name.len;
    if (name.len + UTF8_MAX_LENGTH <= VENUE_CALENDAR_TEXT) return false;
    size_t lead = name_lead(name);
    size_t width = name_letter_bytes((unsigned char)name.ptr[lead]);
    bool torn = name.len - lead < width;
    size_t whole = torn ? lead : name.len;
    if (!torn && !name_blank(name.ptr[name.len - 1u]) && name.len + width <= VENUE_CALENDAR_TEXT) return false;
    *kept = name_words(name, whole);
    return true;
}
