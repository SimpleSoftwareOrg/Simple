#include "lib/view/screendoc/compute/src/screendoc_compute_internal.h"

typedef struct judge_type {
    uint32_t type;
    uint8_t reserved[4];
    const char *said;
    const char *name;
} judge_type;

static const judge_type judge_types[] = {
    {.type = COMPUTE_TEXT, .said = " is text. It takes: ", .name = "text"},
    {.type = COMPUTE_NUMBER, .said = " is a number of the data. It takes: ", .name = "a number"},
    {.type = COMPUTE_PLAIN, .said = " is a written number. It takes: ", .name = "a written number"},
    {.type = COMPUTE_MONEY, .said = " is money. It takes: ", .name = "money"},
    {.type = COMPUTE_DAY, .said = " is a day. It takes: ", .name = "a day"},
    {.type = COMPUTE_MOMENT, .said = " is a day with a time. It takes: ", .name = "a day with a time"},
    {.type = COMPUTE_CLOCK, .said = " is a time of day. It takes: ", .name = "a time of day"},
    {.type = COMPUTE_STATE, .said = " is a state. It takes: ", .name = "a state"},
    {.type = COMPUTE_SWITCH, .said = " is a yes or no that can be not known. It takes: ", .name = "a yes or no"},
    {.type = COMPUTE_SURE, .said = " is a yes or no. It takes: ", .name = "the function required"},
    {.type = COMPUTE_LINK, .said = " is a link. It takes: ", .name = "a link"},
    {.type = COMPUTE_LIST, .said = " is a list. It takes: ", .name = "a list"},
    {.type = COMPUTE_SERIES, .said = " is a written list. It takes: ", .name = "a written list"},
    {.type = COMPUTE_CASES, .said = " is a table of words. It takes: ", .name = "a table of words"},
};
enum { JUDGE_TYPES = sizeof judge_types / sizeof *judge_types };
_Static_assert(sizeof judge_types / sizeof *judge_types <= SCREENDOC_FUNCTIONS_MAX, "a refusal names every kind of value");

typedef uint32_t (*judge_rule)(const compute_job *job, uint32_t call);

static const judge_rule judge_rules[] = {
    [COMPUTE_BY_FORMAT] = compute_rule_format, [COMPUTE_BY_SUM] = compute_rule_sum,         [COMPUTE_BY_TIMES] = compute_rule_times,
    [COMPUTE_BY_DIVIDE] = compute_rule_divide, [COMPUTE_BY_SHARE] = compute_rule_share,     [COMPUTE_BY_COMPARE] = compute_rule_compare,
    [COMPUTE_BY_CHOOSE] = compute_rule_choose, [COMPUTE_BY_PICK] = compute_rule_pick,       [COMPUTE_BY_LIST] = compute_rule_list,
    [COMPUTE_BY_ALL] = compute_rule_all,
};

static screendoc_names judge_names(const compute_job *job, uint32_t wanted) {
    const char **names = job->work->names;
    uint32_t count = 0;
    for (uint32_t place = 0; place < JUDGE_TYPES; place++) {
        if ((judge_types[place].type & wanted) == 0) continue;
        names[count] = judge_types[place].name;
        count++;
    }
    return screendoc_names_text(names, count);
}

static core_str_t judge_label(const compute_job *job, const compute_node *node) {
    core_buf_t label;
    const compute_function *function = job->work->nodes[node->parent].function;
    if (!core_buf_init(&label, job->work->label, sizeof job->work->label)) return node->name;
    if (function != NULL) core_buf_put_str(&label, core_str_from_cstr(function->name));
    if (function != NULL && node->name.len > 0) core_buf_put_char(&label, '.');
    core_buf_put_str(&label, node->name);
    return core_buf_overflow(&label) ? node->name : core_buf_str(&label);
}

uint32_t compute_wrong(const compute_job *job, uint32_t node, const char *why) {
    const compute_node *place = &job->work->nodes[node];
    core_str_t name = place->kind == COMPUTE_NODE_CALL ? core_str_from_cstr(place->function->name) : judge_label(job, place);
    compute_tell_named(job, (screendoc_reason){.before = "", .given = name, .after = why});
    return COMPUTE_BROKEN;
}

static bool judge_fits(const compute_job *job, const compute_node *node, uint32_t wanted) {
    if ((node->type & wanted) != 0) return true;
    for (uint32_t place = 0; place < JUDGE_TYPES; place++) {
        if (judge_types[place].type != node->type) continue;
        screendoc_reason reason = {.before = "", .given = judge_label(job, node), .after = judge_types[place].said};
        reason.names = judge_names(job, wanted);
        compute_tell_named(job, reason);
    }
    return false;
}

static bool judge_written(const compute_job *job, uint32_t place) {
    uint32_t kind = job->work->nodes[place].kind;
    if (kind == COMPUTE_NODE_TEXT || kind == COMPUTE_NODE_NUMBER || kind == COMPUTE_NODE_SWITCH) return true;
    return compute_wrong(job, place, " is written in the screen, never taken from the data.") != COMPUTE_BROKEN;
}

static bool judge_argument(const compute_job *job, uint32_t call, uint32_t place) {
    const compute_function *function = job->work->nodes[call].function;
    compute_node *node = &job->work->nodes[place];
    const compute_take *take = compute_take_named(function, node->name);
    if (take == NULL) {
        screendoc_reason reason = {.before = "", .given = judge_label(job, node), .after = " is not known. Possible: "};
        reason.names = compute_names_takes(job, function);
        compute_tell_named(job, reason);
        return false;
    }
    if (node->type == COMPUTE_BROKEN) return false;
    if (function == compute_functions) {
        compute_bare(job, node);
        return !job->work->broken;
    }
    if (compute_child(job, call, take->name) != node) return compute_wrong(job, place, " is there twice.") != COMPUTE_BROKEN;
    return judge_fits(job, node, take->types) && ((take->flags & COMPUTE_WRITTEN) == 0 || judge_written(job, place));
}

static bool judge_needed(const compute_job *job, uint32_t call) {
    const compute_function *function = job->work->nodes[call].function;
    for (uint32_t index = 0; index < SCREENDOC_TAKES_MAX && function->takes[index].name != NULL; index++) {
        if ((function->takes[index].flags & COMPUTE_NEEDED) == 0 || function == compute_functions) continue;
        if (compute_child(job, call, function->takes[index].name) != NULL) continue;
        screendoc_reason reason = {.before = "the function ", .given = core_str_from_cstr(function->name), .after = " needs "};
        reason.more = function->takes[index].name;
        compute_tell_named(job, reason);
        return false;
    }
    return true;
}

static uint32_t judge_call(const compute_job *job, uint32_t call) {
    screendoc_compute *work = job->work;
    const compute_function *function = work->nodes[call].function;
    bool sound = true;
    for (uint32_t index = call + 1; index < work->count; index++) {
        if (work->nodes[index].parent == call) sound = judge_argument(job, call, index) && sound;
    }
    if (!sound || !judge_needed(job, call)) return COMPUTE_BROKEN;
    return function->rule == COMPUTE_BY_NOTHING ? function->gives : judge_rules[function->rule](job, call);
}

static uint32_t judge_field(const rows_field *field) {
    static const uint16_t facts[] = {
        [ROWS_COLUMN_NUMBER] = COMPUTE_NUMBER, [ROWS_COLUMN_MONEY] = COMPUTE_MONEY, [ROWS_COLUMN_DAY] = COMPUTE_DAY,
        [ROWS_COLUMN_MOMENT] = COMPUTE_MOMENT, [ROWS_COLUMN_CLOCK] = COMPUTE_CLOCK, [ROWS_COLUMN_STATE] = COMPUTE_STATE,
    };
    if (field->kind == ROWS_COLUMN_SWITCH) return COMPUTE_SWITCH;
    if (field->kind == ROWS_COLUMN_LINK) return COMPUTE_LINK;
    if (field->fact == NULL || field->kind >= sizeof facts / sizeof *facts || facts[field->kind] == 0) return COMPUTE_TEXT;
    return facts[field->kind];
}

uint32_t screendoc_type(const screendoc_column *column) {
    if (!column->known) return COMPUTE_BROKEN;
    if (column->list) return COMPUTE_LIST;
    return column->field == NULL ? COMPUTE_TEXT : judge_field(column->field);
}

static uint32_t judge_path(const compute_job *job, uint32_t place) {
    compute_node *node = &job->work->nodes[place];
    bool inner = place > 0 && node->parent < place && job->work->nodes[node->parent].function != compute_functions;
    screendoc_column column = screendoc_column_inner(job->spot, node->text, inner);
    node->field = column.field;
    node->table = column.table;
    node->shape = column.shape;
    node->source = column.source;
    if (column.known && !column.list && column.kind == ROWS_COLUMN_PICTURE) {
        compute_tell(job, "the address of a picture is not shown as text.");
        return COMPUTE_BROKEN;
    }
    return screendoc_type(&column);
}

static uint32_t judge_group(const compute_job *job, uint32_t place, uint32_t type) {
    const screendoc_compute *work = job->work;
    uint32_t count = 0;
    for (uint32_t index = place + 1; index < work->count; index++) {
        if (work->nodes[index].parent != place) continue;
        if (work->nodes[index].type == COMPUTE_BROKEN) return COMPUTE_BROKEN;
        count++;
    }
    return count > 0 ? type : compute_wrong(job, place, " is empty.");
}

static uint32_t judge_node(const compute_job *job, uint32_t place) {
    static const uint16_t written[] = {
        [COMPUTE_NODE_TEXT] = COMPUTE_TEXT, [COMPUTE_NODE_NUMBER] = COMPUTE_PLAIN, [COMPUTE_NODE_SWITCH] = COMPUTE_SWITCH};
    uint32_t kind = job->work->nodes[place].kind;
    if (kind == COMPUTE_NODE_CALL) return judge_call(job, place);
    if (kind == COMPUTE_NODE_PATH) return judge_path(job, place);
    if (kind == COMPUTE_NODE_SERIES) return judge_group(job, place, COMPUTE_SERIES);
    if (kind == COMPUTE_NODE_CASES) return judge_group(job, place, COMPUTE_CASES);
    return written[kind];
}

uint32_t compute_judge(const compute_job *job) {
    for (uint32_t left = job->work->count; left > 0; left--) job->work->nodes[left - 1].type = judge_node(job, left - 1);
    return job->work->nodes[0].type;
}
