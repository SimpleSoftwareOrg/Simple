#include <string.h>

#include "apps/club/face/tests/say_kit_internal.h"

typedef say_value (*say_rule)(const json_value_t *takes, const say_row *scene);

typedef struct say_function {
    const char *name;
    say_rule rule;
} say_function;

say_value say_text(core_str_t text) {
    return (say_value){.sort = SAY_TEXT, .text = text};
}

static say_value say_switch(bool holds) {
    return (say_value){.sort = SAY_SWITCH, .holds = holds};
}

static say_value say_plain(const json_value_t *given) {
    say_value value = {0};
    json_type_t type = json_type(given);
    if (type == JSON_STRING && json_get_str(given, &value.text)) value.sort = SAY_TEXT;
    else if (type == JSON_BOOL && json_get_bool(given, &value.holds)) value.sort = SAY_SWITCH;
    else if (type == JSON_NUMBER && json_get_i64(given, &value.number)) value.sort = SAY_NUMBER;
    else if (type == JSON_ARRAY) value = (say_value){.sort = SAY_LIST, .list = given};
    else if (type != JSON_NULL) return say_broken("a value of an unknown sort");
    return value;
}

static const json_value_t *say_cell(const say_row *scene, const json_value_t *row, core_str_t key) {
    core_str_t like = {0};
    const json_value_t *cell = json_obj_get(row, key);
    if (cell != NULL || !json_get_str(json_obj_get(row, core_str_from_cstr("like")), &like)) return cell;
    return json_obj_get(json_obj_get(json_obj_get(scene->root, core_str_from_cstr("likes")), like), key);
}

say_value say_look(const say_row *scene, core_str_t path) {
    bool whole = core_str_starts_with(path, core_str_from_cstr("/"));
    const json_value_t *found = whole ? scene->root : scene->row;
    core_str_t rest = whole ? (core_str_t){path.ptr + 1, path.len - 1u} : path;
    while (rest.len > 0) {
        core_str_t key = rest;
        core_str_t after = {0};
        if (!core_str_split_once(rest, core_str_from_cstr("/"), &key, &after)) key = rest;
        found = say_cell(scene, found, key);
        rest = after;
    }
    return found == NULL ? say_broken("a fact that is not in the data") : say_plain(found);
}

static say_value say_take(const json_value_t *takes, const char *name, const say_row *scene) {
    const json_value_t *given = json_obj_get(takes, core_str_from_cstr(name));
    return given == NULL ? (say_value){0} : say_compute(given, scene);
}

static bool say_empty(say_value value) {
    return value.sort == SAY_NONE || (value.sort == SAY_TEXT && value.text.len == 0) || (value.sort == SAY_LIST && json_len(value.list) == 0);
}

static say_value say_known(const json_value_t *takes, const say_row *scene) {
    say_value value = say_take(takes, "value", scene);
    return say_empty(value) ? say_take(takes, "otherwise", scene) : value;
}

static say_value say_required(const json_value_t *takes, const say_row *scene) {
    return say_switch(!say_empty(say_take(takes, "value", scene)));
}

static say_value say_not(const json_value_t *takes, const say_row *scene) {
    say_value value = say_take(takes, "value", scene);
    return value.sort == SAY_SWITCH ? say_switch(!value.holds) : say_broken("not of something that is no switch");
}

static uint32_t say_holding(const json_value_t *takes, const say_row *scene, size_t *count) {
    const json_value_t *values = json_obj_get(takes, core_str_from_cstr("values"));
    uint32_t holding = 0;
    *count = json_len(values);
    for (size_t index = 0; index < *count; index++) {
        say_value value = say_compute(json_at(values, index), scene);
        if (value.sort == SAY_SWITCH && value.holds) holding++;
    }
    return holding;
}

static say_value say_and(const json_value_t *takes, const say_row *scene) {
    size_t count = 0;
    uint32_t holding = say_holding(takes, scene, &count);
    return say_switch(count > 0 && holding == count);
}

static say_value say_or(const json_value_t *takes, const say_row *scene) {
    size_t count = 0;
    return say_switch(say_holding(takes, scene, &count) > 0);
}

static say_value say_choose(const json_value_t *takes, const say_row *scene) {
    say_value when = say_take(takes, "if", scene);
    if (when.sort == SAY_NONE) return say_take(takes, "unknown", scene);
    if (when.sort != SAY_SWITCH) return say_broken("a choice by something that is no switch");
    return say_take(takes, when.holds ? "then" : "else", scene);
}

static say_value say_pick(const json_value_t *takes, const say_row *scene) {
    say_value value = say_take(takes, "value", scene);
    if (value.sort == SAY_NONE) return value;
    const json_value_t *hit = json_obj_get(json_obj_get(takes, core_str_from_cstr("from")), value.text);
    return hit != NULL ? say_compute(hit, scene) : say_take(takes, "otherwise", scene);
}

static int say_order(say_value first, say_value second) {
    if (first.sort != second.sort) (void)say_broken("two sorts are compared");
    if (first.sort == SAY_SWITCH) return (int)first.holds - (int)second.holds;
    if (first.sort == SAY_NUMBER) return (first.number > second.number) - (first.number < second.number);
    size_t shorter = first.text.len < second.text.len ? first.text.len : second.text.len;
    int order = shorter == 0 ? 0 : memcmp(first.text.ptr, second.text.ptr, shorter);
    return order != 0 ? order : (first.text.len > second.text.len) - (first.text.len < second.text.len);
}

static bool say_both(const json_value_t *takes, const say_row *scene, int *order) {
    say_value first = say_take(takes, "a", scene);
    say_value second = say_take(takes, "b", scene);
    if (first.sort == SAY_NONE || second.sort == SAY_NONE) return false;
    *order = say_order(first, second);
    return true;
}

static say_value say_equal(const json_value_t *takes, const say_row *scene) {
    int order = 0;
    return say_both(takes, scene, &order) ? say_switch(order == 0) : (say_value){0};
}

static say_value say_greater(const json_value_t *takes, const say_row *scene) {
    int order = 0;
    return say_both(takes, scene, &order) ? say_switch(order > 0) : (say_value){0};
}

static say_value say_at_most(const json_value_t *takes, const say_row *scene) {
    int order = 0;
    return say_both(takes, scene, &order) ? say_switch(order <= 0) : (say_value){0};
}

static say_value say_count(const json_value_t *takes, const say_row *scene) {
    say_value rows = say_take(takes, "values", scene);
    say_value where = say_take(takes, "where", scene);
    say_value wanted = say_take(takes, "is", scene);
    say_value count = {.sort = SAY_NUMBER, .number = where.sort == SAY_NONE ? (int64_t)json_len(rows.list) : 0};
    if (where.sort == SAY_NONE) return count;
    for (size_t index = 0; index < json_len(rows.list); index++) {
        const say_row row = {.root = scene->root, .row = json_at(rows.list, index)};
        if (say_order(say_look(&row, where.text), wanted) == 0) count.number++;
    }
    return count;
}

static say_value say_number(const json_value_t *takes, const say_row *scene) {
    say_value value = say_take(takes, "value", scene);
    core_buf_t out = say_place();
    if (value.sort == SAY_NONE) return value;
    if (value.sort != SAY_NUMBER || value.number < 0) return say_broken("a number that is none");
    core_buf_put_u64(&out, (uint64_t)value.number);
    return say_text(core_buf_str(&out));
}

static say_value say_amount(const json_value_t *takes, const say_row *scene) {
    say_value value = say_take(takes, "value", scene);
    core_buf_t out = say_place();
    if (value.sort == SAY_NONE) return value;
    if (value.sort != SAY_NUMBER || value.number < 0) return say_broken("an amount that is none");
    core_buf_put_u64(&out, (uint64_t)value.number / 100u);
    core_buf_put_char(&out, '.');
    core_buf_put_char(&out, (char)('0' + value.number / 10 % 10));
    core_buf_put_char(&out, (char)('0' + value.number % 10));
    core_buf_put_str(&out, core_str_from_cstr("\xC2\xA0\xE2\x82\xAC"));
    return say_text(core_buf_str(&out));
}

static say_value say_day(const json_value_t *takes, const say_row *scene) {
    return say_date(say_take(takes, "value", scene), say_take(takes, "format", scene).text);
}

static say_value say_string(const json_value_t *takes, const say_row *scene) {
    core_str_t pattern = {0};
    if (!json_get_str(json_obj_get(takes, core_str_from_cstr("value")), &pattern)) return say_broken("a pattern that is no text");
    return say_template(pattern, scene);
}

static say_value say_plural(const json_value_t *takes, const say_row *scene) {
    static const char *const names[] = {"zero", "one", "two"};
    say_value value = say_take(takes, "value", scene);
    if (value.sort != SAY_NUMBER) return say_broken("a number of things that is none");
    bool named = value.number >= 0 && value.number < (int64_t)(sizeof names / sizeof names[0]);
    const char *name = named ? names[value.number] : "other";
    return say_take(takes, json_obj_get(takes, core_str_from_cstr(name)) != NULL ? name : "other", scene);
}

static const say_function say_functions[] = {
    {"formatString", say_string}, {"formatDate", say_day}, {"formatNumber", say_number}, {"formatMinorUnits", say_amount},
    {"juiKnown", say_known}, {"required", say_required}, {"not", say_not}, {"and", say_and}, {"or", say_or}, {"juiChoose", say_choose},
    {"juiPick", say_pick}, {"juiEqual", say_equal}, {"juiGreater", say_greater}, {"juiAtMost", say_at_most}, {"juiCount", say_count},
    {"pluralize", say_plural},
};

say_value say_compute(const json_value_t *given, const say_row *scene) {
    core_str_t name = {0};
    if (json_type(given) != JSON_OBJECT) return say_plain(given);
    if (json_get_str(json_obj_get(given, core_str_from_cstr("@path")), &name)) return say_look(scene, name);
    if (!json_get_str(json_obj_get(given, core_str_from_cstr("@call")), &name)) return say_broken("an object that is no call");
    for (size_t index = 0; index < sizeof say_functions / sizeof say_functions[0]; index++) {
        if (!core_str_eq(name, core_str_from_cstr(say_functions[index].name))) continue;
        return say_functions[index].rule(json_obj_get(given, core_str_from_cstr("args")), scene);
    }
    return say_broken("a function this kit does not know");
}
