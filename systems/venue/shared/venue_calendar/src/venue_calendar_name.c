#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { NAME_LETTER_MOST = 4, NAME_LEAST_BYTES = 20 };

static bool name_blank(char byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

static size_t name_lead(core_str_t name) {
    size_t lead = name.len;
    while (lead > 0 && ((unsigned char)name.ptr[lead - 1u] & 0xC0u) == 0x80u) lead--;
    return lead > 0 ? lead - 1u : 0;
}

static size_t name_letter_bytes(unsigned char first) {
    if (first >= 0xF0u) return 4u;
    if (first >= 0xE0u) return 3u;
    return first >= 0xC0u ? 2u : 1u;
}

static size_t name_words(core_str_t name, size_t whole) {
    size_t place = whole;
    while (place > 0 && !name_blank(name.ptr[place - 1u])) place--;
    while (place > 0 && (name_blank(name.ptr[place - 1u]) || name.ptr[place - 1u] == ',')) place--;
    return place >= NAME_LEAST_BYTES ? place : whole;
}

bool venue_calendar_name_cut(core_str_t name, size_t *kept) {
    *kept = name.len;
    if (name.len + NAME_LETTER_MOST <= VENUE_CALENDAR_TEXT) return false;
    size_t lead = name_lead(name);
    size_t width = name_letter_bytes((unsigned char)name.ptr[lead]);
    bool torn = name.len - lead < width;
    size_t whole = torn ? lead : name.len;
    if (!torn && !name_blank(name.ptr[name.len - 1u]) && name.len + width <= VENUE_CALENDAR_TEXT) return false;
    *kept = name_words(name, whole);
    return true;
}
