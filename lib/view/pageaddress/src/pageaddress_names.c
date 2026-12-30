#include <stddef.h>

#include "lib/view/pageaddress/src/pageaddress_internal.h"

static bool row_id_byte_fits(unsigned char byte) {
    bool letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
    return letter || (byte >= '0' && byte <= '9') || byte == '.' || byte == '_' || byte == '-';
}

bool pageaddress_row_id_fits(core_str_t text) {
    if (text.len == 0 || text.len > PAGEADDRESS_ROW_ID_BYTES) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!row_id_byte_fits((unsigned char)text.ptr[index])) return false;
    }
    return true;
}

static bool is_after(core_str_t text) {
    core_str_t key = {NULL, 0};
    core_str_t row = {NULL, 0};
    if (!core_str_split_once(text, core_str_from_cstr("."), &key, &row)) return false;
    return pageaddress_is_name(key) && pageaddress_row_id_fits(row);
}

static core_str_t number_of_try(core_str_t text) {
    core_str_t number = text;
    core_str_t side = {NULL, 0};
    bool sided = core_str_split_once(text, core_str_from_cstr("."), &number, &side);
    return sided && core_str_eq(side, core_str_from_cstr("before")) ? number : text;
}

static bool is_span(core_str_t text) {
    return core_str_eq(text, core_str_from_cstr("week")) || core_str_eq(text, core_str_from_cstr("month")) ||
           core_str_eq(text, core_str_from_cstr("last_month"));
}

static bool is_from_shape(core_str_t text) {
    return text.len > 0 && text.len <= PAGEADDRESS_TEXT_BYTES && text.ptr[0] == '/';
}

typedef struct name_row {
    const char *word;
    bool (*accepts)(core_str_t text);
    uint8_t kind;
} name_row;

static const name_row names[] = {
    [PAGEADDRESS_AFTER] = {"after", is_after, PAGEADDRESS_KIND_COUNT},
    [PAGEADDRESS_FROM] = {"from", is_from_shape, PAGEADDRESS_KIND_COUNT},
    [PAGEADDRESS_PICK] = {"pick", NULL, PAGEADDRESS_KIND_NAME},
    [PAGEADDRESS_TRY] = {"try", NULL, PAGEADDRESS_KIND_NUMBER},
    [PAGEADDRESS_PART] = {"part", NULL, PAGEADDRESS_KIND_NUMBER},
    [PAGEADDRESS_ON] = {"on", pageaddress_row_id_fits, PAGEADDRESS_KIND_COUNT},
    [PAGEADDRESS_NIGHT] = {"night", NULL, PAGEADDRESS_KIND_NIGHT},
    [PAGEADDRESS_MONTH] = {"month", NULL, PAGEADDRESS_KIND_MONTH},
    [PAGEADDRESS_SPAN] = {"span", is_span, PAGEADDRESS_KIND_COUNT},
};

bool pageaddress_name_accepts(uint8_t name, core_str_t value) {
    if (name < PAGEADDRESS_AFTER || name > PAGEADDRESS_SPAN) return false;
    if (names[name].accepts == NULL) return pageaddress_kind_accepts(names[name].kind, name == PAGEADDRESS_TRY ? number_of_try(value) : value);
    return names[name].accepts(value);
}

bool pageaddress_name_find(core_str_t word, uint8_t *name) {
    for (uint8_t index = PAGEADDRESS_AFTER; index <= PAGEADDRESS_SPAN; index++) {
        if (core_str_eq(word, core_str_from_cstr(names[index].word))) {
            *name = index;
            return true;
        }
    }
    return false;
}

core_str_t pageaddress_name_word(uint8_t name) {
    if (name < PAGEADDRESS_AFTER || name > PAGEADDRESS_SPAN) return (core_str_t){NULL, 0};
    return core_str_from_cstr(names[name].word);
}
