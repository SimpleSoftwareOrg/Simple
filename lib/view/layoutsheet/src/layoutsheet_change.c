#include <string.h>

#include "lib/view/layoutsheet/src/layoutsheet_internal.h"

static layoutsheet_setting *place_of(layoutsheet *sheet, const layoutsheet_setting *setting) {
    layoutsheet_setting *place = sheet->settings;
    const layoutsheet_setting *end = sheet->settings + sheet->setting_count;
    while (place < end && layoutsheet_compare(place, setting) < 0) place++;
    return place;
}

static layoutsheet_reason keep_setting(layoutsheet *sheet, const layoutsheet_setting *setting) {
    layoutsheet_setting *place = place_of(sheet, setting);
    const layoutsheet_setting *end = sheet->settings + sheet->setting_count;
    if (place == end || layoutsheet_compare(place, setting) != 0) {
        if (sheet->setting_count == LAYOUTSHEET_SETTINGS_MAX) return LAYOUTSHEET_SETTINGS;
        for (layoutsheet_setting *last = sheet->settings + sheet->setting_count; last > place; last--) *last = last[-1];
        sheet->setting_count++;
    }
    *place = *setting;
    return LAYOUTSHEET_OK;
}

static layoutsheet_reason take_setting_away(layoutsheet *sheet, const layoutsheet_setting *setting) {
    layoutsheet_setting *place = place_of(sheet, setting);
    const layoutsheet_setting *end = sheet->settings + sheet->setting_count;
    if (place == end || layoutsheet_compare(place, setting) != 0) return LAYOUTSHEET_NO_SETTING;
    for (; place + 1 < end; place++) *place = place[1];
    sheet->setting_count--;
    return LAYOUTSHEET_OK;
}

static layoutsheet_fault change_setting(layoutsheet *sheet, const layoutsheet_rules *rules, core_str_t line) {
    layoutsheet_setting setting;
    layoutsheet_fault fault = layoutsheet_within(line.len, rules->line_max, LAYOUTSHEET_LONG_LINE);
    if (fault.reason != LAYOUTSHEET_OK) return fault;
    fault.reason = layoutsheet_parse(line, &setting) ? layoutsheet_judge(rules, &setting) : LAYOUTSHEET_FORM;
    setting.known = true;
    if (fault.reason == LAYOUTSHEET_OK) fault.reason = keep_setting(sheet, &setting);
    return fault;
}

static layoutsheet_fault drop_setting(layoutsheet *sheet, const layoutsheet_rules *rules, core_str_t line) {
    layoutsheet_setting setting;
    layoutsheet_fault fault = layoutsheet_within(line.len, rules->line_max, LAYOUTSHEET_LONG_LINE);
    if (fault.reason != LAYOUTSHEET_OK) return fault;
    fault.reason = layoutsheet_parse_drop(line, &setting) ? take_setting_away(sheet, &setting) : LAYOUTSHEET_FORM;
    return fault;
}

static layoutsheet_fault change_layout(layoutsheet *sheet, const layoutsheet_rules *rules, core_str_t line) {
    layoutsheet_fault fault = {.layout = layout_change(&sheet->tree, line, &sheet->spare)};
    if (fault.layout != LAYOUT_OK) fault.reason = LAYOUTSHEET_LAYOUT;
    else if (layoutsheet_first_gone(rules, &sheet->tree, 0) < sheet->tree.panel_count) fault.reason = LAYOUTSHEET_NO_PANEL;
    return fault;
}

static layoutsheet_fault apply(layoutsheet *sheet, const layoutsheet_rules *rules, core_str_t line) {
    if (line.len == 0) return layoutsheet_refuse(LAYOUTSHEET_OK);
    if (layoutsheet_begins(line, "set")) return change_setting(sheet, rules, line);
    return layoutsheet_begins(line, "drop") ? drop_setting(sheet, rules, line) : change_layout(sheet, rules, line);
}

layoutsheet_fault layoutsheet_change(layoutsheet *sheet, const layoutsheet_rules *rules, const layoutsheet_wish *wish, core_buf_t *after) {
    layoutsheet_fault fault = layoutsheet_read(sheet, rules, wish->sheet);
    if (fault.reason != LAYOUTSHEET_OK) return fault;
    fault = apply(sheet, rules, wish->line);
    if (fault.reason == LAYOUTSHEET_OK) fault = layoutsheet_write(sheet, rules, after);
    if (fault.reason != LAYOUTSHEET_OK) layoutsheet_clear(sheet, fault.reason);
    return fault;
}
