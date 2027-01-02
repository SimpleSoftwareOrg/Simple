#include "lib/view/screendoc/src/screendoc_internal.h"

enum { TAKES_LIST_BITS = 32u };

static const char *const takes_binding[] = {"@path"};

static void takes_input(const screendoc_spot *spot, const screendoc_press *press, uint32_t place, core_str_t name) {
    const json_value_t *input = screendoc_field_input(spot->judge->doc, name);
    if (input == NULL) {
        screendoc_reason reason = {.before = "no input of this screen fills the field ", .given = name, .after = "."};
        screendoc_refuse(spot->judge, spot->where, &reason);
    } else if (screendoc_is(input, "MoneyInput") && (press->money >> place & 1u) == 0) {
        screendoc_say(spot->judge, spot->where, "is no amount of money, so a MoneyInput cannot fill it. Take a TextField.");
    }
}

static void takes_path(const screendoc_spot *spot, const screendoc_press *press, uint32_t place, const json_value_t *given) {
    core_str_t name = {0};
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(takes_binding, 1))) return;
    if (screendoc_field_of(given, &name)) {
        takes_input(spot, press, place, name);
        return;
    }
    if (spot->part->scope == SCREENDOC_TOP) {
        screendoc_say(spot->judge, spot->where,
                      "is written here, or the field of an input, {\"@path\":\"/form/name\"}. Inside a list it can be a column of the row.");
        return;
    }
    screendoc_column column = screendoc_column_named(spot, screendoc_text(screendoc_get(given, takes_binding[0])));
    bool shown_only = column.kind == ROWS_COLUMN_PICTURE || column.kind == ROWS_COLUMN_LINK;
    if (column.known && (column.list || shown_only)) screendoc_say(spot->judge, spot->where, "takes a value, no list, picture or link.");
}

static void takes_one(const screendoc_spot *spot, const screendoc_press *press, uint32_t place, const json_value_t *given) {
    json_type_t type = json_type(given);
    if (place < TAKES_LIST_BITS && (press->lists >> place & 1u) != 0) screendoc_list_take_judge(spot, given);
    else if (type == JSON_OBJECT) takes_path(spot, press, place, given);
    else if (type == JSON_STRING) screendoc_literal(spot->judge, spot->where, screendoc_text(given));
    else if (type != JSON_NUMBER && type != JSON_BOOL) screendoc_say(spot->judge, spot->where, "is one value: text, a number, true or false.");
}

void screendoc_takes_judge(const screendoc_spot *spot, const screendoc_press *press, const json_value_t *context) {
    for (uint32_t place = 0; place < (uint32_t)press->take_count + press->may_count; place++) {
        const json_value_t *given = screendoc_get(context, press->takes[place]);
        screendoc_spot inner = *spot;
        inner.where.setting = core_str_from_cstr(press->takes[place]);
        if (given != NULL) takes_one(&inner, press, place, given);
        else if (place < press->take_count) screendoc_say(spot->judge, inner.where, "is needed by this action, but is missing in its context.");
    }
}
