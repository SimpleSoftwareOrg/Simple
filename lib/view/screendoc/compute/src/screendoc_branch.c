#include "lib/view/screendoc/compute/src/screendoc_compute_internal.h"

static uint32_t branch_joined(uint32_t one, uint32_t other) {
    if ((one & COMPUTE_SHOWN) != 0 && (other & COMPUTE_SHOWN) != 0) return COMPUTE_TEXT;
    if ((one & COMPUTE_EITHER) != 0 && (other & COMPUTE_EITHER) != 0) return COMPUTE_SWITCH;
    if (one == other) return one;
    if (one == COMPUTE_PLAIN && (other & COMPUTE_AMOUNT) != 0) return other;
    return other == COMPUTE_PLAIN && (one & COMPUTE_AMOUNT) != 0 ? one : COMPUTE_BROKEN;
}

static uint32_t branch_of_children(const compute_job *job, uint32_t parent) {
    const screendoc_compute *work = job->work;
    uint32_t type = COMPUTE_BROKEN;
    for (uint32_t index = parent + 1; index < work->count; index++) {
        if (work->nodes[index].parent != parent) continue;
        type = type == COMPUTE_BROKEN ? work->nodes[index].type : branch_joined(type, work->nodes[index].type);
        if (type == COMPUTE_BROKEN) return type;
    }
    return type;
}

uint32_t compute_rule_choose(const compute_job *job, uint32_t call) {
    uint32_t then = compute_child(job, call, "then")->type;
    uint32_t type = branch_joined(then, compute_child(job, call, "else")->type);
    if (type == COMPUTE_BROKEN) return compute_wrong(job, call, " gives the same kind of value in \"then\" and \"else\".");
    if (type == COMPUTE_STATE) return compute_wrong(job, call, " gives words, a number, money or a day, never a state.");
    if (type == COMPUTE_TEXT || compute_child(job, call, "unknown") == NULL) return type;
    return compute_wrong(job, call, " takes \"unknown\" only for words. What is not known stays not known.");
}

static bool branch_states(const compute_job *job, uint32_t cases, const rows_field *field) {
    const screendoc_compute *work = job->work;
    for (uint32_t index = cases + 1; index < work->count; index++) {
        if (work->nodes[index].parent != cases) continue;
        if (!rows_state_known(field, work->nodes[index].name)) return compute_wrong(job, index, " in \"from\" is no state of this column.") != COMPUTE_BROKEN;
    }
    return true;
}

static bool branch_covers(const compute_job *job, uint32_t cases, const rows_field *field) {
    core_str_t left = core_str_from_cstr(field->states);
    core_str_t word = {0};
    while (rows_state_next(&left, &word)) {
        bool found = false;
        for (uint32_t index = cases + 1; index < job->work->count; index++) {
            const compute_node *node = &job->work->nodes[index];
            found = found || (node->parent == cases && core_str_eq(node->name, word));
        }
        if (found) continue;
        compute_tell_named(job, (screendoc_reason){.before = "juiPick has no words for the state ", .given = word, .after = ". Write them, or \"otherwise\"."});
        return false;
    }
    return true;
}

uint32_t compute_rule_pick(const compute_job *job, uint32_t call) {
    const compute_node *value = compute_child(job, call, "value");
    const compute_node *otherwise = compute_child(job, call, "otherwise");
    uint32_t cases = (uint32_t)(compute_child(job, call, "from") - job->work->nodes);
    if (value->field == NULL) return compute_wrong(job, call, " takes a state column of the data as \"value\".");
    if (!branch_states(job, cases, value->field)) return COMPUTE_BROKEN;
    if (otherwise == NULL && !branch_covers(job, cases, value->field)) return COMPUTE_BROKEN;
    uint32_t type = branch_of_children(job, cases);
    if (type != COMPUTE_BROKEN && otherwise != NULL) type = branch_joined(type, otherwise->type);
    if ((type & (COMPUTE_SINGLE & ~(uint32_t)COMPUTE_STATE)) != 0) return type;
    return compute_wrong(job, call, " gives the same kind of value for every state.");
}

uint32_t compute_rule_all(const compute_job *job, uint32_t call) {
    uint32_t values = (uint32_t)(compute_child(job, call, "values") - job->work->nodes);
    if ((branch_of_children(job, values) & COMPUTE_EITHER) != 0) return COMPUTE_SWITCH;
    return compute_wrong(job, call, " takes a list of comparisons and yes or no values.");
}

static const rows_field *branch_field(const compute_job *job, const compute_node *list, const compute_node *named) {
    const rows_field *field = rows_table_column(list->table, list->shape, named->text);
    if (field != NULL) {
        screendoc_mark_shown(&job->spot->judge->doc->sources[list->source], field, NULL);
        return field;
    }
    screendoc_part row = {.table = list->table, .shape = list->shape, .scope = SCREENDOC_ROW};
    compute_tell_named(job, (screendoc_reason){.before = "the rows of this list have no ", .given = named->text, .after = ". They have: ",
                                               .names = screendoc_names_row(&row)});
    return NULL;
}

static bool branch_where(const compute_job *job, uint32_t call, const compute_node *list) {
    const compute_node *where = compute_child(job, call, "where");
    const compute_node *wanted = compute_child(job, call, "is");
    if (where == NULL) return wanted == NULL || compute_wrong(job, call, " takes \"is\" only together with \"where\".") != COMPUTE_BROKEN;
    compute_node column = {.kind = COMPUTE_NODE_PATH, .field = branch_field(job, list, where)};
    if (column.field == NULL) return false;
    screendoc_column given = {.known = true, .field = column.field};
    column.type = screendoc_type(&given);
    if (wanted != NULL) return compute_comparable(job, &column, wanted);
    return column.type == COMPUTE_SWITCH || compute_wrong(job, call, " needs \"is\": the column of \"where\" is no yes or no.") != COMPUTE_BROKEN;
}

static uint32_t branch_total(const compute_job *job, uint32_t call, uint32_t type) {
    bool sum = core_str_eq(core_str_from_cstr(job->work->nodes[call].function->name), core_str_from_cstr("juiSum"));
    uint32_t wanted = sum ? COMPUTE_AMOUNT : COMPUTE_AMOUNT | COMPUTE_TIMED;
    if ((type & wanted) != 0) return type == COMPUTE_PLAIN ? COMPUTE_NUMBER : type;
    return compute_wrong(job, call, sum ? " takes money or numbers of the data, all of one kind." : " takes money, numbers, days or times, all of one kind.");
}

uint32_t compute_rule_list(const compute_job *job, uint32_t call) {
    const compute_node *values = compute_child(job, call, "values");
    const compute_node *field = compute_child(job, call, "field");
    const compute_function *function = job->work->nodes[call].function;
    if (values->type == COMPUTE_SERIES) {
        if (field != NULL || compute_child(job, call, "where") != NULL || compute_child(job, call, "is") != NULL) {
            return compute_wrong(job, call, " takes \"field\", \"where\" and \"is\" only with a list of the data.");
        }
        return branch_total(job, call, branch_of_children(job, (uint32_t)(values - job->work->nodes)));
    }
    if (values->table == NULL || !branch_where(job, call, values)) return COMPUTE_BROKEN;
    if (function->gives != 0) return function->gives;
    if (field == NULL) return compute_wrong(job, call, " needs \"field\": the column to take from each row.");
    screendoc_column column = {.known = true, .field = branch_field(job, values, field)};
    return column.field == NULL ? COMPUTE_BROKEN : branch_total(job, call, screendoc_type(&column));
}
