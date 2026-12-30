#include "lib/fmt/jdom/jdom.h"
#include "tools/measure/parts/src/measureparts_internal.h"

static const char *const pressed_types[] = {
    "AutoComplete", "BarChart", "Button", "Calendar", "CartLine", "CheckBox", "ChoicePicker", "DataColumn", "DataGrid",
    "DataPager", "DateRangePicker", "DateTimeInput", "Dock", "HeatMap", "HistoryButton", "Keypad", "LineChart", "LogView",
    "Menu", "MenuItem", "Modal", "MoneyInput", "NavItem", "PieChart", "Popover", "ProductTile", "ScatterChart", "Select",
    "SelectOption", "Slider", "Tabs", "TextField", "TreeItem",
};

static const json_value_t *member(const json_value_t *object, const char *key) {
    return json_obj_get(object, core_str_from_cstr(key));
}

static bool can_be_pressed(const json_value_t *component, core_str_t type) {
    bool selects = json_type(member(component, "juiSelection")) == JSON_OBJECT;
    if (selects || json_type(member(component, "action")) == JSON_OBJECT) return true;
    for (size_t index = 0; index < sizeof pressed_types / sizeof pressed_types[0]; index++) {
        if (core_str_eq(type, core_str_from_cstr(pressed_types[index]))) return true;
    }
    return false;
}

static measureparts_fault take_component(measureparts_list *list, measureparts_sight *sight, const json_value_t *component) {
    if (!json_get_str(member(component, "id"), &sight->element)) return MEASUREPARTS_E_SHAPE;
    if (!json_get_str(member(component, "component"), &sight->type)) return MEASUREPARTS_E_SHAPE;
    sight->pressed = can_be_pressed(component, sight->type);
    return measureparts_take(list, sight);
}

static measureparts_fault take_body(measureparts_list *list, core_str_t folder, const json_value_t *body) {
    const json_value_t *components = member(body, "components");
    measureparts_sight sight = {.folder = folder};
    measureparts_fault fault = MEASUREPARTS_GOOD;
    if (json_type(body) != JSON_OBJECT) return MEASUREPARTS_E_SHAPE;
    if (components == NULL) return MEASUREPARTS_GOOD;
    if (json_type(components) != JSON_ARRAY) return MEASUREPARTS_E_SHAPE;
    if (!json_get_str(member(body, "surfaceId"), &sight.screen)) return MEASUREPARTS_E_SHAPE;
    for (size_t index = 0; index < json_len(components) && fault == MEASUREPARTS_GOOD; index++) {
        fault = take_component(list, &sight, json_at(components, index));
    }
    return fault;
}

static measureparts_fault take_message(measureparts_list *list, core_str_t folder, const json_value_t *message) {
    static const char *const bodies[] = {"createSurface", "updateComponents"};
    measureparts_fault fault = json_type(message) == JSON_OBJECT ? MEASUREPARTS_GOOD : MEASUREPARTS_E_SHAPE;
    for (size_t index = 0; index < 2 && fault == MEASUREPARTS_GOOD; index++) {
        const json_value_t *body = member(message, bodies[index]);
        if (body != NULL) fault = take_body(list, folder, body);
    }
    return fault;
}

static measureparts_fault take_line(measureparts_list *list, core_arena_t *arena, core_str_t folder, core_str_t line) {
    const json_value_t *message = NULL;
    size_t mark = core_arena_mark(arena);
    json_err_t read = JSON_OK;
    measureparts_fault fault = MEASUREPARTS_GOOD;
    if (line.len > MEASUREPARTS_LINE_MOST) return MEASUREPARTS_E_LONG;
    if (core_str_trim(line).len == 0) return MEASUREPARTS_GOOD;
    read = json_parse(arena, line, NULL, (json_output_t){&message, NULL});
    if (read != JSON_OK) return read == JSON_E_NOMEM ? MEASUREPARTS_E_ROOM : MEASUREPARTS_E_JSON;
    fault = take_message(list, folder, message);
    (void)core_arena_reset_to(arena, mark);
    return fault;
}

measureparts_answer measureparts_read_screens(measureparts_list *list, core_arena_t *arena, core_str_t folder, core_str_t text) {
    measureparts_answer answer = {MEASUREPARTS_GOOD, 0};
    core_str_t rest = text;
    if (!measureparts_folder_ok(folder)) return (measureparts_answer){MEASUREPARTS_E_FOLDER, 0};
    while (rest.len != 0 && answer.fault == MEASUREPARTS_GOOD) {
        core_str_t line = rest;
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        answer.line++;
        answer.fault = take_line(list, arena, folder, line);
    }
    if (answer.fault == MEASUREPARTS_GOOD) answer.line = 0;
    return answer;
}
