#include "systems/factory_faults/fault/catalog/tests/fault_kit.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/nameno/nameno.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_faults/fault/catalog/fault_sound.h"

enum { NAME_ROOM = 256, GIT_BYTES = 20 };

static const uint64_t HOUR_US = 3600000000;
static char name_room[NAME_ROOM];
static fault_kit_record changed;

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static core_str_t behind(core_str_t text, size_t bytes) {
    return (core_str_t){text.ptr + bytes, text.len - bytes};
}

uint32_t fault_kit_width(ev_scalar scalar) {
    if (scalar == EV_U8) return 1;
    if (scalar == EV_U16) return 2;
    return scalar == EV_U32 ? 4 : 8;
}

static bool put_digest(unsigned char *place, core_str_t value) {
    memset(place, 0, SHA256_BYTES);
    if (core_str_eq(value, word("0"))) return true;
    if (!sha256_of(value.ptr, value.len, place)) return false;
    if (core_str_starts_with(value, word("g:"))) memset(place + GIT_BYTES, 0, SHA256_BYTES - GIT_BYTES);
    return core_str_starts_with(value, word("g:")) || core_str_starts_with(value, word("d:"));
}

static bool number_of_name(core_str_t name, uint64_t *number) {
    if (name.len > sizeof name_room) return false;
    memcpy(name_room, name.ptr, name.len);
    for (size_t place = 0; place < name.len; place++) {
        if (name_room[place] == '+') name_room[place] = ' ';
    }
    return nameno_of((core_str_t){name_room, name.len}, number);
}

static bool number_of(core_str_t value, uint64_t *number) {
    if (core_str_starts_with(value, word("n:"))) return number_of_name(behind(value, 2), number);
    if (!core_str_starts_with(value, word("h"))) return core_parse_u64(value, number);
    if (!core_parse_u64(behind(value, 1), number)) return false;
    *number *= HOUR_US;
    return true;
}

static bool put_number(const fault_kit_field *field, unsigned char *bytes, uint64_t number) {
    uint32_t width = fault_kit_width(field->scalar);
    if (width < sizeof number && number >> 8 * width != 0) return false;
    memcpy(bytes + field->offset, &number, width);
    return true;
}

static bool put_key(const fault_kit_field *field, unsigned char *bytes, core_str_t value) {
    core_str_t sequence;
    core_str_t term;
    uint64_t number = 0;
    uint64_t epoch = 1;
    if (core_str_split_once(value, word("/"), &sequence, &term) && !core_parse_u64(term, &epoch)) return false;
    if (!core_parse_u64(sequence, &number)) return false;
    if (number == 0) epoch = 0;
    return put_number(&field[0], bytes, number) && put_number(&field[1], bytes, number == 0 ? 0 : 1) && put_number(&field[2], bytes, epoch);
}

static bool is_key(const fault_kit_field *field, core_str_t name) {
    core_str_t full = word(field->name);
    return core_str_starts_with(full, name) && core_str_eq(behind(full, name.len), word(".seq"));
}

static bool put_field(fault_kit_record *record, core_str_t name, core_str_t value) {
    const fault_kit_layout *layout = &fault_kit_layouts[record->entry];
    for (size_t index = 0; index < layout->field_count; index++) {
        const fault_kit_field *field = &layout->fields[index];
        uint64_t number = 0;
        if (is_key(field, name)) return put_key(field, record->bytes, value);
        if (!core_str_eq(name, word(field->name))) continue;
        if (field->count == SHA256_BYTES) return put_digest(record->bytes + field->offset, value);
        return number_of(value, &number) && put_number(field, record->bytes, number);
    }
    return false;
}

static bool put_fields(fault_kit_record *record, core_str_t rest) {
    while (rest.len > 0) {
        core_str_t pair;
        core_str_t name;
        core_str_t value;
        core_str_split_once(rest, word(" "), &pair, &rest);
        if (!core_str_split_once(pair, word("="), &name, &value) || !put_field(record, name, value)) return false;
    }
    return true;
}

bool fault_kit_change_to(fault_kit_record *record, const char *changes) {
    return put_fields(record, word(changes));
}

static bool put_texts(fault_kit_record *record, core_str_t rest) {
    const fault_kit_layout *layout = &fault_kit_layouts[record->entry];
    record->length = layout->fixed_bytes;
    for (size_t index = 0; index < layout->field_count; index++) {
        uint16_t bytes = 0;
        core_str_t text;
        if (layout->fields[index].role != EV_TAIL_PART) continue;
        memcpy(&bytes, record->bytes + layout->fields[index].offset, sizeof bytes);
        if (bytes == 0) continue;
        core_str_split_once(rest, word("; "), &text, &rest);
        if (text.len != bytes || record->length + text.len >= sizeof record->bytes) return false;
        memcpy(record->bytes + record->length, text.ptr, text.len);
        record->length += bytes;
    }
    return rest.len == 0;
}

static bool find_entry(core_str_t name, uint32_t *entry) {
    for (*entry = 0; *entry < FAULT_KIT_ENTRIES; ++*entry) {
        if (core_str_eq(name, behind(word(fault_kit_layouts[*entry].name), sizeof "fault." - 1))) return true;
    }
    return false;
}

bool fault_kit_read(core_str_t line, fault_kit_record *record) {
    core_str_t fields;
    core_str_t texts;
    core_str_t number;
    core_str_t name;
    core_str_split_once(line, word(" | "), &fields, &texts);
    memset(record, 0, sizeof *record);
    core_str_split_once(fields, word(" "), &number, &fields);
    core_str_split_once(fields, word(" "), &name, &fields);
    if (!core_parse_u64(number, &record->number) || !find_entry(name, &record->entry)) return false;
    return put_fields(record, fields) && put_texts(record, texts);
}

bool fault_kit_is_valid(const fault_kit_record *record) {
    const ev_entry *entry = fault_catalog.entries[record->entry];
    if (evcat_layout(entry, record->bytes, record->length) != EVCAT_VALID) return false;
    return evcat_values(entry, record->bytes, record->length) == EVCAT_VALID;
}

bool fault_kit_is_sound(const fault_kit_record *record) {
    return fault_sound(fault_catalog.entries[record->entry], record->bytes, record->length);
}

bool fault_kit_line_is_sound(const char *line) {
    return fault_kit_read(word(line), &changed) && fault_kit_is_valid(&changed) && fault_kit_is_sound(&changed);
}

const char *fault_kit_wrong(const fault_kit_change *change, bool want) {
    const char *line = fault_kit_good[change->line];
    if (!fault_kit_line_is_sound(line)) return line;
    if (!fault_kit_change_to(&changed, change->changes)) return "this change cannot be read";
    if (!fault_kit_is_valid(&changed)) return "the ranges refuse this change already";
    return fault_kit_is_sound(&changed) == want ? "" : change->changes;
}
