#include "lib/view/layoutsheet/src/layoutsheet_internal.h"

enum { COPY_DIGITS_MAX = 2 };

static bool is_digit(core_str_t text, size_t place) {
    unsigned char sign = (unsigned char)text.ptr[place];
    return sign >= '0' && sign <= '9';
}

static bool is_copy_number(core_str_t digits) {
    if (digits.len == 0 || digits.len > COPY_DIGITS_MAX || digits.ptr[0] == '0') return false;
    return digits.len > 1 || digits.ptr[0] != '1';
}

static core_str_t base_of(core_str_t name) {
    core_str_t base = name;
    core_str_t digits;
    while (base.len > 0 && is_digit(base, base.len - 1)) base.len--;
    digits = (core_str_t){name.ptr + base.len, name.len - base.len};
    if (!is_copy_number(digits) || base.len == 0 || base.ptr[base.len - 1] != '_') return name;
    base.len--;
    return base;
}

static const layoutsheet_panel *find_panel(const layoutsheet_rules *rules, core_str_t name) {
    for (uint32_t index = 0; index < rules->panel_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(rules->panels[index].name))) return &rules->panels[index];
    }
    return NULL;
}

const layoutsheet_panel *layoutsheet_panel_of(const layoutsheet_rules *rules, core_str_t name) {
    const layoutsheet_panel *panel = find_panel(rules, name);
    return panel != NULL ? panel : find_panel(rules, base_of(name));
}

uint32_t layoutsheet_first_gone(const layoutsheet_rules *rules, const layout *tree, uint32_t from) {
    while (from < tree->panel_count && layoutsheet_panel_of(rules, core_str_from_cstr(tree->panels[from].name)) != NULL) from++;
    return from;
}

static bool is_number(core_str_t value, uint32_t digits) {
    if (value.len > digits || (value.len > 1 && value.ptr[0] == '0')) return false;
    for (size_t index = 0; index < value.len; index++) {
        if (!is_digit(value, index)) return false;
    }
    return true;
}

static bool is_one_of(core_str_t value, const char *words) {
    core_str_t rest = core_str_from_cstr(words);
    core_str_t word;
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr(" "), &word, &rest);
        if (core_str_eq(word, value)) return true;
    }
    return false;
}

layoutsheet_reason layoutsheet_judge(const layoutsheet_rules *rules, const layoutsheet_setting *setting) {
    const layoutsheet_panel *panel = layoutsheet_panel_of(rules, setting->panel);
    if (panel == NULL) return LAYOUTSHEET_NO_PANEL;
    for (uint32_t index = 0; index < panel->choice_count; index++) {
        const layoutsheet_choice *choice = &panel->choices[index];
        if (!core_str_eq(setting->name, core_str_from_cstr(choice->name))) continue;
        if (is_one_of(setting->value, choice->words) || is_number(setting->value, choice->digits)) return LAYOUTSHEET_OK;
        return LAYOUTSHEET_NO_VALUE;
    }
    return LAYOUTSHEET_NO_NAME;
}
