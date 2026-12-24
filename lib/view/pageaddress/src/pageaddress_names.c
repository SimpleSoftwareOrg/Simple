#include <stddef.h>

#include "lib/view/pageaddress/src/pageaddress_internal.h"

static bool row_id_byte_fits(char byte) {
    bool letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
    return letter || (byte >= '0' && byte <= '9') || byte == '.' || byte == '_' || byte == '-';
}

static bool is_row_id(core_str_t text) {
    if (text.len == 0 || text.len > PAGEADDRESS_ROW_ID_BYTES) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!row_id_byte_fits(text.ptr[index])) return false;
    }
    return true;
}

static bool is_after(core_str_t text) {
    core_str_t key = {NULL, 0};
    core_str_t row = {NULL, 0};
    if (!core_str_split_once(text, core_str_from_cstr("."), &key, &row)) return false;
    return pageaddress_kind_accepts(PAGEADDRESS_KIND_NAME, key) && is_row_id(row);
}

static bool is_span(core_str_t text) {
    return core_str_eq(text, core_str_from_cstr("week")) || core_str_eq(text, core_str_from_cstr("month")) ||
           core_str_eq(text, core_str_from_cstr("last_month"));
}

static bool is_from_shape(core_str_t text) {
    return text.len > 0 && text.len <= PAGEADDRESS_PATH_BYTES && text.ptr[0] == '/';
}

static bool is_pick(core_str_t text) {
    return pageaddress_kind_accepts(PAGEADDRESS_KIND_NAME, text);
}

static bool is_count(core_str_t text) {
    return pageaddress_kind_accepts(PAGEADDRESS_KIND_NUMBER, text);
}

static bool is_night_value(core_str_t text) {
    return pageaddress_kind_accepts(PAGEADDRESS_KIND_NIGHT, text);
}

static bool is_month_value(core_str_t text) {
    return pageaddress_kind_accepts(PAGEADDRESS_KIND_MONTH, text);
}

typedef struct name_row {
    const char *word;
    bool (*accepts)(core_str_t text);
} name_row;

static const name_row names[] = {
    [PAGEADDRESS_AFTER] = {"after", is_after},
    [PAGEADDRESS_FROM] = {"from", is_from_shape},
    [PAGEADDRESS_PICK] = {"pick", is_pick},
    [PAGEADDRESS_TRY] = {"try", is_count},
    [PAGEADDRESS_PART] = {"part", is_count},
    [PAGEADDRESS_ON] = {"on", is_row_id},
    [PAGEADDRESS_NIGHT] = {"night", is_night_value},
    [PAGEADDRESS_MONTH] = {"month", is_month_value},
    [PAGEADDRESS_SPAN] = {"span", is_span},
};

bool pageaddress_name_accepts(uint8_t name, core_str_t value) {
    if (name < PAGEADDRESS_AFTER || name > PAGEADDRESS_SPAN) return false;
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
