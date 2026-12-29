#include "lib/view/screendoc/compute/src/screendoc_compute_internal.h"

enum { RULE_DECIMALS_MAX = 6, RULE_CURRENCY_BYTES = 3 };

static bool rule_decimals(const compute_job *job, uint32_t call) {
    const compute_node *given = compute_child(job, call, "decimals");
    if (given == NULL) return true;
    if (given->text.len == 1 && given->text.ptr[0] >= '0' && given->text.ptr[0] <= '0' + RULE_DECIMALS_MAX) return true;
    return compute_wrong(job, (uint32_t)(given - job->work->nodes), " is a whole number from 0 to 6.") != COMPUTE_BROKEN;
}

static uint32_t rule_counted(uint32_t type) {
    return type == COMPUTE_PLAIN ? COMPUTE_NUMBER : type;
}

uint32_t compute_rule_sum(const compute_job *job, uint32_t call) {
    uint32_t one = compute_child(job, call, "a")->type;
    uint32_t other = compute_child(job, call, "b")->type;
    if (rule_counted(one) == rule_counted(other)) return rule_counted(one);
    return compute_wrong(job, call, " takes money with money, or a number with a number. A written amount of money belongs in the data.");
}

uint32_t compute_rule_times(const compute_job *job, uint32_t call) {
    uint32_t one = rule_counted(compute_child(job, call, "a")->type);
    uint32_t other = rule_counted(compute_child(job, call, "b")->type);
    if (one == COMPUTE_MONEY && other == COMPUTE_MONEY) return compute_wrong(job, call, " does not take money twice.");
    return one == COMPUTE_MONEY || other == COMPUTE_MONEY ? COMPUTE_MONEY : COMPUTE_NUMBER;
}

uint32_t compute_rule_divide(const compute_job *job, uint32_t call) {
    uint32_t one = rule_counted(compute_child(job, call, "a")->type);
    uint32_t other = rule_counted(compute_child(job, call, "b")->type);
    if (!rule_decimals(job, call)) return COMPUTE_BROKEN;
    if (one == other) return COMPUTE_NUMBER;
    if (one == COMPUTE_NUMBER) return compute_wrong(job, call, " divides money by a number or by money, never a number by money.");
    if (compute_child(job, call, "decimals") == NULL) return COMPUTE_MONEY;
    return compute_wrong(job, call, " gives money in whole cents, so it takes no decimals.");
}

uint32_t compute_rule_share(const compute_job *job, uint32_t call) {
    uint32_t part = rule_counted(compute_child(job, call, "part")->type);
    uint32_t whole = rule_counted(compute_child(job, call, "whole")->type);
    if (!rule_decimals(job, call)) return COMPUTE_BROKEN;
    return part == whole ? COMPUTE_NUMBER : compute_wrong(job, call, " takes money of money, or a number of a number.");
}

uint32_t compute_rule_format(const compute_job *job, uint32_t call) {
    const compute_node *currency = compute_child(job, call, "currency");
    if (!rule_decimals(job, call)) return COMPUTE_BROKEN;
    if (currency == NULL || currency->text.len == RULE_CURRENCY_BYTES) return COMPUTE_TEXT;
    return compute_wrong(job, call, " takes a currency of three capital letters, such as EUR.");
}

static const char *rule_shape(uint32_t type) {
    if (type == COMPUTE_DAY) return "0000-00-00";
    if (type == COMPUTE_MOMENT) return "0000-00-00T00:00";
    return type == COMPUTE_CLOCK ? "00:00" : NULL;
}

static bool rule_shaped(core_str_t text, const char *shape) {
    core_str_t wanted = core_str_from_cstr(shape);
    for (size_t index = 0; index < wanted.len && index < text.len; index++) {
        bool digit = text.ptr[index] >= '0' && text.ptr[index] <= '9';
        if (wanted.ptr[index] == '0' ? !digit : text.ptr[index] != wanted.ptr[index]) return false;
    }
    return text.len == wanted.len;
}

static core_str_t rule_state_at(const void *list, uint32_t index) {
    core_str_t left = core_str_from_cstr(((const rows_field *)list)->states);
    core_str_t word = {0};
    for (uint32_t place = 0; place <= index; place++) {
        if (!rows_state_next(&left, &word)) return core_str_from_cstr("");
    }
    return word;
}

static screendoc_names rule_states(const rows_field *field) {
    core_str_t left = core_str_from_cstr(field->states);
    core_str_t word = {0};
    uint32_t count = 0;
    while (rows_state_next(&left, &word)) count++;
    return (screendoc_names){.named = rule_state_at, .list = field, .count = count};
}

static bool rule_state(const compute_job *job, const rows_field *field, core_str_t word) {
    if (rows_state_known(field, word)) return true;
    compute_tell_named(job, (screendoc_reason){.before = "", .given = word, .after = " is no state of this column. It has: ", .names = rule_states(field)});
    return false;
}

static bool rule_against(const compute_job *job, const compute_node *value, const compute_node *written) {
    const char *shape = rule_shape(value->type);
    if (value->type == COMPUTE_STATE) return rule_state(job, value->field, written->text);
    if (shape == NULL) {
        compute_tell(job, "words are not compared. Compare a number, money, a day, a time, a state or an id of the data.");
        return false;
    }
    if (rule_shaped(written->text, shape)) return true;
    compute_tell_named(job, (screendoc_reason){.before = "", .given = written->text, .after = " is compared with a value written like ", .more = shape});
    return false;
}

static bool rule_identity(const compute_node *node) {
    return node->field != NULL && node->field->kind == ROWS_COLUMN_IDENTITY;
}

static bool rule_alike(uint32_t one, uint32_t other) {
    if (one == other) return true;
    if ((one & COMPUTE_EITHER) != 0 && (other & COMPUTE_EITHER) != 0) return true;
    return (one == COMPUTE_PLAIN && (other & COMPUTE_AMOUNT) != 0) || (other == COMPUTE_PLAIN && (one & COMPUTE_AMOUNT) != 0);
}

bool compute_comparable(const compute_job *job, const compute_node *one, const compute_node *other) {
    if (one->kind == COMPUTE_NODE_TEXT && other->kind != COMPUTE_NODE_TEXT) return rule_against(job, other, one);
    if (other->kind == COMPUTE_NODE_TEXT) return rule_against(job, one, other);
    if (one->type == COMPUTE_TEXT && other->type == COMPUTE_TEXT) {
        if (rule_identity(one) && rule_identity(other)) return true;
        compute_tell(job, "words are not compared. Compare a number, money, a day, a time, a state or an id of the data.");
        return false;
    }
    if (rule_alike(one->type, other->type)) return true;
    compute_tell(job, "two different things are compared. Compare money with money, a day with a day, a number with a number.");
    return false;
}

uint32_t compute_rule_compare(const compute_job *job, uint32_t call) {
    const compute_node *one = compute_child(job, call, "a");
    const compute_node *other = compute_child(job, call, "b");
    bool equal = core_str_eq(core_str_from_cstr(job->work->nodes[call].function->name), core_str_from_cstr("juiEqual"));
    if (!compute_comparable(job, one, other)) return COMPUTE_BROKEN;
    if (equal || ((one->type | other->type) & (COMPUTE_STATE | COMPUTE_EITHER)) == 0) return COMPUTE_SWITCH;
    return compute_wrong(job, call, " needs values with an order. A state or a yes and no is compared with juiEqual.");
}
