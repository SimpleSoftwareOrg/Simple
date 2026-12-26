#include "lib/mod/explore/catalog/tests/explore_kit.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/sha256/sha256.h"

enum { ROW_VALUES = 5, TWO_DIGITS = 100, DECIMAL = 10 };

static explore_kit_record changed;

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

uint32_t explore_kit_width(ev_scalar scalar) {
    if (scalar == EV_U8) return 1;
    if (scalar == EV_U16) return 2;
    return scalar == EV_U32 || scalar == EV_I32 ? 4 : 8;
}

uint64_t explore_kit_number(const unsigned char *place, uint32_t width) {
    uint64_t number = 0;
    for (uint32_t index = width; index > 0; index--) number = number << 8 | place[index - 1];
    return number;
}

void explore_kit_put(unsigned char *place, uint32_t width, uint64_t value) {
    memcpy(place, &value, width);
}

const explore_kit_field *explore_kit_find(uint32_t entry, core_str_t name) {
    const explore_kit_layout *layout = &explore_kit_layouts[entry];
    for (size_t index = 0; index < layout->field_count; index++) {
        if (core_str_eq(name, word(layout->fields[index].name))) return &layout->fields[index];
    }
    return NULL;
}

uint32_t explore_kit_length(uint32_t entry, const unsigned char *bytes) {
    const explore_kit_layout *layout = &explore_kit_layouts[entry];
    uint32_t length = layout->fixed_bytes;
    for (size_t index = 0; index < layout->field_count; index++) {
        const explore_kit_field *field = &layout->fields[index];
        uint32_t count = bytes[field->offset] + 256u * bytes[field->offset + 1];
        if (field->role == EV_TAIL_PART) length += count;
        if (field->role == EV_TAIL_COUNT) length += count * layout->row_bytes;
    }
    return length;
}

static bool put_digest(unsigned char *place, core_str_t value) {
    memset(place, 0, SHA256_BYTES);
    if (core_str_eq(value, word("0"))) return true;
    return core_str_starts_with(value, word("d:")) && sha256_of(value.ptr, value.len, place);
}

static bool put_value(const explore_kit_field *field, unsigned char *place, core_str_t value) {
    uint64_t number = 0;
    uint32_t width = explore_kit_width(field->scalar);
    if (field->count == SHA256_BYTES) return put_digest(place, value);
    if (!core_parse_u64(value, &number) || (width < sizeof number && number >> 8 * width != 0)) return false;
    explore_kit_put(place, width, number);
    return true;
}

static bool put_fields(explore_kit_record *record, core_str_t rest) {
    while (rest.len > 0) {
        core_str_t pair;
        core_str_t name;
        core_str_t value;
        core_str_split_once(rest, word(" "), &pair, &rest);
        if (!core_str_split_once(pair, word("="), &name, &value)) return false;
        const explore_kit_field *field = explore_kit_find(record->entry, name);
        if (field == NULL || !put_value(field, record->bytes + field->offset, value)) return false;
    }
    record->length = explore_kit_length(record->entry, record->bytes);
    return record->length <= sizeof record->bytes;
}

static bool put_texts(explore_kit_record *record, core_str_t rest) {
    const explore_kit_layout *layout = &explore_kit_layouts[record->entry];
    uint32_t place = layout->fixed_bytes;
    for (size_t index = 0; index < layout->field_count; index++) {
        core_str_t text;
        const unsigned char *at_count = record->bytes + layout->fields[index].offset;
        uint32_t count = layout->fields[index].role == EV_TAIL_PART ? at_count[0] + 256u * at_count[1] : 0;
        if (count == 0) continue;
        core_str_split_once(rest, word(" ; "), &text, &rest);
        if (text.len != count) return false;
        memcpy(record->bytes + place, text.ptr, text.len);
        place += count;
    }
    return rest.len == 0;
}

static bool put_row(unsigned char *place, core_str_t rest) {
    static const size_t order[ROW_VALUES] = {0, 2, 3, 4, 1};
    const explore_kit_layout *layout = &explore_kit_layouts[EXPLORE_KIT_JUDGED];
    for (size_t index = 0; index < ROW_VALUES; index++) {
        core_str_t value;
        const explore_kit_field *field = &layout->row[order[index]];
        core_str_split_once(rest, word("."), &value, &rest);
        if (!put_value(field, place + field->offset, value)) return false;
    }
    return rest.len == 0;
}

static bool put_rows(explore_kit_record *record, core_str_t rest) {
    uint32_t place = EXPLORE_JUDGED_BYTES;
    while (rest.len > 0) {
        core_str_t row;
        core_str_split_once(rest, word(", "), &row, &rest);
        if (place + EXPLORE_JUDGED_ROW_BYTES > record->length || !put_row(record->bytes + place, row)) return false;
        place += EXPLORE_JUDGED_ROW_BYTES;
    }
    return place == record->length;
}

static bool find_entry(core_str_t name, uint32_t *entry) {
    for (*entry = 0; *entry < EXPLORE_KIT_ENTRIES; ++*entry) {
        if (core_str_eq(name, word(explore_kit_layouts[*entry].name + sizeof "explore." - 1))) return true;
    }
    return false;
}

bool explore_kit_read(core_str_t line, explore_kit_record *record) {
    core_str_t fields;
    core_str_t texts;
    core_str_t number;
    core_str_t name;
    memset(record, 0, sizeof *record);
    core_str_split_once(line, word(" | "), &fields, &texts);
    core_str_split_once(fields, word(" "), &number, &fields);
    core_str_split_once(fields, word(" "), &name, &fields);
    if (!core_parse_u64(number, &record->number) || !find_entry(name, &record->entry) || !put_fields(record, fields)) return false;
    return record->entry == EXPLORE_KIT_JUDGED ? put_rows(record, texts) : put_texts(record, texts);
}

bool explore_kit_is_sound_with(const char *line, const char *changes) {
    if (!explore_kit_read(word(line), &changed) || !put_fields(&changed, word(changes))) return false;
    return explore_kit_is_sound(&changed);
}

size_t explore_kit_repeats(core_str_t line, core_str_t *block) {
    core_str_t count;
    uint64_t many = 0;
    *block = line;
    if (!core_str_starts_with(line, word("x"))) return 1;
    core_str_split_once((core_str_t){line.ptr + 1, line.len - 1}, word(" "), &count, block);
    return core_parse_u64(count, &many) && many < TWO_DIGITS ? many : 0;
}

static size_t put_decimal(char *place, uint64_t value) {
    char digits[EXPLORE_DIGEST_BYTES];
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

bool explore_kit_expand(core_str_t block, size_t place, char room[EXPLORE_KIT_LINE], core_str_t *line) {
    core_str_t number;
    core_str_t rest;
    uint64_t first = 0;
    if (!core_str_split_once(block, word(" "), &number, &rest) || !core_parse_u64(number, &first)) return false;
    size_t length = put_decimal(room, first + place);
    room[length] = ' ';
    length++;
    while (rest.len > 0 && length + EXPLORE_DIGEST_BYTES < EXPLORE_KIT_LINE) length += put_place(&rest, place, room + length);
    *line = (core_str_t){room, length};
    return rest.len == 0;
}
