#include "lib/mod/resilience/catalog/tests/resilience_kit.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/mod/resilience/catalog/resilience_layout.h"
#include "lib/rt/evcat/evcat.h"

static resilience_kit_layout layout;

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

core_str_t resilience_kit_next(core_str_t *rest, const char *mark) {
    core_str_t part;
    core_str_halve(*rest, word(mark), &part, rest);
    return part;
}

static bool next_number(core_str_t *rest, uint64_t *number) {
    return core_parse_u64(resilience_kit_next(rest, " "), number);
}

static bool next_small(core_str_t *rest, uint32_t *small) {
    uint64_t number = 0;
    if (!next_number(rest, &number) || number > UINT32_MAX) return false;
    *small = number & UINT32_MAX;
    return true;
}

uint32_t resilience_kit_width(core_str_t scalar) {
    if (core_str_eq(scalar, word("u8")) || core_str_eq(scalar, word("char"))) return 1;
    if (core_str_eq(scalar, word("u16"))) return 2;
    return core_str_eq(scalar, word("u32")) ? 4 : 8;
}

void resilience_kit_put(unsigned char *place, uint32_t width, uint64_t value) {
    memcpy(place, &value, width);
}

static bool read_field(core_str_t line, uint32_t entry) {
    resilience_kit_field *field = &layout.fields[layout.count];
    if (layout.count == RESILIENCE_KIT_FIELDS) return false;
    field->name = resilience_kit_next(&line, " ");
    field->entry = entry;
    if (!next_small(&line, &field->offset)) return false;
    field->scalar = resilience_kit_next(&line, " ");
    if (!next_small(&line, &field->count)) return false;
    field->bounded = !core_str_eq(line, word("any"));
    layout.count++;
    return !field->bounded || (next_number(&line, &field->low) && next_number(&line, &field->high));
}

static bool read_line(core_str_t line, uint32_t *entries) {
    uint32_t place = 0;
    core_str_t rest = line;
    if (core_str_starts_with(line, word("field "))) {
        core_str_halve(rest, word(" "), NULL, &rest);
        return *entries > 0 && read_field(rest, *entries - 1);
    }
    if (!next_small(&rest, &place) || place != *entries || place >= RESILIENCE_KIT_ENTRIES) return false;
    layout.names[place] = resilience_kit_next(&rest, " ");
    ++*entries;
    return next_small(&rest, &layout.bytes[place]);
}

const resilience_kit_layout *resilience_kit_read_layout(void) {
    core_str_t rest = {(const char *)resilience_layout, resilience_layout_len};
    uint32_t entries = 0;
    if (layout.whole) return &layout;
    memset(&layout, 0, sizeof layout);
    while (rest.len > 0) {
        if (!read_line(resilience_kit_next(&rest, "\n"), &entries)) return &layout;
    }
    layout.whole = entries == RESILIENCE_KIT_ENTRIES && layout.count == RESILIENCE_KIT_FIELDS;
    return &layout;
}

bool resilience_kit_entry(core_str_t name, uint32_t *entry) {
    const resilience_kit_layout *known = resilience_kit_read_layout();
    for (*entry = 0; *entry < RESILIENCE_KIT_ENTRIES; ++*entry) {
        if (core_str_eq(name, known->names[*entry])) return true;
    }
    return false;
}

const resilience_kit_field *resilience_kit_find(uint32_t entry, core_str_t name) {
    const resilience_kit_layout *known = resilience_kit_read_layout();
    for (uint32_t index = 0; index < known->count; index++) {
        const resilience_kit_field *field = &known->fields[index];
        if (field->entry == entry && core_str_eq(field->name, name)) return field;
    }
    return NULL;
}

static bool is_machine_set(core_str_t name) {
    static const char *const names[] = {"whole", "voters", "votes", "forgot", "machines"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (core_str_eq(name, word(names[index]))) return true;
    }
    return false;
}

static bool read_machines(core_str_t value, uint64_t *machines) {
    while (value.len > 0) {
        uint64_t machine = 0;
        if (!core_parse_u64(resilience_kit_next(&value, "+"), &machine) || machine >= 64) return false;
        *machines |= UINT64_C(1) << machine;
    }
    return true;
}

static bool read_value(const resilience_kit_field *field, core_str_t value, uint64_t *number) {
    const uint64_t second_us = 1000000;
    if (is_machine_set(field->name)) return read_machines(value, number);
    if (value.len < 2 || value.ptr[value.len - 1] != 's') return core_parse_u64(value, number);
    if (!core_parse_u64((core_str_t){value.ptr, value.len - 1}, number) || *number > UINT32_MAX) return false;
    *number *= second_us;
    return true;
}

static bool put_token(resilience_kit_record *record, core_str_t token) {
    const resilience_kit_field *field = resilience_kit_find(record->entry, resilience_kit_next(&token, "="));
    uint64_t number = 0;
    if (field == NULL) return false;
    unsigned char *place = record->bytes + field->offset;
    if (field->count > 1) {
        if (token.len > field->count) return false;
        memcpy(place, token.ptr, token.len);
        return true;
    }
    uint32_t width = resilience_kit_width(field->scalar);
    if (!read_value(field, token, &number) || (width < sizeof number && number >> 8 * width != 0)) return false;
    resilience_kit_put(place, width, number);
    return true;
}

bool resilience_kit_read(core_str_t line, resilience_kit_record *record) {
    memset(record, 0, sizeof *record);
    if (!resilience_kit_entry(resilience_kit_next(&line, " "), &record->entry)) return false;
    while (line.len > 0) {
        if (!put_token(record, resilience_kit_next(&line, " "))) return false;
    }
    return true;
}

bool resilience_kit_valid(const resilience_kit_record *record) {
    const ev_entry *entry = resilience_library.entries[record->entry];
    uint32_t bytes = entry->fixed_bytes;
    return evcat_layout(entry, record->bytes, bytes) == EVCAT_VALID && evcat_values(entry, record->bytes, bytes) == EVCAT_VALID;
}
