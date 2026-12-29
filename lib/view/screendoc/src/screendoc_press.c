#include "lib/view/screendoc/src/screendoc_internal.h"

enum { PRESS_SCREEN_MAX = 32 };

static const char *const press_action[] = {"event"};
static const char *const press_event[] = {"name", "context"};
static const char *const press_binding[] = {"@path"};

static const char *const press_goes_to[] = {"to"};
static const char *const press_tap_takes[] = {"tap", "thing", "seen", "named", "kind"};

const screendoc_press screendoc_moves[] = {
    {.name = "_go", .takes = press_goes_to, .take_count = 1},
    {.name = "_back"},
    {.name = "_again"},
    {.name = "_next"},
    {.name = "_first"},
    {.name = "_press", .takes = press_tap_takes, .take_count = 3, .may_count = 2},
};
const uint32_t screendoc_move_count = sizeof screendoc_moves / sizeof screendoc_moves[0];

const screendoc_press *screendoc_move_named(core_str_t name) {
    for (uint32_t index = 0; index < screendoc_move_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(screendoc_moves[index].name))) return &screendoc_moves[index];
    }
    return NULL;
}

static core_str_t press_name_at(const void *list, uint32_t index) {
    const screendoc_rules *rules = list;
    if (index < rules->press_count) return core_str_from_cstr(rules->presses[index].name);
    return core_str_from_cstr(screendoc_moves[index - rules->press_count].name);
}

screendoc_names screendoc_names_presses(const screendoc_rules *rules) {
    uint32_t moves = rules->moves ? screendoc_move_count : 0;
    return (screendoc_names){.named = press_name_at, .list = rules, .count = rules->press_count + moves};
}

const screendoc_press *screendoc_press_named(const screendoc_rules *rules, core_str_t name) {
    for (uint32_t index = 0; index < rules->press_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(rules->presses[index].name))) return &rules->presses[index];
    }
    return rules->moves ? screendoc_move_named(name) : NULL;
}

static bool press_link_name(core_str_t text, core_str_t *name) {
    core_str_t before = {0};
    return core_str_split_once(text, core_str_from_cstr("link:"), &before, name) && before.len == 0;
}

core_str_t screendoc_link_of(const json_value_t *action) {
    const json_value_t *event = screendoc_get(action, press_action[0]);
    core_str_t name = {0};
    if (!core_str_eq(screendoc_text(screendoc_get(event, press_event[0])), core_str_from_cstr(screendoc_moves[0].name))) return name;
    core_str_t text = screendoc_text(screendoc_get(screendoc_get(event, press_event[1]), press_goes_to[0]));
    return text.ptr != NULL && press_link_name(text, &name) ? name : (core_str_t){0};
}

static bool press_link_outside(const screendoc_spot *spot, const json_value_t *given) {
    const screendoc_rules *rules = spot->judge->rules;
    screendoc_names names = screendoc_names_text(rules->links, rules->link_count);
    core_str_t text = screendoc_text(given);
    core_str_t name = {0};
    if (text.ptr == NULL || !press_link_name(text, &name)) return false;
    if (screendoc_names_have(&names, name)) return true;
    screendoc_reason reason = {.before = "", .given = text, .after = " is not a page outside that is set here.", .names = names};
    screendoc_refuse(spot->judge, spot->where, &reason);
    return true;
}

static void press_link(const screendoc_spot *spot, const json_value_t *given) {
    core_str_t path = screendoc_text(screendoc_get(given, press_binding[0]));
    if (press_link_outside(spot, given)) return;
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

static const screendoc_press *press_find_or_refuse(const screendoc_spot *spot, core_str_t name) {
    const screendoc_press *press = screendoc_press_named(spot->judge->rules, name);
    if (press != NULL) return press;
    core_str_t shown = name.ptr == NULL ? core_str_from_cstr("") : name;
    screendoc_reason reason = {.before = "", .given = shown, .after = " is not an action a button can start.", .close = true};
    reason.names = screendoc_names_presses(spot->judge->rules);
    screendoc_refuse(spot->judge, spot->where, &reason);
    return NULL;
}

static bool press_allowed_on_part(const screendoc_spot *spot, const screendoc_press *press) {
    if (!screendoc_is(spot->part->value, "CalendarEntry") || press == &screendoc_moves[0]) return true;
    screendoc_say(spot->judge, spot->where, "only takes the action \"_go\" with a \"to\" link column.");
    return false;
}

void screendoc_press_judge(const screendoc_spot *spot, const json_value_t *given) {
    const json_value_t *event = screendoc_get(given, "event");
    const json_value_t *context = screendoc_get(event, "context");
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(press_action, 1))) return;
    if (!screendoc_only(spot->judge, spot->where, event, screendoc_names_text(press_event, 2))) return;
    const screendoc_press *press = press_find_or_refuse(spot, screendoc_text(screendoc_get(event, "name")));
    if (press == NULL || !press_allowed_on_part(spot, press)) return;
    screendoc_names known = screendoc_names_text(press->takes, (uint32_t)press->take_count + press->may_count);
    if (context != NULL && !screendoc_only(spot->judge, spot->where, context, known)) return;
    if (press->fields) screendoc_takes_judge(spot, press, context);
    else press_context(spot, press, context);
}

static bool press_is_switch(const screendoc_spot *spot, const json_value_t *given) {
    core_str_t path = screendoc_text(screendoc_get(given, press_binding[0]));
    if (path.ptr == NULL || json_len(given) != 1) return false;
    screendoc_column column = screendoc_column_named(spot, path);
    return !column.known || column.kind == ROWS_COLUMN_SWITCH;
}

void screendoc_checks_judge(const screendoc_spot *spot, const json_value_t *given) {
    static const char *const keys[] = {"condition", "message"};
    const json_value_t *check = json_at(given, 0);
    const json_value_t *message = screendoc_get(check, keys[1]);
    if (json_type(given) != JSON_ARRAY || json_len(given) != 1 || json_type(message) != JSON_STRING) {
        screendoc_say(spot->judge, spot->where, "is a list of one check: a condition from the data and a written message.");
        return;
    }
    if (!screendoc_only(spot->judge, spot->where, check, screendoc_names_text(keys, 2))) return;
    screendoc_words(spot, message);
    if (press_is_switch(spot, screendoc_get(check, keys[0]))) return;
    screendoc_say(spot->judge, spot->where, "its condition must be a switch of the row.");
}

void screendoc_press_busy(const screendoc_spot *spot) {
    bool busy = false;
    const json_value_t *given = screendoc_get(spot->part->value, "juiBusyOnPress");
    const json_value_t *event = screendoc_get(screendoc_get(spot->part->value, "action"), "event");
    bool is_press = spot->judge->rules->moves && core_str_eq(screendoc_text(screendoc_get(event, "name")), core_str_from_cstr("_press"));
    if (!screendoc_is(spot->part->value, "Button")) return;
    if (!is_press && given != NULL) screendoc_say(spot->judge, spot->where, "takes \"juiBusyOnPress\" only on a Button whose event is \"_press\".");
    if (!is_press || (json_get_bool(given, &busy) && busy)) return;
    screendoc_say(spot->judge, spot->where, "needs \"juiBusyOnPress\":true, written so in the screen, because its event is \"_press\".");
}
