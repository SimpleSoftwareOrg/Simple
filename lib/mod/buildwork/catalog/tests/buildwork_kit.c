#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/nameno/nameno.h"
#include "lib/fmt/sha256/sha256.h"

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static bool starts_with_digit(core_str_t text) {
    uint64_t digit = 0;
    return text.len > 0 && core_parse_u64((core_str_t){text.ptr, 1}, &digit);
}

uint32_t buildwork_kit_width(ev_scalar scalar) {
    if (scalar == EV_U8) return 1;
    if (scalar == EV_U16) return 2;
    return scalar == EV_U32 ? 4 : 8;
}

void buildwork_kit_set(unsigned char *place, uint32_t width, uint64_t value) {
    memcpy(place, &value, width);
}

static bool put_digest(unsigned char *place, core_str_t value) {
    memset(place, 0, SHA256_BYTES);
    if (core_str_eq(value, word("0"))) return true;
    return core_str_starts_with(value, word("d:")) && sha256_of(value.ptr, value.len, place);
}

static bool put_value(const buildwork_kit_field *field, unsigned char *place, core_str_t value) {
    uint64_t number = 0;
    if (field->count == SHA256_BYTES) return put_digest(place, value);
    if (starts_with_digit(value) && !core_parse_u64(value, &number)) return false;
    if (!starts_with_digit(value)) {
        core_str_t name = value;
        if (core_str_starts_with(value, word("n:"))) name = (core_str_t){value.ptr + 2, value.len - 2};
        if (field->scalar != EV_U64 || !nameno_of(name, &number)) return false;
    }
    uint32_t width = buildwork_kit_width(field->scalar);
    if (width < sizeof number && number >> 8 * width != 0) return false;
    buildwork_kit_set(place, width, number);
    return true;
}

static bool put_field(buildwork_kit_record *record, core_str_t name, core_str_t value) {
    const buildwork_kit_layout *layout = &buildwork_kit_layouts[record->entry];
    for (size_t index = 0; index < layout->field_count; index++) {
        const buildwork_kit_field *field = &layout->fields[index];
        if (core_str_eq(name, word(field->name))) return put_value(field, record->bytes + field->offset, value);
    }
    return false;
}

static uint32_t behind_it(const buildwork_kit_record *record) {
    const buildwork_kit_layout *layout = &buildwork_kit_layouts[record->entry];
    for (size_t index = 0; index < layout->field_count; index++) {
        const buildwork_kit_field *field = &layout->fields[index];
        uint32_t count = record->bytes[field->offset] + 256u * record->bytes[field->offset + 1];
        if (field->role == EV_TAIL_PART) return count;
        if (field->role == EV_TAIL_COUNT) return count * layout->row_bytes;
    }
    return 0;
}

static bool put_fields(buildwork_kit_record *record, core_str_t rest) {
    while (rest.len > 0) {
        core_str_t pair;
        core_str_t name;
        core_str_t value;
        core_str_split_once(rest, word(" "), &pair, &rest);
        if (!core_str_split_once(pair, word("="), &name, &value) || !put_field(record, name, value)) return false;
    }
    record->length = buildwork_kit_layouts[record->entry].fixed_bytes + behind_it(record);
    return record->length < BUILDWORK_KIT_BYTES;
}

bool buildwork_kit_change(buildwork_kit_record *record, const char *changes) {
    return put_fields(record, word(changes));
}

static bool put_row(const buildwork_kit_layout *layout, unsigned char *place, core_str_t row) {
    core_str_t rest = core_str_trim(row);
    for (size_t index = 0; index + 1 < layout->row_count && rest.len > 0; index++) {
        core_str_t value;
        core_str_split_once(rest, word("/"), &value, &rest);
        if (!put_value(&layout->row[index], place + layout->row[index].offset, value)) return false;
    }
    return rest.len == 0;
}

static bool put_many(unsigned char *rows, uint64_t many) {
    if (many > BUILDWORK_REDS_ROOM) return false;
    for (uint64_t index = 0; index < many; index++) {
        buildwork_red red = {.check = index + 1, .status = BUILDWORK_STATUS_FAILED, .modes = BUILDWORK_MODE_RELEASE};
        memcpy(rows + index * sizeof red, &red, sizeof red);
    }
    return true;
}

static bool put_rows(buildwork_kit_record *record, core_str_t rest) {
    const buildwork_kit_layout *layout = &buildwork_kit_layouts[record->entry];
    core_str_t text = core_str_trim(rest);
    uint32_t place = layout->fixed_bytes;
    uint64_t many = 0;
    if (core_str_starts_with(text, word("<"))) {
        if (!core_parse_u64((core_str_t){text.ptr + 1, text.len - 2}, &many) || !put_many(record->bytes + place, many)) return false;
        return record->length == place + many * layout->row_bytes;
    }
    while (text.len > 0) {
        core_str_t row;
        core_str_split_once(text, word(","), &row, &text);
        if (place + layout->row_bytes > record->length || !put_row(layout, record->bytes + place, row)) return false;
        place += layout->row_bytes;
    }
    return place == record->length;
}

static bool find_entry(core_str_t name, uint32_t *entry) {
    for (*entry = 0; *entry < BUILDWORK_KIT_ENTRIES; ++*entry) {
        core_str_t full = word(buildwork_kit_layouts[*entry].name);
        size_t prefix = sizeof "buildwork." - 1;
        if (core_str_eq(name, (core_str_t){full.ptr + prefix, full.len - prefix})) return true;
    }
    return false;
}

bool buildwork_kit_read(core_str_t line, buildwork_kit_record *record) {
    core_str_t fields;
    core_str_t rows;
    core_str_t number;
    core_str_t name;
    bool has_rows = core_str_split_once(line, word(" |"), &fields, &rows);
    memset(record, 0, sizeof *record);
    core_str_split_once(fields, word(" "), &number, &fields);
    core_str_split_once(fields, word(" "), &name, &fields);
    if (!core_parse_u64(number, &record->number) || !find_entry(name, &record->entry)) return false;
    const buildwork_kit_layout *layout = &buildwork_kit_layouts[record->entry];
    if (layout->tail == EV_TAIL_TEXT) memset(record->bytes + layout->fixed_bytes, 'q', BUILDWORK_QUESTION_MOST);
    if (!put_fields(record, fields)) return false;
    if (layout->tail != EV_TAIL_RECORDS) return !has_rows;
    return put_rows(record, rows);
}
