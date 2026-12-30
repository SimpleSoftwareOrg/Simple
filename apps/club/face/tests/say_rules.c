#include <string.h>

#include "apps/club/face/tests/say_kit_internal.h"
#include "lib/base/core/narrow.h"

enum { SAY_CENTS = 100, SAY_TENS = 10, SAY_THOUSAND = 1000, SAY_DECIMALS = 6 };
enum { SAY_FIELD = 1, SAY_WHERE = 2, SAY_IS = 3 };

typedef enum { SAY_SUMS, SAY_COUNTS, SAY_FINDS_LARGEST } say_listing;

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
    if (first.sort != second.sort || first.decimals != second.decimals) say_wrong("two sorts are compared");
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

static say_value say_less(const say_call *call) {
    return say_both(call) ? say_switch(say_order(call->got[0], call->got[1]) < 0) : (say_value){0};
}

static bool say_reckons(say_value value) {
    if (value.sort == SAY_NONE) return false;
    if (value.sort != SAY_NUMBER || value.decimals > 0) say_wrong("a sum of something that is no whole number");
    return value.sort == SAY_NUMBER && value.number <= INT64_MAX / 2 && value.number >= -(INT64_MAX / 2);
}

static say_value say_whole(int64_t number) {
    const say_value whole = {.sort = SAY_NUMBER, .number = number};
    return say_reckons(whole) ? whole : (say_value){0};
}

static say_value say_plus(say_value first, say_value second) {
    return say_reckons(first) && say_reckons(second) ? say_whole(first.number + second.number) : (say_value){0};
}

static say_value say_add(const say_call *call) {
    return say_plus(call->got[0], call->got[1]);
}

static say_value say_subtract(const say_call *call) {
    say_value taken = call->got[1];
    if (!say_reckons(taken)) return (say_value){0};
    taken.number = -taken.number;
    return say_plus(call->got[0], taken);
}

static say_value say_multiply(const say_call *call) {
    int64_t number = 0;
    if (!say_reckons(call->got[0]) || !say_reckons(call->got[1])) return (say_value){0};
    return __builtin_mul_overflow(call->got[0].number, call->got[1].number, &number) ? (say_value){0} : say_whole(number);
}

static int64_t say_size(int64_t number) {
    return number < 0 ? -number : number;
}

static say_value say_rounded(int64_t whole, int64_t divider) {
    int64_t rest = say_size(whole % divider);
    int64_t step = (whole < 0) == (divider < 0) ? 1 : -1;
    return say_whole(whole / divider + (rest >= say_size(divider) - rest ? step : 0));
}

static say_value say_trimmed(say_value part) {
    for (; part.decimals > 0 && part.number % SAY_TENS == 0; part.decimals--) part.number /= SAY_TENS;
    return part;
}

static say_value say_divide(const say_call *call) {
    say_value whole = call->got[0];
    say_value places = call->got[2];
    if (!say_reckons(whole) || !say_reckons(call->got[1]) || call->got[1].number == 0) return (say_value){0};
    if (places.number < 0 || places.number > SAY_DECIMALS) return (say_value){0};
    for (int64_t place = 0; place < places.number; place++) {
        if (__builtin_mul_overflow(whole.number, SAY_TENS, &whole.number)) return (say_value){0};
    }
    say_value part = say_rounded(whole.number, call->got[1].number);
    return core_narrow_u8((uint64_t)places.number, &part.decimals) ? say_trimmed(part) : (say_value){0};
}

static say_value say_same(say_value first, say_value second) {
    if (first.sort == SAY_NONE || second.sort == SAY_NONE) return (say_value){0};
    if (first.sort == SAY_SWITCH || second.sort == SAY_SWITCH) return say_switch(first.sort == second.sort && first.holds == second.holds);
    return say_switch(say_order(first, second) == 0);
}

static say_value say_wanted(const say_call *call, const say_row *row) {
    if (say_get(call->takes, "where") == NULL) return say_switch(true);
    if (call->got[SAY_WHERE].sort == SAY_NONE) return (say_value){0};
    return say_same(say_look(row, call->got[SAY_WHERE].text), say_get(call->takes, "is") == NULL ? say_switch(true) : call->got[SAY_IS]);
}

static say_value say_larger(say_value first, say_value second) {
    if (second.sort == SAY_NONE || first.sort == SAY_LATER) return second;
    return say_order(second, first) > 0 ? second : first;
}

static say_value say_joined(const say_call *call, const say_row *row, say_listing how, say_value total) {
    if (how == SAY_COUNTS) return say_plus(total, say_whole(1));
    say_value value = say_look(row, call->got[SAY_FIELD].text);
    return how == SAY_SUMS ? say_plus(total, value) : say_larger(total, value);
}

static say_value say_listed(const say_call *call, say_listing how) {
    const json_value_t *rows = call->got[0].list;
    say_value total = {.sort = how == SAY_FINDS_LARGEST ? SAY_LATER : SAY_NUMBER};
    if (call->got[0].sort != SAY_LIST) return (say_value){0};
    for (size_t index = 0; index < json_len(rows) && total.sort != SAY_NONE; index++) {
        const say_row row = {.root = call->scene->root, .row = json_at(rows, index)};
        say_value wanted = say_wanted(call, &row);
        if (wanted.sort == SAY_NONE) return wanted;
        if (wanted.holds) total = say_joined(call, &row, how, total);
    }
    return total.sort == SAY_LATER ? (say_value){0} : total;
}

static say_value say_sum(const say_call *call) {
    return say_listed(call, SAY_SUMS);
}

static say_value say_count(const say_call *call) {
    return say_listed(call, SAY_COUNTS);
}

static say_value say_largest(const say_call *call) {
    return say_listed(call, SAY_FINDS_LARGEST);
}

static say_value say_at_most(const say_call *call) {
    return say_both(call) ? say_switch(say_order(call->got[0], call->got[1]) <= 0) : (say_value){0};
}

static void say_put_grouped(core_buf_t *out, uint64_t number) {
    uint64_t unit = 1;
    while (number / unit >= SAY_THOUSAND) unit *= SAY_THOUSAND;
    core_buf_put_u64(out, number / unit);
    while (unit > 1u) {
        unit /= SAY_THOUSAND;
        uint64_t group = number / unit % SAY_THOUSAND;
        core_buf_put_char(out, ',');
        core_buf_put_u64(out, group / SAY_CENTS);
        core_buf_put_u64(out, group / SAY_TENS % SAY_TENS);
        core_buf_put_u64(out, group % SAY_TENS);
    }
}

static say_value say_number(const say_call *call) {
    say_value value = call->got[0];
    core_buf_t out = say_place();
    if (value.sort == SAY_NONE) return value;
    if (value.sort != SAY_NUMBER || value.number < 0 || value.decimals > 0) return say_broken("a number that is none");
    if (call->got[1].sort == SAY_SWITCH && !call->got[1].holds) core_buf_put_u64(&out, (uint64_t)value.number);
    else say_put_grouped(&out, (uint64_t)value.number);
    return say_text(core_buf_str(&out));
}

static bool say_short_allowed(const say_call *call, say_value value) {
    const size_t wanted = say_get(call->takes, "decimals") == NULL ? 1u : 2u;
    return json_len(call->takes) == wanted && value.sort == SAY_NUMBER && value.number != INT64_MIN;
}

static void say_put_fraction(core_buf_t *out, uint64_t rest, uint64_t unit) {
    if (rest == 0) return;
    core_buf_put_char(out, '.');
    for (; rest > 0; rest %= unit) {
        unit /= SAY_TENS;
        core_buf_put_u64(out, rest / unit);
    }
}

static say_value say_short(const say_call *call) {
    say_value value = call->got[0];
    core_buf_t out = say_place();
    uint64_t unit = 1;
    if (value.sort == SAY_NONE) return value;
    if (!say_short_allowed(call, value)) return say_broken("a short number that is none");
    uint64_t size = (uint64_t)(value.number < 0 ? -value.number : value.number);
    if (value.number < 0) core_buf_put_str(&out, core_str_from_cstr("\xE2\x88\x92"));
    for (uint32_t place = 0; place < value.decimals; place++) unit *= SAY_TENS;
    say_put_grouped(&out, size / unit);
    say_put_fraction(&out, size % unit, unit);
    return say_text(core_buf_str(&out));
}

static say_value say_money(const say_call *call) {
    say_value value = call->got[0];
    core_buf_t out = say_place();
    if (value.sort == SAY_NONE) return value;
    if (value.sort != SAY_NUMBER || value.number == INT64_MIN || value.decimals > 0) return say_broken("an amount that is none");
    uint64_t cents = (uint64_t)(value.number < 0 ? -value.number : value.number);
    if (value.number < 0) core_buf_put_str(&out, core_str_from_cstr("\xE2\x88\x92"));
    say_put_grouped(&out, cents / SAY_CENTS);
    core_buf_put_char(&out, '.');
    core_buf_put_u64(&out, cents / SAY_TENS % SAY_TENS);
    core_buf_put_u64(&out, cents % SAY_TENS);
    core_buf_put_str(&out, core_str_from_cstr("\xC2\xA0\xE2\x82\xAC"));
    return say_text(core_buf_str(&out));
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
    {.name = "formatNumber", .takes = {"value", "grouping"}, .rule = say_number},
    {.name = "juiNumber", .takes = {"value"}, .rule = say_short},
    {.name = "juiMoney", .takes = {"value"}, .rule = say_money},
    {.name = "juiKnown", .takes = {"value"}, .rule = say_known},
    {.name = "required", .takes = {"value"}, .rule = say_required},
    {.name = "not", .takes = {"value"}, .rule = say_not},
    {.name = "and", .rule = say_and, .gathers = SAY_GATHERS_SWITCHES},
    {.name = "or", .rule = say_or, .gathers = SAY_GATHERS_SWITCHES},
    {.name = "juiChoose", .takes = {"if"}, .rule = say_choose},
    {.name = "juiPick", .takes = {"value"}, .rule = say_pick},
    {.name = "juiEqual", .takes = {"a", "b"}, .rule = say_equal},
    {.name = "juiGreater", .takes = {"a", "b"}, .rule = say_greater},
    {.name = "juiLess", .takes = {"a", "b"}, .rule = say_less},
    {.name = "juiAdd", .takes = {"a", "b"}, .rule = say_add},
    {.name = "juiSubtract", .takes = {"a", "b"}, .rule = say_subtract},
    {.name = "juiMultiply", .takes = {"a", "b"}, .rule = say_multiply},
    {.name = "juiDivide", .takes = {"a", "b", "decimals"}, .rule = say_divide},
    {.name = "juiSum", .takes = {"values", "field", "where", "is"}, .rule = say_sum},
    {.name = "juiLargest", .takes = {"values", "field", "where", "is"}, .rule = say_largest},
    {.name = "juiAtMost", .takes = {"a", "b"}, .rule = say_at_most},
    {.name = "juiCount", .takes = {"values", NULL, "where", "is"}, .rule = say_count},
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
