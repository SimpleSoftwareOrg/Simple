#include <stddef.h>
#include <string.h>

#include "lib/view/screensheet/src/screensheet_internal.h"

static bool screensheet_take(core_str_t *rest, core_str_t *word) {
    core_str_t tail = {NULL, 0};
    if (rest->len == 0) return false;
    if (!core_str_split_once(*rest, core_str_from_cstr(" "), word, &tail)) *word = *rest;
    *rest = tail;
    return true;
}

static bool screensheet_copy(char *into, size_t room, core_str_t word) {
    if (word.len == 0 || word.len > room) return false;
    memcpy(into, word.ptr, word.len);
    return true;
}

static bool screensheet_take_name(core_str_t *rest, screensheet_name *name) {
    core_str_t word = {NULL, 0};
    return screensheet_take(rest, &word) && screensheet_copy(name->text, SCREENLINE_NAME_MAX, word) && screenline_is_name(word);
}

static bool screensheet_read_names(core_str_t rest, screensheet_name *names, uint8_t most, uint8_t *count) {
    while (rest.len > 0) {
        if (*count >= most || !screensheet_take_name(&rest, &names[*count])) return false;
        (*count)++;
    }
    return *count > 0;
}

static bool screensheet_read_title(screensheet *sheet, core_str_t rest) {
    if (screenline_title(rest) != SCREENREASON_NONE) return false;
    sheet->title_bytes = rest.len & UINT8_MAX;
    return screensheet_copy(sheet->title, SCREENLINE_TITLE_BYTES, rest);
}

static bool screensheet_read_set(screensheet *sheet, core_str_t rest) {
    core_str_t value = {NULL, 0};
    if (sheet->set_count >= SCREENSHEET_SETS) return false;
    screensheet_set *set = &sheet->sets[sheet->set_count];
    sheet->set_count++;
    if (!screensheet_take_name(&rest, &set->block) || !screensheet_take_name(&rest, &set->key)) return false;
    return screensheet_take(&rest, &value) && rest.len == 0 && screensheet_copy(set->value, SCREENLINE_VALUE_MAX, value) &&
           screenline_is_value(value);
}

static uint8_t screensheet_width_of(core_str_t word) {
    for (uint8_t width = SCREENSHEET_FULL; width <= SCREENSHEET_THIRD; width++) {
        if (core_str_eq(word, screensheet_width_word(width))) return width;
    }
    return 0;
}

static bool screensheet_read_size(screensheet *sheet, core_str_t rest) {
    core_str_t word = {NULL, 0};
    if (sheet->size_count >= SCREENSHEET_BLOCKS) return false;
    screensheet_size *size = &sheet->sizes[sheet->size_count];
    sheet->size_count++;
    if (!screensheet_take_name(&rest, &size->block) || !screensheet_take(&rest, &word) || rest.len != 0) return false;
    size->width = screensheet_width_of(word);
    return size->width != 0;
}

static bool screensheet_read_list(screensheet *sheet, screensheet_line kind, core_str_t rest) {
    if (kind == SCREENSHEET_CLOSED_LINE) {
        return screensheet_read_names(rest, sheet->closed, SCREENSHEET_NAMES, &sheet->closed_count);
    }
    if (kind == SCREENSHEET_ADDED_LINE) return screensheet_read_names(rest, sheet->added, SCREENSHEET_BLOCKS, &sheet->added_count);
    sheet->has_order = 1;
    return screensheet_read_names(rest, sheet->order, SCREENSHEET_NAMES, &sheet->order_count);
}

static bool screensheet_read_known(screensheet *sheet, screensheet_line kind, core_str_t rest) {
    if (kind == SCREENSHEET_TITLE_LINE) return screensheet_read_title(sheet, rest);
    if (kind == SCREENSHEET_SET_LINE) return screensheet_read_set(sheet, rest);
    if (kind == SCREENSHEET_SIZE_LINE) return screensheet_read_size(sheet, rest);
    return screensheet_read_list(sheet, kind, rest);
}

static void screensheet_keep(screensheet *sheet, core_str_t line) {
    if (sheet->kept_over != 0) return;
    if (core_buf_len(&sheet->kept) > 0) core_buf_put_char(&sheet->kept, '\n');
    core_buf_put_str(&sheet->kept, line);
    if (!core_buf_overflow(&sheet->kept)) return;
    sheet->kept_over = 1;
    core_buf_truncate(&sheet->kept, 0);
}

static bool screensheet_in_turn(screensheet_line kind, screensheet_line *last) {
    bool repeats = kind == SCREENSHEET_SET_LINE || kind == SCREENSHEET_SIZE_LINE;
    if (*last != SCREENSHEET_UNKNOWN_LINE && (kind < *last || (kind == *last && !repeats))) return false;
    *last = kind;
    return true;
}

static bool screensheet_read_line(screensheet *sheet, core_str_t line, screensheet_line *last) {
    core_str_t rest = {NULL, 0};
    if (line.len == 0 || line.ptr[0] == ' ') return false;
    screensheet_line kind = screensheet_line_kind(line, &rest);
    if (kind == SCREENSHEET_UNKNOWN_LINE) {
        screensheet_keep(sheet, line);
        return true;
    }
    if (line.ptr[line.len - 1] == ' ' || !screensheet_in_turn(kind, last)) return false;
    return screensheet_read_known(sheet, kind, rest);
}

static void screensheet_empty(screensheet *sheet) {
    core_buf_t kept = sheet->kept;
    memset(sheet, 0, sizeof *sheet);
    sheet->kept = kept;
    (void)core_buf_init(&sheet->kept, kept.data, kept.cap);
}

static bool screensheet_read_lines(screensheet *sheet, core_str_t text) {
    screensheet_line last = SCREENSHEET_UNKNOWN_LINE;
    core_str_t line = {NULL, 0};
    if (text.len == 0) return true;
    while (screenline_next(&text, &line)) {
        if (!screensheet_read_line(sheet, line, &last)) return false;
    }
    return screensheet_normal(sheet);
}

bool screensheet_read(screensheet *sheet, core_str_t text, size_t sheet_max) {
    screensheet_empty(sheet);
    if (text.len > sheet_max || sheet_max > UINT16_MAX) return false;
    if (!screensheet_read_lines(sheet, text)) {
        screensheet_empty(sheet);
        return false;
    }
    sheet->kept_bytes = core_buf_len(&sheet->kept) & UINT16_MAX;
    return true;
}
