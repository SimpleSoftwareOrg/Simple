#include <stddef.h>
#include <string.h>

#include "lib/view/screensheet/src/screensheet_internal.h"

void screensheet_put_text(char *into, size_t room, core_str_t word) {
    memset(into, 0, room);
    if (word.len > 0 && word.len <= room) memcpy(into, word.ptr, word.len);
}

uint8_t screensheet_find(const screensheet_name *names, uint8_t count, core_str_t name) {
    for (uint8_t index = 0; index < count; index++) {
        if (core_str_eq(screensheet_name_text(&names[index]), name)) return index;
    }
    return count;
}

bool screensheet_insert(screensheet_name *names, uint8_t *count, uint8_t place, core_str_t name) {
    if (place > *count || *count >= SCREENSHEET_NAMES || name.len > SCREENLINE_NAME_MAX) return false;
    memmove(&names[place + 1], &names[place], (size_t)(*count - place) * sizeof names[0]);
    screensheet_put_text(names[place].text, sizeof names[place].text, name);
    (*count)++;
    return true;
}

bool screensheet_insert_sorted(screensheet_name *names, uint8_t *count, uint8_t most, core_str_t name) {
    uint8_t place = 0;
    if (screensheet_find(names, *count, name) < *count) return true;
    if (*count >= most) return false;
    while (place < *count && screensheet_compare(screensheet_name_text(&names[place]), name) < 0) place++;
    return screensheet_insert(names, count, place, name);
}

bool screensheet_drop_name(screensheet_name *names, uint8_t *count, core_str_t name) {
    uint8_t place = screensheet_find(names, *count, name);
    if (place >= *count) return false;
    memmove(&names[place], &names[place + 1], (size_t)(*count - place - 1) * sizeof names[0]);
    (*count)--;
    memset(&names[*count], 0, sizeof names[0]);
    return true;
}

void screensheet_order_is(screensheet *sheet, const screensheet_shown *shown) {
    memset(sheet->order, 0, sizeof sheet->order);
    memcpy(sheet->order, shown->names, shown->count * sizeof shown->names[0]);
    sheet->order_count = shown->count;
    sheet->has_order = shown->count > 0 ? 1 : 0;
}
