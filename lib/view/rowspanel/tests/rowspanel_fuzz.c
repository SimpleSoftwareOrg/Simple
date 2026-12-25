#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/rowspanel/tests/rowspanel_kit.h"

enum { FUZZ_ROWS_MAX = 60, FUZZ_ROW_BYTES = 4 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t fuzz_group(rowspanel_state state) {
    if (state == ROWSPANEL_ASKS || state == ROWSPANEL_REVIEW) return 0;
    if (state == ROWSPANEL_BROKEN || state == ROWSPANEL_STUCK || state == ROWSPANEL_UNKNOWN) return 1;
    return state == ROWSPANEL_RUNS ? 2 : 3;
}

static uint32_t fuzz_number(const char *key) {
    char *end = NULL;
    unsigned long number = strtoul(key + 1, &end, 10);
    if (key[0] != 'k' || number >= FUZZ_ROWS_MAX) abort();
    return number & UINT8_MAX;
}

static void fuzz_order(uint32_t count) {
    const char *key = rowspanel_kit_keys();
    uint32_t seen = 0;
    uint32_t last_group = 0;
    uint32_t last = 0;
    while (*key != '\0') {
        uint32_t row = fuzz_number(key);
        uint32_t group = fuzz_group(rowspanel_kit_row(row)->state);
        if (seen > 0 && (group < last_group || (group == last_group && row <= last))) abort();
        last_group = group;
        last = row;
        seen++;
        key += strcspn(key, " ");
        key += strspn(key, " ");
    }
    if (seen != (count < ROWSPANEL_ROWS_MAX ? count : ROWSPANEL_ROWS_MAX)) abort();
}

static void fuzz_text(const uint8_t *data, size_t size, uint32_t count) {
    core_str_t text = {.ptr = (const char *)data, .len = size};
    for (uint32_t index = 0; index < count; index++) {
        rowspanel_row *row = rowspanel_kit_row(index);
        const uint8_t *bytes = data + (size_t)index * FUZZ_ROW_BYTES;
        row->state = bytes[0] % ROWSPANEL_STATES;
        row->has = bytes[1] % 8;
        row->share = bytes[2];
        if (bytes[3] > 0) row->title = text;
        if (bytes[3] > 1) row->note = text;
        row->time = text;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    rowspanel_list *list = rowspanel_kit_begin();
    uint32_t count = size / FUZZ_ROW_BYTES < FUZZ_ROWS_MAX ? (size / FUZZ_ROW_BYTES) & UINT8_MAX : FUZZ_ROWS_MAX;
    fuzz_text(data, size, count);
    list->row_count = count;
    list->total = count;
    if (size > 0) list->news.now = data[0] * 10u;
    if (rowspanel_kit_show("tabs(runs)") != A2UI_VIEW_OK) abort();
    if (strlen(rowspanel_kit_sent()) >= 32768) abort();
    fuzz_order(count);
    if (list->news.now < 500 && strcmp(rowspanel_kit_prop("runsC_head", "title"), "\"No news since 14:02\"") != 0) abort();
    return 0;
}
