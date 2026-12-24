#include <string.h>

#include "lib/mod/switches/catalog/src/switches_inner.h"

static uint16_t bytes_of(const char *text, uint16_t most) {
    uint16_t bytes = 0;
    while (text != NULL && bytes < most && text[bytes] != '\0') bytes++;
    return bytes;
}

static bool text_good(const char *text, uint16_t most) {
    uint16_t bytes = bytes_of(text, most);
    return bytes > 0 && text[bytes] == '\0';
}

static bool named_before(const switches_table *table, uint32_t index) {
    core_str_t name = core_str_from_cstr(table->codes[index].name);
    for (uint32_t before = 0; before < index; before++) {
        if (core_str_eq(core_str_from_cstr(table->codes[before].name), name)) return true;
    }
    return false;
}

bool switches_table_good(const switches_table *table) {
    if (table->count > SWITCHES_MOST || (table->count > 0 && table->codes == NULL)) return false;
    for (uint32_t index = 0; index < table->count; index++) {
        const switches_code *code = &table->codes[index];
        if (!text_good(code->name, SWITCHES_NAME_MOST) || !text_good(code->about, SWITCHES_ABOUT_MOST)) return false;
        if (named_before(table, index)) return false;
    }
    return true;
}

switches_row switches_row_of(const switches_code *code) {
    switches_row row = {.starts = code->starts_on ? SWITCHES_STARTS_ON : SWITCHES_STARTS_OFF};
    row.name_bytes = bytes_of(code->name, SWITCHES_NAME_MOST);
    row.about_bytes = bytes_of(code->about, SWITCHES_ABOUT_MOST);
    if (row.name_bytes > 0) memcpy(row.name, code->name, row.name_bytes);
    if (row.about_bytes > 0) memcpy(row.about, code->about, row.about_bytes);
    return row;
}
