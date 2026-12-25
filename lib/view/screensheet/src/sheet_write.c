#include <stddef.h>

#include "lib/view/screensheet/src/screensheet_internal.h"

static void screensheet_put_head(core_buf_t *text, size_t start, core_str_t head) {
    if (core_buf_len(text) > start) core_buf_put_char(text, '\n');
    core_buf_put_str(text, head);
}

static void screensheet_put_word(core_buf_t *text, core_str_t word) {
    core_buf_put_char(text, ' ');
    core_buf_put_str(text, word);
}

static void screensheet_put_name(core_buf_t *text, const screensheet_name *name) {
    screensheet_put_word(text, screensheet_text(name->text, SCREENLINE_NAME_MAX));
}

static void screensheet_put_names(core_buf_t *text, size_t start, screensheet_line line, const screensheet *sheet) {
    const screensheet_name *names = sheet->order;
    uint8_t count = sheet->order_count;
    if (line == SCREENSHEET_CLOSED_LINE) {
        names = sheet->closed;
        count = sheet->closed_count;
    }
    if (line == SCREENSHEET_ADDED_LINE) {
        names = sheet->added;
        count = sheet->added_count;
    }
    if (count == 0) return;
    screensheet_put_head(text, start, screensheet_line_word(line));
    for (uint8_t index = 0; index < count; index++) screensheet_put_name(text, &names[index]);
}

static void screensheet_put_sets(core_buf_t *text, size_t start, const screensheet *sheet) {
    for (uint8_t index = 0; index < sheet->set_count; index++) {
        const screensheet_set *set = &sheet->sets[index];
        screensheet_put_head(text, start, screensheet_line_word(SCREENSHEET_SET_LINE));
        screensheet_put_name(text, &set->block);
        screensheet_put_name(text, &set->key);
        screensheet_put_word(text, screensheet_text(set->value, SCREENLINE_VALUE_MAX));
    }
}

static void screensheet_put_sizes(core_buf_t *text, size_t start, const screensheet *sheet) {
    for (uint8_t index = 0; index < sheet->size_count; index++) {
        screensheet_put_head(text, start, screensheet_line_word(SCREENSHEET_SIZE_LINE));
        screensheet_put_name(text, &sheet->sizes[index].block);
        screensheet_put_word(text, screensheet_width_word(sheet->sizes[index].width));
    }
}

static void screensheet_compose(core_buf_t *text, size_t start, const screensheet *sheet) {
    if (sheet->title_bytes > 0) {
        screensheet_put_head(text, start, screensheet_line_word(SCREENSHEET_TITLE_LINE));
        screensheet_put_word(text, (core_str_t){sheet->title, sheet->title_bytes});
    }
    screensheet_put_names(text, start, SCREENSHEET_ORDER_LINE, sheet);
    screensheet_put_names(text, start, SCREENSHEET_CLOSED_LINE, sheet);
    screensheet_put_names(text, start, SCREENSHEET_ADDED_LINE, sheet);
    screensheet_put_sets(text, start, sheet);
    screensheet_put_sizes(text, start, sheet);
    if (core_buf_len(&sheet->kept) > 0) screensheet_put_head(text, start, core_buf_str(&sheet->kept));
}

bool screensheet_write(const screensheet *sheet, size_t sheet_max, core_buf_t *text) {
    size_t start = core_buf_len(text);
    if (sheet_max > UINT16_MAX || core_buf_overflow(text) || sheet->kept_over != 0 || !screensheet_normal(sheet)) return false;
    screensheet_compose(text, start, sheet);
    if (!core_buf_overflow(text) && core_buf_len(text) - start <= sheet_max) return true;
    core_buf_truncate(text, start);
    return false;
}
