#include "lib/view/screendoc/src/screendoc_internal.h"

enum { PRESS_SCREEN_MAX = 32 };

static const char *const press_action[] = {"event"};
static const char *const press_event[] = {"name", "context"};
static const char *const press_binding[] = {"@path"};

static const char *const press_goes_to[] = {"to"};

const screendoc_press screendoc_moves[] = {
    {.name = "_go", .takes = press_goes_to, .take_count = 1},
    {.name = "_back"},
    {.name = "_again"},
    {.name = "_next"},
    {.name = "_first"},
};
const uint32_t screendoc_move_count = sizeof screendoc_moves / sizeof screendoc_moves[0];

const screendoc_press *screendoc_move_named(core_str_t name) {
    for (uint32_t index = 0; index < screendoc_move_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(screendoc_moves[index].name))) return &screendoc_moves[index];
    }
    return NULL;
}

const screendoc_press *screendoc_press_named(const screendoc_rules *rules, core_str_t name) {
    for (uint32_t index = 0; index < rules->press_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(rules->presses[index].name))) return &rules->presses[index];
    }
    return rules->moves ? screendoc_move_named(name) : NULL;
}

static void press_link(const screendoc_spot *spot, const json_value_t *given) {
    core_str_t path = screendoc_text(screendoc_get(given, press_binding[0]));
    if (path.ptr == NULL) {
        screendoc_say(spot->judge, spot->where, "must come from the data, from a column that is a link.");
        return;
    }
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(press_binding, 1))) return;
    screendoc_column column = screendoc_column_named(spot, path);
    if (!column.known || column.kind == ROWS_COLUMN_LINK) return;
    screendoc_refuse(spot->judge, spot->where, &(screendoc_reason){.before = "", .given = path, .after = " is not a link of the row."});
}

static void press_value(const screendoc_spot *spot, const char *name, const json_value_t *given) {
    core_str_t path = screendoc_text(screendoc_get(given, "@path"));
    core_str_t wanted = core_str_from_cstr(name);
    if (json_type(given) != JSON_OBJECT || path.ptr == NULL) {
        screendoc_reason reason = {.before = "its value must come from the data, from the column ", .given = wanted, .after = "."};
        screendoc_refuse(spot->judge, spot->where, &reason);
        return;
    }
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(press_binding, 1))) return;
    screendoc_column column = screendoc_column_named(spot, path);
    if (!column.known) return;
    bool exact = column.kind == ROWS_COLUMN_IDENTITY || column.kind == ROWS_COLUMN_SWITCH;
    if (exact && core_str_eq(path, wanted)) return;
    screendoc_refuse(spot->judge, spot->where, &(screendoc_reason){.before = "must be the column ", .given = wanted, .after = " of the row, no other."});
}

static void press_context(const screendoc_spot *spot, const screendoc_press *press, const json_value_t *context) {
    for (uint32_t index = 0; index < press->take_count; index++) {
        const json_value_t *given = screendoc_get(context, press->takes[index]);
        screendoc_spot inner = *spot;
        inner.where.setting = core_str_from_cstr(press->takes[index]);
        if (given == NULL) {
            screendoc_say(spot->judge, inner.where, "is missing in the context of the action.");
        } else if (press == &screendoc_moves[0]) {
            press_link(&inner, given);
        } else if (!press->names_screen) {
            press_value(&inner, press->takes[index], given);
        } else if (!screendoc_name_sound(screendoc_text(given), PRESS_SCREEN_MAX)) {
            screendoc_say(spot->judge, inner.where, "must be the name of a screen, like week.");
        }
    }
}

void screendoc_press_judge(const screendoc_spot *spot, const json_value_t *given) {
    const json_value_t *event = screendoc_get(given, "event");
    const json_value_t *context = screendoc_get(event, "context");
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(press_action, 1))) return;
    if (!screendoc_only(spot->judge, spot->where, event, screendoc_names_text(press_event, 2))) return;
    core_str_t name = screendoc_text(screendoc_get(event, "name"));
    const screendoc_press *press = screendoc_press_named(spot->judge->rules, name);
    if (press == NULL) {
        if (name.ptr == NULL) name = core_str_from_cstr("");
        screendoc_reason reason = {.before = "", .given = name, .after = " is not an action a button can start.", .close = true};
        reason.names = screendoc_names_presses(spot->judge->rules);
        screendoc_refuse(spot->judge, spot->where, &reason);
        return;
    }
    if (context != NULL && !screendoc_only(spot->judge, spot->where, context, screendoc_names_text(press->takes, press->take_count))) return;
    press_context(spot, press, context);
}
