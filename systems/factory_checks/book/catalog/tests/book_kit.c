#include "systems/factory_checks/book/catalog/tests/book_kit.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/nameno/nameno.h"
#include "lib/fmt/sha256/sha256.h"

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static core_str_t behind(core_str_t text, size_t mark) {
    return (core_str_t){text.ptr + mark, text.len - mark};
}

uint32_t book_kit_width(ev_scalar scalar) {
    if (scalar == EV_U8) return 1;
    if (scalar == EV_U16) return 2;
    return scalar == EV_U32 ? 4 : 8;
}

void catalog_book_kit_set(unsigned char *place, uint32_t width, uint64_t value) {
    memcpy(place, &value, width);
}

static bool put_digest(unsigned char *place, core_str_t value) {
    memset(place, 0, SHA256_BYTES);
    if (core_str_eq(value, word("0"))) return true;
    bool is_git = core_str_starts_with(value, word("g:"));
    if (!is_git && !core_str_starts_with(value, word("d:"))) return false;
    bool made = sha256_of(value.ptr + 2, value.len - 2, place);
    if (is_git) memset(place + BOOK_GIT_BYTES, 0, SHA256_BYTES - BOOK_GIT_BYTES);
    return made;
}

static bool put_value(const book_kit_field *field, unsigned char *place, core_str_t value) {
    uint64_t number = 0;
    uint32_t width = book_kit_width(field->scalar);
    if (field->count == SHA256_BYTES) return put_digest(place, value);
    if (core_str_starts_with(value, word("n:"))) {
        if (width != sizeof number || !nameno_of(behind(value, 2), &number)) return false;
    } else if (!core_parse_u64(value, &number)) {
        return false;
    }
    if (width < sizeof number && number >> 8 * width != 0) return false;
    catalog_book_kit_set(place, width, number);
    return true;
}

static bool put_field(const book_kit_field *fields, size_t count, unsigned char *base, core_str_t pair) {
    core_str_t name;
    core_str_t value;
    if (!core_str_split_once(pair, word("="), &name, &value)) return false;
    for (size_t index = 0; index < count; index++) {
        if (core_str_eq(name, word(fields[index].name))) return put_value(&fields[index], base + fields[index].offset, value);
    }
    return false;
}

static bool put_fields(const book_kit_field *fields, size_t count, unsigned char *base, core_str_t rest) {
    while (rest.len > 0) {
        core_str_t pair;
        core_str_halve(rest, word(" "), &pair, &rest);
        if (!put_field(fields, count, base, pair)) return false;
    }
    return true;
}

bool catalog_book_kit_apply(book_kit_record *record, const book_kit_change *change) {
    const book_kit_layout *layout = &book_kit_layouts[record->entry];
    if (change->head != NULL && !put_fields(layout->fields, layout->field_count, record->bytes, word(change->head))) return false;
    return change->row == NULL || put_fields(layout->row, layout->row_count, record->bytes + layout->fixed_bytes, word(change->row));
}

static bool put_rows(book_kit_record *record, core_str_t rest) {
    const book_kit_layout *layout = &book_kit_layouts[record->entry];
    while (rest.len > 0) {
        core_str_t row;
        core_str_halve(rest, word(", "), &row, &rest);
        if (record->length + layout->row_bytes > BOOK_KIT_BYTES) return false;
        if (!put_fields(layout->row, layout->row_count, record->bytes + record->length, row)) return false;
        record->length += layout->row_bytes;
    }
    return true;
}

static bool put_text(book_kit_record *record, core_str_t text) {
    if (text.len > BOOK_KIT_BYTES - record->length) return false;
    for (size_t index = 0; index < text.len; index++) {
        record->bytes[record->length] = (unsigned char)text.ptr[index];
        record->length++;
    }
    return true;
}

static bool put_tail(book_kit_record *record, core_str_t tail) {
    const book_kit_layout *layout = &book_kit_layouts[record->entry];
    if (layout->tail == EV_TAIL_TEXT) return put_text(record, tail);
    return layout->tail == EV_TAIL_RECORDS ? put_rows(record, tail) : tail.len == 0;
}

static bool find_entry(core_str_t name, uint32_t *entry) {
    for (*entry = 0; *entry < BOOK_KIT_ENTRIES; ++*entry) {
        if (core_str_eq(name, behind(word(book_kit_layouts[*entry].name), sizeof "book." - 1))) return true;
    }
    return false;
}

bool book_kit_read(core_str_t line, book_kit_record *record) {
    core_str_t fields;
    core_str_t tail;
    core_str_t number;
    core_str_t name;
    memset(record, 0, sizeof *record);
    if (!core_str_split_once(line, word(" | "), &fields, &tail)) tail = (core_str_t){0};
    core_str_halve(fields, word(" "), &number, &fields);
    core_str_halve(fields, word(" "), &name, &fields);
    if (!core_parse_u64(number, &record->number) || !find_entry(name, &record->entry)) return false;
    const book_kit_layout *layout = &book_kit_layouts[record->entry];
    record->length = layout->fixed_bytes;
    return put_fields(layout->fields, layout->field_count, record->bytes, fields) && put_tail(record, tail);
}
