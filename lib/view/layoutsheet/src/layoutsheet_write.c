#include "lib/view/layoutsheet/src/layoutsheet_internal.h"

enum { SETTING_FRAME = 7 };

static void put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static size_t length_after_the_layout(const layoutsheet *sheet) {
    size_t length = sheet->others.len > 0 ? 1 + sheet->others.len : 0;
    for (uint32_t index = 0; index < sheet->setting_count; index++) {
        const layoutsheet_setting *setting = &sheet->settings[index];
        length += SETTING_FRAME + setting->panel.len + setting->name.len + setting->value.len;
    }
    return length;
}

static void put_setting(core_buf_t *text, const layoutsheet_setting *setting) {
    put(text, "\nset ");
    core_buf_put_str(text, setting->panel);
    put(text, " ");
    core_buf_put_str(text, setting->name);
    put(text, " ");
    core_buf_put_str(text, setting->value);
}

static void put_sheet(core_buf_t *text, const layoutsheet *sheet, core_str_t tree) {
    put(text, "layout ");
    core_buf_put_str(text, tree);
    for (uint32_t index = 0; index < sheet->setting_count; index++) put_setting(text, &sheet->settings[index]);
    if (sheet->others.len > 0) put(text, "\n");
    core_buf_put_str(text, sheet->others);
}

layoutsheet_fault layoutsheet_write(layoutsheet *sheet, const layoutsheet_rules *rules, core_buf_t *text) {
    size_t before = core_buf_len(text);
    size_t length;
    core_buf_t tree;
    layoutsheet_fault fault;
    if (!core_buf_init(&tree, sheet->text, sizeof sheet->text)) return layoutsheet_refuse(LAYOUTSHEET_NO_ROOM);
    if (!layout_write(&sheet->tree, &tree)) return layoutsheet_refuse(LAYOUTSHEET_NO_LAYOUT);
    length = sizeof "layout " - 1 + core_buf_len(&tree);
    fault = layoutsheet_within(length, rules->layout_line_max, LAYOUTSHEET_LONG_LAYOUT);
    length += length_after_the_layout(sheet);
    if (fault.reason == LAYOUTSHEET_OK) fault = layoutsheet_within(length, rules->sheet_max, LAYOUTSHEET_LONG_SHEET);
    if (fault.reason != LAYOUTSHEET_OK) return fault;
    put_sheet(text, sheet, core_buf_str(&tree));
    if (!core_buf_overflow(text)) return fault;
    core_buf_truncate(text, before);
    return layoutsheet_refuse(LAYOUTSHEET_NO_ROOM);
}
