#include "lib/mod/explore/exploreplan/tests/exploreplan_story.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/sha256/sha256.h"

enum { TWO_DIGITS = 100, DECIMAL = 10, DECIMAL_MOST = 32 };

static const ev_entry *const story_entries[EXPLOREPLAN_STORY_ENTRIES] = {
    &explore_version_told_entry, &explore_target_entry, &explore_tally_entry, &explore_rested_entry,
    &explore_case_opened_entry, &explore_case_closed_entry, &explore_switched_entry, &explore_refused_entry,
};

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static uint32_t width_of(ev_scalar scalar) {
    if (scalar == EV_U8) return 1;
    if (scalar == EV_U16) return 2;
    return scalar == EV_U32 || scalar == EV_I32 ? 4 : 8;
}

static const ev_field *field_named(const ev_entry *entry, core_str_t name) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (core_str_eq(name, word(entry->fields[index].name))) return &entry->fields[index];
    }
    return NULL;
}

static bool put_value(const ev_field *field, unsigned char *place, core_str_t value) {
    uint64_t number = 0;
    uint32_t width = width_of(field->scalar);
    if (field->count == SHA256_BYTES) {
        return core_str_eq(value, word("0")) ||
               (core_str_starts_with(value, word("d:")) && sha256_of(value.ptr, value.len, place));
    }
    if (!core_parse_u64(value, &number) || (width < sizeof number && number >> 8 * width != 0)) return false;
    memcpy(place, &number, width);
    return true;
}

static uint32_t tail_count(const exploreplan_story_record *record, const ev_field *field) {
    uint16_t count = 0;
    memcpy(&count, record->bytes + field->offset, sizeof count);
    return count;
}

static bool put_fields(exploreplan_story_record *record, core_str_t rest) {
    record->length = record->entry->fixed_bytes;
    while (rest.len > 0) {
        core_str_t pair;
        core_str_t name;
        core_str_t value;
        core_str_split_once(rest, word(" "), &pair, &rest);
        if (!core_str_split_once(pair, word("="), &name, &value)) return false;
        const ev_field *field = field_named(record->entry, name);
        if (field == NULL || !put_value(field, record->bytes + field->offset, value)) return false;
        if (field->role == EV_TAIL_PART) record->length += tail_count(record, field);
    }
    return record->length <= sizeof record->bytes;
}

static bool put_texts(exploreplan_story_record *record, core_str_t rest) {
    uint32_t place = record->entry->fixed_bytes;
    for (uint16_t index = 0; index < record->entry->field_count; index++) {
        core_str_t text;
        const ev_field *field = &record->entry->fields[index];
        if (field->role != EV_TAIL_PART || tail_count(record, field) == 0) continue;
        core_str_split_once(rest, word(" ; "), &text, &rest);
        if (text.len != tail_count(record, field)) return false;
        memcpy(record->bytes + place, text.ptr, text.len);
        place += tail_count(record, field);
    }
    return rest.len == 0;
}

static uint16_t slot_named(core_str_t name) {
    for (uint16_t slot = 0; slot < EXPLOREPLAN_STORY_ENTRIES; slot++) {
        if (core_str_eq(name, word(story_entries[slot]->name + sizeof "explore." - 1))) return slot;
    }
    return EXPLOREPLAN_STORY_ENTRIES;
}

bool exploreplan_story_read(core_str_t line, exploreplan_story_record *record) {
    core_str_t fields;
    core_str_t texts;
    core_str_t number;
    core_str_t name;
    memset(record, 0, sizeof *record);
    core_str_split_once(line, word(" | "), &fields, &texts);
    core_str_split_once(fields, word(" "), &number, &fields);
    core_str_split_once(fields, word(" "), &name, &fields);
    record->slot = slot_named(name);
    if (!core_parse_u64(number, &record->number)) return false;
    if (record->slot == EXPLOREPLAN_STORY_ENTRIES) return true;
    record->entry = story_entries[record->slot];
    return put_fields(record, fields) && put_texts(record, texts);
}

size_t exploreplan_story_repeats(core_str_t line, core_str_t *block) {
    core_str_t count;
    uint64_t many = 0;
    *block = line;
    if (!core_str_starts_with(line, word("x"))) return 1;
    core_str_split_once((core_str_t){line.ptr + 1, line.len - 1}, word(" "), &count, block);
    return core_parse_u64(count, &many) && many < TWO_DIGITS ? many : 0;
}

static size_t put_decimal(char *place, uint64_t value) {
    char digits[DECIMAL_MOST];
    size_t count = 0;
    do {
        digits[count] = "0123456789"[value % DECIMAL];
        count++;
        value /= DECIMAL;
    } while (value != 0);
    for (size_t index = 0; index < count; index++) place[index] = digits[count - 1 - index];
    return count;
}

static size_t put_place(core_str_t *rest, size_t place, char *out) {
    core_str_t first;
    uint64_t base = 0;
    if (core_str_starts_with(*rest, word("##"))) {
        *rest = (core_str_t){rest->ptr + 2, rest->len - 2};
        if (place < DECIMAL) out[0] = '0';
        return place < DECIMAL ? 1 + put_decimal(out + 1, place) : put_decimal(out, place);
    }
    if (core_str_starts_with(*rest, word("("))) {
        core_str_split_once((core_str_t){rest->ptr + 1, rest->len - 1}, word("+#)"), &first, rest);
        return core_parse_u64(first, &base) ? put_decimal(out, base + place) : 0;
    }
    out[0] = rest->ptr[0];
    *rest = (core_str_t){rest->ptr + 1, rest->len - 1};
    return 1;
}

bool exploreplan_story_expand(core_str_t block, size_t place, char room[EXPLOREPLAN_STORY_LINE], core_str_t *line) {
    core_str_t number;
    core_str_t rest;
    uint64_t first = 0;
    if (!core_str_split_once(block, word(" "), &number, &rest) || !core_parse_u64(number, &first)) return false;
    size_t length = put_decimal(room, first + place);
    room[length] = ' ';
    length++;
    while (rest.len > 0 && length + DECIMAL_MOST < EXPLOREPLAN_STORY_LINE) length += put_place(&rest, place, room + length);
    *line = (core_str_t){room, length};
    return rest.len == 0;
}
