#include <stddef.h>

#include "lib/view/screensheet/src/screensheet_internal.h"

static const char *const screensheet_words[] = {"title", "order", "closed", "added", "set", "size"};
static const char *const screensheet_widths[] = {"full", "half", "third"};

core_str_t screensheet_line_word(screensheet_line line) {
    return core_str_from_cstr(screensheet_words[line]);
}

screensheet_line screensheet_line_kind(core_str_t line, core_str_t *rest) {
    core_str_t word = line;
    core_str_t tail = {NULL, 0};
    *rest = tail;
    if (core_str_split_once(line, core_str_from_cstr(" "), &word, &tail)) *rest = tail;
    for (screensheet_line line_kind = SCREENSHEET_TITLE_LINE; line_kind < SCREENSHEET_UNKNOWN_LINE; line_kind++) {
        if (core_str_eq(word, core_str_from_cstr(screensheet_words[line_kind]))) return line_kind;
    }
    return SCREENSHEET_UNKNOWN_LINE;
}

core_str_t screensheet_width_word(uint8_t width) {
    if (width < SCREENSHEET_FULL || width > SCREENSHEET_THIRD) return (core_str_t){NULL, 0};
    return core_str_from_cstr(screensheet_widths[width - 1]);
}

core_str_t screensheet_text(const char *bytes, size_t room) {
    size_t length = 0;
    while (length < room && bytes[length] != '\0') length++;
    return (core_str_t){bytes, length};
}

core_str_t screensheet_name_text(const screensheet_name *name) {
    return screensheet_text(name->text, SCREENLINE_NAME_MAX);
}

core_str_t screensheet_value_text(const screensheet_set *set) {
    return screensheet_text(set->value, SCREENLINE_VALUE_MAX);
}

int8_t screensheet_compare(core_str_t first, core_str_t second) {
    size_t shared = first.len < second.len ? first.len : second.len;
    for (size_t index = 0; index < shared; index++) {
        unsigned char one = (unsigned char)first.ptr[index];
        unsigned char other = (unsigned char)second.ptr[index];
        if (one != other) return one < other ? -1 : 1;
    }
    if (first.len == second.len) return 0;
    return first.len < second.len ? -1 : 1;
}

static bool screensheet_is_name(const screensheet_name *name) {
    return screenline_is_name(screensheet_name_text(name));
}

static bool screensheet_sorted_names(const screensheet_name *names, uint8_t count, uint8_t most) {
    if (count > most) return false;
    for (uint8_t index = 0; index < count; index++) {
        if (!screensheet_is_name(&names[index])) return false;
        if (index > 0 && screensheet_compare(screensheet_name_text(&names[index - 1]), screensheet_name_text(&names[index])) >= 0) return false;
    }
    return true;
}

static bool screensheet_named_before(const screensheet_name *names, uint8_t index) {
    for (uint8_t before = 0; before < index; before++) {
        if (core_str_eq(screensheet_name_text(&names[before]), screensheet_name_text(&names[index]))) return true;
    }
    return false;
}

static bool screensheet_order_fits(const screensheet *sheet) {
    if (sheet->order_count > SCREENSHEET_NAMES || (sheet->has_order != 0) != (sheet->order_count > 0)) return false;
    for (uint8_t index = 0; index < sheet->order_count; index++) {
        if (!screensheet_is_name(&sheet->order[index]) || screensheet_named_before(sheet->order, index)) return false;
    }
    return true;
}

static bool screensheet_set_fits(const screensheet_set *set) {
    core_str_t value = screensheet_value_text(set);
    if (core_str_eq(value, core_str_from_cstr("standard"))) return false;
    return screensheet_is_name(&set->block) && screensheet_is_name(&set->key) && screenline_is_value(value);
}

static bool screensheet_set_follows(const screensheet_set *before, const screensheet_set *after) {
    int8_t block = screensheet_compare(screensheet_name_text(&before->block), screensheet_name_text(&after->block));
    if (block != 0) return block < 0;
    return screensheet_compare(screensheet_name_text(&before->key), screensheet_name_text(&after->key)) < 0;
}

static bool screensheet_sets_fit(const screensheet *sheet) {
    if (sheet->set_count > SCREENSHEET_SETS) return false;
    for (uint8_t index = 0; index < sheet->set_count; index++) {
        if (!screensheet_set_fits(&sheet->sets[index])) return false;
        if (index > 0 && !screensheet_set_follows(&sheet->sets[index - 1], &sheet->sets[index])) return false;
    }
    return true;
}

static bool screensheet_sizes_fit(const screensheet *sheet) {
    if (sheet->size_count > SCREENSHEET_SIZES) return false;
    for (uint8_t index = 0; index < sheet->size_count; index++) {
        const screensheet_size *size = &sheet->sizes[index];
        if (!screensheet_is_name(&size->block) || screensheet_width_word(size->width).len == 0) return false;
        if (index > 0 && screensheet_compare(screensheet_name_text(&sheet->sizes[index - 1].block), screensheet_name_text(&size->block)) >= 0) return false;
    }
    return true;
}

static bool screensheet_title_fits(const screensheet *sheet) {
    if (sheet->title_bytes == 0) return true;
    if (sheet->title_bytes > SCREENLINE_TITLE_BYTES) return false;
    return screenline_title((core_str_t){sheet->title, sheet->title_bytes}) == SCREENREASON_NONE;
}

static bool screensheet_apart(const screensheet *sheet, const screensheet_name *names, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        if (screensheet_find(sheet->closed, sheet->closed_count, screensheet_name_text(&names[index])) < sheet->closed_count) return false;
    }
    return true;
}

static bool screensheet_closed_is_closed(const screensheet *sheet) {
    return screensheet_apart(sheet, sheet->order, sheet->order_count) && screensheet_apart(sheet, sheet->added, sheet->added_count);
}

static bool screensheet_kept_fits(const screensheet *sheet) {
    core_str_t rest = core_buf_str(&sheet->kept);
    core_str_t line = {NULL, 0};
    core_str_t tail = {NULL, 0};
    if (rest.len == 0) return true;
    while (screenline_next(&rest, &line)) {
        if (line.len == 0 || line.ptr[0] == ' ' || screensheet_line_kind(line, &tail) != SCREENSHEET_UNKNOWN_LINE) return false;
    }
    return true;
}

bool screensheet_normal(const screensheet *sheet) {
    bool heads = screensheet_title_fits(sheet) && screensheet_order_fits(sheet);
    bool lists = screensheet_sorted_names(sheet->closed, sheet->closed_count, SCREENSHEET_NAMES) &&
                 screensheet_sorted_names(sheet->added, sheet->added_count, SCREENSHEET_BLOCKS);
    bool entries = screensheet_sets_fit(sheet) && screensheet_sizes_fit(sheet);
    return heads && lists && entries && screensheet_closed_is_closed(sheet) && screensheet_kept_fits(sheet);
}
