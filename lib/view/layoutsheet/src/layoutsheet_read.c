#include <string.h>

#include "lib/view/layoutsheet/src/layoutsheet_internal.h"

typedef struct layoutsheet_reader {
    layoutsheet *sheet;
    const layoutsheet_rules *rules;
    layoutsheet_setting last;
    uint32_t sets;
    uint8_t reserved[4];
} layoutsheet_reader;

void layoutsheet_clear(layoutsheet *sheet, layoutsheet_reason reason) {
    memset(&sheet->tree, 0, sizeof sheet->tree);
    memset(sheet->settings, 0, sizeof sheet->settings);
    sheet->others = (core_str_t){NULL, 0};
    sheet->setting_count = 0;
    if (reason == LAYOUTSHEET_NOTHING_LEFT) return;
    memset(sheet->gone, 0, sizeof sheet->gone);
    sheet->gone_count = 0;
}

static layoutsheet_reason look_for_the_layout(core_str_t text) {
    core_str_t line;
    uint32_t lines = 0;
    uint32_t found = 0;
    uint32_t place = 0;
    while (layoutsheet_next(&text, &line)) {
        if (layoutsheet_begins(line, "layout")) {
            place = lines;
            found++;
        }
        lines++;
    }
    if (found == 0) return LAYOUTSHEET_NO_LAYOUT;
    if (found > 1) return LAYOUTSHEET_TWO_LAYOUTS;
    return place == 0 ? LAYOUTSHEET_OK : LAYOUTSHEET_LATE_LAYOUT;
}

static void name_gone(layoutsheet *sheet, core_str_t name) {
    for (uint32_t index = 0; index < sheet->gone_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(sheet->gone[index]))) return;
    }
    memcpy(sheet->gone[sheet->gone_count], name.ptr, name.len);
    sheet->gone_count++;
}

static layoutsheet_fault read_layout(const layoutsheet_reader *reader, core_str_t line) {
    layout *tree = &reader->sheet->tree;
    layoutsheet_fault fault = layoutsheet_within(line.len, reader->rules->layout_line_max, LAYOUTSHEET_LONG_LAYOUT);
    core_str_t text;
    uint32_t panel;
    if (fault.reason != LAYOUTSHEET_OK) return fault;
    core_str_halve(line, core_str_from_cstr(" "), NULL, &text);
    fault.layout = layout_read(tree, text);
    if (fault.layout != LAYOUT_OK) fault.reason = LAYOUTSHEET_LAYOUT;
    panel = layoutsheet_first_gone(reader->rules, tree, 0);
    while (panel < tree->panel_count) {
        name_gone(reader->sheet, core_str_from_cstr(tree->panels[panel].name));
        panel = layoutsheet_first_gone(reader->rules, tree, panel + 1);
    }
    return fault;
}

static layoutsheet_reason check_order(const layoutsheet_reader *reader, const layoutsheet_setting *setting) {
    int32_t difference;
    if (reader->sheet->others.len > 0) return LAYOUTSHEET_ORDER;
    if (reader->sets == LAYOUTSHEET_SETTINGS_MAX) return LAYOUTSHEET_SETTINGS;
    if (reader->sets == 0) return LAYOUTSHEET_OK;
    difference = layoutsheet_compare(&reader->last, setting);
    if (difference == 0) return LAYOUTSHEET_TWICE;
    return difference < 0 ? LAYOUTSHEET_OK : LAYOUTSHEET_ORDER;
}

static layoutsheet_reason read_setting(layoutsheet_reader *reader, core_str_t line) {
    layoutsheet *sheet = reader->sheet;
    layoutsheet_setting setting;
    layoutsheet_reason reason = layoutsheet_parse(line, &setting) ? check_order(reader, &setting) : LAYOUTSHEET_FORM;
    if (reason != LAYOUTSHEET_OK) return reason;
    reader->last = setting;
    reader->sets++;
    reason = layoutsheet_judge(reader->rules, &setting);
    if (reason == LAYOUTSHEET_NO_PANEL) {
        name_gone(sheet, setting.panel);
        return LAYOUTSHEET_OK;
    }
    setting.known = reason == LAYOUTSHEET_OK;
    sheet->settings[sheet->setting_count] = setting;
    sheet->setting_count++;
    return LAYOUTSHEET_OK;
}

static layoutsheet_reason keep_other(core_str_t *others, core_str_t line) {
    if (!layoutsheet_is_plain(line)) return LAYOUTSHEET_FORM;
    if (others->len == 0) *others = line;
    else others->len += 1 + line.len;
    return LAYOUTSHEET_OK;
}

static layoutsheet_fault read_lines(layoutsheet_reader *reader, core_str_t text) {
    core_str_t line;
    layoutsheet_fault fault = {.reason = LAYOUTSHEET_NO_LAYOUT};
    if (!layoutsheet_next(&text, &line)) return fault;
    fault = read_layout(reader, line);
    while (fault.reason == LAYOUTSHEET_OK && layoutsheet_next(&text, &line)) {
        fault = layoutsheet_within(line.len, reader->rules->line_max, LAYOUTSHEET_LONG_LINE);
        if (fault.reason != LAYOUTSHEET_OK) return fault;
        fault.reason = layoutsheet_begins(line, "set") ? read_setting(reader, line) : keep_other(&reader->sheet->others, line);
    }
    return fault;
}

static layout_rc close_panel(layoutsheet *sheet, uint32_t panel) {
    char bytes[LAYOUT_CHANGE_MAX];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return LAYOUT_LONG;
    core_buf_put_str(&line, core_str_from_cstr("close "));
    core_buf_put_str(&line, core_str_from_cstr(sheet->tree.panels[panel].name));
    return layout_change(&sheet->tree, core_buf_str(&line), &sheet->spare);
}

static layoutsheet_fault take_out_gone(layoutsheet *sheet, const layoutsheet_rules *rules) {
    layoutsheet_fault fault = {0};
    uint32_t panel = layoutsheet_first_gone(rules, &sheet->tree, 0);
    while (fault.layout == LAYOUT_OK && panel < sheet->tree.panel_count) {
        fault.layout = close_panel(sheet, panel);
        panel = layoutsheet_first_gone(rules, &sheet->tree, 0);
    }
    if (fault.layout != LAYOUT_OK) fault.reason = LAYOUTSHEET_NOTHING_LEFT;
    return fault;
}

layoutsheet_fault layoutsheet_read(layoutsheet *sheet, const layoutsheet_rules *rules, core_str_t text) {
    layoutsheet_reader reader = {.sheet = sheet, .rules = rules};
    layoutsheet_fault fault = layoutsheet_within(text.len, rules->sheet_max, LAYOUTSHEET_LONG_SHEET);
    memset(sheet, 0, sizeof *sheet);
    if (fault.reason == LAYOUTSHEET_OK) fault.reason = look_for_the_layout(text);
    if (fault.reason == LAYOUTSHEET_OK) fault = read_lines(&reader, text);
    if (fault.reason == LAYOUTSHEET_OK) fault = take_out_gone(sheet, rules);
    if (fault.reason != LAYOUTSHEET_OK) layoutsheet_clear(sheet, fault.reason);
    return fault;
}
