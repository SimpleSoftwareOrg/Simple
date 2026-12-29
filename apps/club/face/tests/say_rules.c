#include <string.h>

#include "apps/club/face/tests/say_kit_internal.h"

enum { SAY_CENTS = 100, SAY_TENS = 10, SAY_GROUPED = 100000 };

say_value say_text(core_str_t text) {
    return (say_value){.sort = SAY_TEXT, .text = text};
}

static say_value say_switch(bool holds) {
    return (say_value){.sort = SAY_SWITCH, .holds = holds};
}

static say_value say_later(const json_value_t *expression) {
    return expression == NULL ? (say_value){0} : (say_value){.sort = SAY_LATER, .list = expression};
}

static bool say_empty(say_value value) {
    return value.sort == SAY_NONE || (value.sort == SAY_TEXT && value.text.len == 0) || (value.sort == SAY_LIST && json_len(value.list) == 0);
}

static say_value say_known(const say_call *call) {
    return say_empty(call->got[0]) ? say_later(say_get(call->takes, "otherwise")) : call->got[0];
}

static say_value say_required(const say_call *call) {
    return say_switch(!say_empty(call->got[0]));
}

static say_value say_not(const say_call *call) {
    return call->got[0].sort == SAY_SWITCH ? say_switch(!call->got[0].holds) : say_broken("not of something that is no switch");
}

static say_value say_and(const say_call *call) {
    return say_switch(call->holding > 0 && call->holding == json_len(call->list));
}

static say_value say_or(const say_call *call) {
    return say_switch(call->holding > 0);
}

static say_value say_choose(const say_call *call) {
    say_value when = call->got[0];
    if (when.sort == SAY_NONE) return say_later(say_get(call->takes, "unknown"));
    if (when.sort != SAY_SWITCH) return say_broken("a choice by something that is no switch");
    return say_later(say_get(call->takes, when.holds ? "then" : "else"));
}

static say_value say_pick(const say_call *call) {
    if (call->got[0].sort == SAY_NONE) return call->got[0];
    const json_value_t *hit = json_obj_get(say_get(call->takes, "from"), call->got[0].text);
    return say_later(hit != NULL ? hit : say_get(call->takes, "otherwise"));
}

static int say_order(say_value first, say_value second) {
    if (first.sort != second.sort) say_wrong("two sorts are compared");
    if (first.sort == SAY_SWITCH) return (int)first.holds - (int)second.holds;
    if (first.sort == SAY_NUMBER) return (first.number > second.number) - (first.number < second.number);
    size_t shorter = first.text.len < second.text.len ? first.text.len : second.text.len;
    int order = shorter == 0 ? 0 : memcmp(first.text.ptr, second.text.ptr, shorter);
    return order != 0 ? order : (first.text.len > second.text.len) - (first.text.len < second.text.len);
}

static bool say_both(const say_call *call) {
    return call->got[0].sort != SAY_NONE && call->got[1].sort != SAY_NONE;
}

static say_value say_equal(const say_call *call) {
    return say_both(call) ? say_switch(say_order(call->got[0], call->got[1]) == 0) : (say_value){0};
}

static say_value say_greater(const say_call *call) {
    return say_both(call) ? say_switch(say_order(call->got[0], call->got[1]) > 0) : (say_value){0};
}

static say_value say_at_most(const say_call *call) {
    return say_both(call) ? say_switch(say_order(call->got[0], call->got[1]) <= 0) : (say_value){0};
}

static say_value say_count(const say_call *call) {
    const json_value_t *rows = call->got[0].list;
    say_value where = call->got[1];
    say_value count = {.sort = SAY_NUMBER, .number = where.sort == SAY_NONE ? (int64_t)json_len(rows) : 0};
    if (where.sort == SAY_NONE) return count;
    for (size_t index = 0; index < json_len(rows); index++) {
        const say_row row = {.root = call->scene->root, .row = json_at(rows, index)};
        if (say_order(say_look(&row, where.text), call->got[2]) == 0) count.number++;
    }
    return count;
}

static say_value say_number(const say_call *call) {
    say_value value = call->got[0];
    core_buf_t out = say_place();
    if (value.sort == SAY_NONE) return value;
    if (value.sort != SAY_NUMBER || value.number < 0) return say_broken("a number that is none");
    core_buf_put_u64(&out, (uint64_t)value.number);
    return say_text(core_buf_str(&out));
}

static say_value say_amount(const say_call *call) {
    say_value value = call->got[0];
    core_buf_t out = say_place();
    if (value.sort == SAY_NONE) return value;
    if (value.sort != SAY_NUMBER || value.number < 0) return say_broken("an amount that is none");
    uint64_t cents = (uint64_t)value.number;
    core_buf_put_u64(&out, cents / SAY_CENTS);
    core_buf_put_char(&out, '.');
    core_buf_put_u64(&out, cents / SAY_TENS % SAY_TENS);
    core_buf_put_u64(&out, cents % SAY_TENS);
    core_buf_put_str(&out, core_str_from_cstr("\xC2\xA0\xE2\x82\xAC"));
    return say_text(core_buf_str(&out));
}

static say_value say_money(const say_call *call) {
    say_value value = call->got[0];
    if (value.sort == SAY_NUMBER && value.number >= SAY_GROUPED) return say_broken("an amount with thousands");
    return say_amount(call);
}

static say_value say_whole_number(int64_t number) {
    return (say_value){.sort = SAY_NUMBER, .number = number};
}

static bool say_numbers(const say_call *call) {
    return call->got[0].sort == SAY_NUMBER && call->got[1].sort == SAY_NUMBER;
}

static say_value say_divide(const say_call *call) {
    if (!say_both(call)) return (say_value){0};
    if (!say_numbers(call) || call->got[1].number == 0) return say_broken("a division of something that is no number");
    if (call->got[0].number % call->got[1].number != 0) return say_broken("a division with a rest");
    return say_whole_number(call->got[0].number / call->got[1].number);
}

static say_value say_subtract(const say_call *call) {
    if (!say_both(call)) return (say_value){0};
    return say_numbers(call) ? say_whole_number(call->got[0].number - call->got[1].number) : say_broken("a difference of something that is no number");
}

static say_value say_largest(const say_call *call) {
    const json_value_t *rows = call->got[0].list;
    say_value largest = {0};
    for (size_t index = 0; index < json_len(rows); index++) {
        const say_row row = {.root = call->scene->root, .row = json_at(rows, index)};
        say_value value = say_look(&row, call->got[1].text);
        if (value.sort == SAY_NONE) return value;
        if (index == 0 || say_order(value, largest) > 0) largest = value;
    }
    return largest;
}

static say_value say_day(const say_call *call) {
    return say_date(call->got[0], call->got[1].text);
}

static say_value say_string(const say_call *call) {
    return core_buf_overflow(&call->said) ? say_broken("a text that is too long") : say_text(core_buf_str(&call->said));
}

static say_value say_plural(const say_call *call) {
    static const char *const names[] = {"zero", "one", "two"};
    say_value value = call->got[0];
    if (value.sort != SAY_NUMBER) return say_broken("a number of things that is none");
    bool named = value.number >= 0 && value.number < (int64_t)(sizeof names / sizeof names[0]);
    const json_value_t *form = named ? say_get(call->takes, names[value.number]) : NULL;
    return say_later(form != NULL ? form : say_get(call->takes, "other"));
}

static const say_function say_functions[] = {
    {.name = "formatString", .rule = say_string, .gathers = SAY_GATHERS_TEXTS},
    {.name = "formatDate", .takes = {"value", "format"}, .rule = say_day},
    {.name = "formatNumber", .takes = {"value"}, .rule = say_number},
    {.name = "formatMinorUnits", .takes = {"value"}, .rule = say_amount},
    {.name = "juiMoney", .takes = {"value"}, .rule = say_money},
    {.name = "juiDivide", .takes = {"a", "b"}, .rule = say_divide},
    {.name = "juiSubtract", .takes = {"a", "b"}, .rule = say_subtract},
    {.name = "juiLargest", .takes = {"values", "field"}, .rule = say_largest},
    {.name = "juiKnown", .takes = {"value"}, .rule = say_known},
    {.name = "required", .takes = {"value"}, .rule = say_required},
    {.name = "not", .takes = {"value"}, .rule = say_not},
    {.name = "and", .rule = say_and, .gathers = SAY_GATHERS_SWITCHES},
    {.name = "or", .rule = say_or, .gathers = SAY_GATHERS_SWITCHES},
    {.name = "juiChoose", .takes = {"if"}, .rule = say_choose},
    {.name = "juiPick", .takes = {"value"}, .rule = say_pick},
    {.name = "juiEqual", .takes = {"a", "b"}, .rule = say_equal},
    {.name = "juiGreater", .takes = {"a", "b"}, .rule = say_greater},
    {.name = "juiAtMost", .takes = {"a", "b"}, .rule = say_at_most},
    {.name = "juiCount", .takes = {"values", "where", "is"}, .rule = say_count},
    {.name = "pluralize", .takes = {"value"}, .rule = say_plural},
};

const say_function *say_function_named(core_str_t name) {
    for (size_t index = 0; index < sizeof say_functions / sizeof say_functions[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(say_functions[index].name))) return &say_functions[index];
    }
    return NULL;
}

say_value say_ruled(const say_call *call) {
    return say_functions[call->function - say_functions].rule(call);
}
